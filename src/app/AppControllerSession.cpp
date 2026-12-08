// AppController: sesiones, fotos que llegan, guardado, borrado y «Sin sesión».
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QFutureWatcher>
#include <QRegularExpression>
#include <QtConcurrent>

#include "app/AppController.h"
#include "app/AppControllerKeys.h"
#include "app/MosaicPlan.h"
#include "core/business/Pricing.h"
#include "core/camera/FolderBackend.h"
#include "core/session/SessionCheck.h"
#include "core/session/SyncSidecar.h"
#include "core/util/AtomicFile.h"
#include "core/util/Log.h"

namespace tetherstudio {

namespace {
const QString kSaveBlockedMessage =
    QStringLiteral("No se puede guardar la sesión; se sigue reintentando");
}  // namespace

using namespace appkeys;

QString AppController::inboxDir() const {
    return QDir(sessionsRoot()).filePath(QStringLiteral("Sin sesión"));
}

void AppController::updateDestination() {
    if (opened_) hub_->setDestination(opened_->photosDir());
    // Sin sesión, las fotos reales no se pierden: van a «Sin sesión» y se avisa.
    // Las de demostración no valen nada: van a una carpeta temporal.
    else if (demoMode())
        hub_->setDestination(demoScratch_.path());
    else
        hub_->setDestination(inboxDir());
}

bool AppController::samePhotosDir(const QString& dir) const {
    if (!opened_) return false;
    const QString a = QFileInfo(dir).canonicalFilePath();
    const QString b = QFileInfo(opened_->photosDir()).canonicalFilePath();
    return !a.isEmpty() && a == b;
}

void AppController::onPhotoSaved(const QString& source, const QString& path,
                                 const QDateTime& capturedAt) {
    const QFileInfo info(path);
    const QString camera = deck_->displayName(source);
    const QDateTime arrived = capturedAt.isValid() ? capturedAt : QDateTime::currentDateTimeUtc();

    if (QFileInfo(info.absolutePath()).canonicalFilePath() ==
        QFileInfo(demoScratch_.path()).canonicalFilePath()) {
        QFile::remove(path);  // foto de demostración sin sesión: no se guarda
        return;
    }
    if (QFileInfo(info.absolutePath()).canonicalFilePath() ==
        QFileInfo(inboxDir()).canonicalFilePath()) {
        setMessage(QStringLiteral("%1 llegó sin sesión abierta").arg(info.fileName()),
                   QStringLiteral("Está en «Sin sesión». Al abrir una sesión puedes importarla."));
        countInbox();
        return;
    }
    if (!samePhotosDir(info.absolutePath())) {
        // Llegó a una sesión que ya se cerró (estaba en cola): se anota en la suya.
        const QString folder = QFileInfo(info.absolutePath()).absolutePath();
        auto other = store_->load(folder, false);
        if (!other) {
            setMessage(QStringLiteral("%1 se guardó pero no se pudo anotar").arg(info.fileName()),
                       other.error());
            return;
        }
        if (other->session.addPhoto(info.fileName(), arrived))
            other->session.setCamera(info.fileName(), camera);
        if (auto saved = store_->save(*other); !saved) setMessage(saved.error(), {});
        refreshSessions();
        return;
    }

    checkMissing(info.fileName(), camera);
    if (!opened_->session.addPhoto(info.fileName(), arrived)) return;  // repetida
    opened_->session.setCamera(info.fileName(), camera);
    warnNameClash(info.fileName(), camera);
    photos_.photoAppended();
    setLastFile(info.fileName());
    dirty_ = true;
    flush();  // una foto nueva se anota enseguida
    emit photoArrived(int(opened_->session.photos().size()));
    if (std::exchange(awaitingFirstPhoto_, false))
        emit firstPhotoArrived(photos_.rowOf(info.fileName()));
}

void AppController::warnNameClash(const QString& file, const QString& camera) {
    if (nameClashWarned_ || camera.isEmpty()) return;
    // writeNew renombra «nombre.ext» a «nombre-N.ext» (N ≥ 2) si ya existe.
    static const QRegularExpression renamed(
        QStringLiteral("^(.+)-([2-9]|[1-9][0-9]+)(\\.[^.]*)?$"));
    const QRegularExpressionMatch m = renamed.match(file);
    if (!m.hasMatch()) return;
    const Photo* original = opened_->session.photo(m.captured(1) + m.captured(3));
    // El manifiesto guarda el nombre limpio: se compara igual de limpio.
    if (!original || original->camera.isEmpty() || original->camera == business::cleanName(camera))
        return;
    nameClashWarned_ = true;
    setMessage(QStringLiteral("Dos cámaras usan el mismo nombre de archivo"),
               QStringLiteral("Cambia el prefijo en el menú de una de ellas"));
}

void AppController::checkMissing(const QString& file, const QString& camera) {
    if (opened_->session.photo(file)) return;  // repetida: no es una foto nueva
    const QString clean = business::cleanName(camera);
    const auto& photos = opened_->session.photos();
    // La anterior de la misma cámara, la última que tenga número propio.
    for (auto it = photos.crbegin(); it != photos.crend(); ++it) {
        if (it->camera != clean) continue;
        if (!hasCameraNumber(it->file)) continue;  // copia renombrada o sin número
        auto gap = findNumberingGap(it->file, file);
        if (!gap) return;
        gap->camera = clean;
        opened_->session.missing.append(*gap);
        const QString line = describeMissing(*gap);
        missingNotice_ = missingNotice_.isEmpty() ? line : missingNotice_ + u'\n' + line;
        qCWarning(lcSession) << "faltan fotos:" << line;
        emit missingChanged();
        return;
    }
}

void AppController::dismissMissing() {
    if (missingNotice_.isEmpty()) return;
    missingNotice_.clear();
    emit missingChanged();
}

void AppController::scheduleSave() {
    dirty_ = true;
    saveTimer_.start(kSaveDelayMs);
}

bool AppController::flush() {
    saveTimer_.stop();
    if (!opened_ || !dirty_) return true;
    if (auto saved = store_->save(*opened_); !saved) {
        // El cambio sigue en memoria y se reintenta: nunca se da por guardado. Un fallo
        // suelto (antivirus, sincronización) pasa solo; si se repite, se avisa una vez.
        saveError_ = saved.error();
        if (++saveFailures_ >= 2 && !saveBlockedWarned_) {
            saveBlockedWarned_ = true;
            setMessage(kSaveBlockedMessage,
                       QStringLiteral("Revisa %1: los permisos de la carpeta, el antivirus o la "
                                      "sincronización en la nube.")
                           .arg(opened_->manifestPath()));
        }
        saveTimer_.start(kSaveRetryMs);
        return false;
    }
    saveFailures_ = 0;
    saveError_.clear();
    if (saveBlockedWarned_) {  // vuelve a guardar: se quita el aviso y se puede volver a dar
        saveBlockedWarned_ = false;
        if (message_ == kSaveBlockedMessage) setMessage({}, {});
    }
    dirty_ = false;
    return true;
}

void AppController::setLastFile(const QString& file) {
    if (file == lastFile_) return;
    lastFile_ = file;
    emit lastFileChanged();
}

void AppController::onPhotoCopied(const QString& path, const QDateTime& arrivedAt,
                                  const QString& camera) {
    const QFileInfo info(path);
    if (!opened_ || !samePhotosDir(info.absolutePath())) return;  // ya se cerró: queda en disco
    const QDateTime arrived = arrivedAt.isValid() ? arrivedAt : QDateTime::currentDateTimeUtc();
    // El id que trajo la foto: guardar lo pendiente reescribe sync.json solo con las
    // fotos de la sesión, y esta aún no está.
    const auto before = SyncSidecar::load(opened_->folder);
    const QString broughtId = before ? before->photoId(info.fileName()) : QString();
    flush();  // lo de aquí, sellado antes de traer lo de fuera
    const qsizetype count = opened_->session.photos().size();
    if (!opened_->session.addPhoto(info.fileName(), arrived)) return;  // ya estaba
    if (!camera.isEmpty()) opened_->session.setCamera(info.fileName(), camera);
    // Guardar sin volver a sellar: la foto trae su id y quizá marcas de otro puesto ya
    // mezcladas en sync.json; un guardado normal las pisaría con los valores por defecto.
    auto sidecar = SyncSidecar::load(opened_->folder);
    if (sidecar && !broughtId.isEmpty() && sidecar->photoId(info.fileName()).isEmpty()) {
        if (auto kept = sidecar->merge(QJsonObject(), {{info.fileName(), broughtId}}); !kept)
            qCWarning(lcSession) << "no se conservó el id de" << info.fileName() << ":"
                                 << kept.error();
    }
    const auto saved = sidecar ? store_->applyMerged(*opened_, *sidecar)
                               : Result<QStringList>(fail(sidecar.error()));
    // Si la mezcla quitó fotos (eliminadas en otro puesto), el modelo se rehace entero.
    if (opened_->session.photos().size() == count + 1) {
        photos_.photoAppended();
    } else {
        photos_.marksMerged();
    }
    if (!saved) {
        qCWarning(lcSession) << "no se guardó la foto de otro puesto:" << saved.error();
        dirty_ = true;
        flush();
    }
    // «Última» sigue también lo que dispara la cámara de otro puesto.
    if (!opened_->session.photo(info.fileName())) return;  // la mezcla la eliminó
    setLastFile(info.fileName());
    emit photoArrived(int(opened_->session.photos().size()));
}

namespace {

/// Cuántas fotos llegan elegidas y cuántas con estrellas en unos registros de sync.json.
std::pair<int, int> countMarks(const QJsonObject& registers) {
    int picked = 0;
    int rated = 0;
    for (const QJsonValue& value : registers) {
        const QJsonObject reg = value.toObject();
        const QJsonArray pick = reg.value(QStringLiteral("picked")).toArray();
        const QJsonArray rating = reg.value(QStringLiteral("rating")).toArray();
        if (!pick.isEmpty() && pick.at(0).toBool()) ++picked;
        if (!rating.isEmpty() && rating.at(0).toInt() > 0) ++rated;
    }
    return {picked, rated};
}

}  // namespace

void AppController::setDeviceNotice(const QString& notice) {
    if (notice.isEmpty()) deviceNoticeTimer_.stop();
    else deviceNoticeTimer_.start();
    if (notice == deviceNotice_) return;
    deviceNotice_ = notice;
    emit deviceNoticeChanged();
}

Status AppController::mergeOpenMarks(const QJsonObject& registers, const PeerDevice& device) {
    if (!opened_) return {};
    flush();  // lo de aquí primero, para que compita con su propio HLC
    auto merged = ShareController::mergeMarks(*store_, *opened_, registers);
    if (!merged) {
        photos_.marksMerged();  // la mezcla pudo cambiar la sesión antes de fallar al guardar
        return fail(merged.error());
    }
    if (!merged->changed) return {};
    photos_.marksMerged();
    if (!device.id.isEmpty()) {
        const auto [picked, rated] = countMarks(registers);
        setDeviceNotice(tr("%1 eligió %2 y calificó %3").arg(device.name).arg(picked).arg(rated));
    }
    if (!merged->trashed.isEmpty()) {
        if (merged->trashed.contains(lastFile_))
            setLastFile(opened_->session.photos().isEmpty() ? QString()
                                                            : opened_->session.photos().last().file);
        setMessage(merged->trashed.size() == 1
                       ? tr("Se eliminó %1 en otro puesto").arg(merged->trashed.first())
                       : tr("Se eliminaron %1 fotos en otro puesto").arg(merged->trashed.size()),
                   tr("Están en la papelera de este equipo."));
    }
    return {};
}

void AppController::openOpened(OpenedSession opened) {
    // Los modelos sueltan la sesión vieja antes de reemplazarla: nada lee
    // índices de una sesión que ya no está mientras arranca la cámara.
    photos_.setSession(nullptr, {});
    deal_->setSession(nullptr);
    opened_ = std::move(opened);
    // Tras «Terminar sesión» la cámara vuelve; si aún está soltando la vieja, en cuanto acabe.
    if (primary_.isEmpty() && !releasedByUser_) {
        if (!hub_->isReleasing())
            startCamera();
        else
            restartPending_ = true;
    }
    dirty_ = false;
    awaitingFirstPhoto_ = false;  // solo la enciende newSession
    nameClashWarned_ = false;
    saveFailures_ = 0;
    saveBlockedWarned_ = false;
    saveError_.clear();
    photos_.setSession(&opened_->session, opened_->photosDir(), opened_->folder);
    deal_->setSession(&opened_->session);
    setLastFile(opened_->session.photos().isEmpty() ? QString()
                                                    : opened_->session.photos().last().file);
    updateDestination();
    emit sessionChanged();
}

void AppController::endSession(bool discardUnsaved) {
    if (opened_ && discardUnsaved && !flush()) {
        qCWarning(lcSession) << "sesión terminada sin guardar sus últimos cambios:"
                             << opened_->folder;
        dirty_ = false;  // el usuario eligió cerrar igual
    }
    closeSession();
    if (opened_) {
        // No se pudo guardar: la sesión sigue abierta y se pregunta qué hacer.
        emit endSessionFailed(!saveError_.isEmpty() ? saveError_
                              : hint_.isEmpty()     ? message_
                                                    : hint_);
        return;
    }
    releasePrimary();
    qCInfo(lcSession) << "sesión terminada; cámara libre";
}

void AppController::handOffSession(const QString& host) {
    if (!opened_ || !pendingHandoff_.isEmpty()) return;
    if (!flush()) {
        setMessage(tr("No se pasó la sesión"), tr("No se pudo guardar: %1").arg(saveError_));
        return;
    }
    pendingHandoff_ = opened_->session.id;
    station_->handOff(host, pendingHandoff_);
}

void AppController::onHandedOff(const QString& sessionId, const QString& error) {
    if (sessionId != pendingHandoff_) return;
    pendingHandoff_.clear();
    if (!error.isEmpty()) return setMessage(tr("No se pasó la sesión: sigue abierta aquí"), error);
    if (!opened_ || opened_->session.id != sessionId) return;
    endSession();
}

bool AppController::trashSession() {
    if (!opened_) return false;
    const QString folder = opened_->folder;
    closeSession();
    if (opened_) return false;
    // Windows no borra archivos abiertos: primero terminan las lecturas de la lista.
    sessionReaders_.waitForDone();
    store_->setUseTrash(useTrash_);
    if (auto removed = store_->remove(folder); !removed) {
        setMessage(QStringLiteral("No se pudo mandar la sesión a la papelera"), removed.error());
        refreshSessions();
        return false;
    }
    qCInfo(lcSession) << "sesión a la papelera:" << folder;
    refreshSessions();
    return true;
}

bool AppController::deletePhoto(const QString& file) {
    if (!opened_ || !opened_->session.photo(file)) return false;
    // El id, antes de que la foto salga de sync.json: el borrado viaja a los otros puestos.
    const auto sidecar = SyncSidecar::load(opened_->folder);
    const QString photoId = sidecar ? sidecar->photoId(file) : QString();
    const QString path = opened_->photoPath(file);
    const bool moved =
        !QFileInfo::exists(path) || (useTrash_ ? QFile::moveToTrash(path) : QFile::remove(path));
    if (!moved) {
        setMessage(QStringLiteral("No se pudo mover %1 a la papelera").arg(file),
                   QStringLiteral("¿Está abierta en otro programa? No se ha cambiado nada."));
        return false;
    }
    photos_.removeFile(file);
    flush();  // la eliminación se anota al momento
    if (Status recorded = store_->recordDeleted(opened_->folder, {photoId}); !recorded)
        qCWarning(lcSession) << "no se anotó la eliminación para los otros puestos:" << recorded.error();
    if (lastFile_ == file)
        setLastFile(opened_->session.photos().isEmpty() ? QString()
                                                        : opened_->session.photos().last().file);
    qCInfo(lcSession) << "foto a la papelera:" << file;
    return true;
}

void AppController::setUseTrash(bool useTrash) { useTrash_ = useTrash; }

bool AppController::newSession(const QString& name, const QVariantMap& deal) {
    if (!flush()) return false;              // no se abandona una sesión con cambios sin guardar
    if (!checkSessionsRoot()) return false;  // se dice antes de crear una sesión vacía
    auto created = store_->create(name, QDateTime::currentDateTime());
    if (!created) {
        setMessage(QStringLiteral("No se pudo crear la sesión"), created.error());
        return false;
    }
    // Con qué perfil y en qué equipo se creó: Inicio filtra por perfil.
    created->session.origin = {profiles_->activeId(), station_->stationId(), station_->name()};
    if (auto saved = store_->save(*created); !saved)
        qCWarning(lcSession) << "no se pudo anotar el perfil de la sesión:" << saved.error();
    // Una sesión nueva empieza disparando: módulo «Sesión», con «Última», y su
    // primera foto sale en grande.
    photos_.setSelectionModule(false);
    photos_.setFilter(PhotoModel::All);
    setFollowLatest(true);
    openOpened(std::move(*created));
    awaitingFirstPhoto_ = true;
    if (!deal.isEmpty() && !deal_->apply(deal))
        setMessage(QStringLiteral("La sesión se creó sin paquete"),
                   QStringLiteral("El paquete elegido ya no está en el perfil"));
    refreshSessions();
    return true;
}

bool AppController::openSession(const QString& folder) {
    if (opened_ &&
        QFileInfo(folder).canonicalFilePath() == QFileInfo(opened_->folder).canonicalFilePath())
        return true;  // ya abierta: recargarla del disco perdería lo pendiente
    if (!flush()) return false;
    auto loaded = store_->load(folder);
    if (!loaded) {
        setMessage(QStringLiteral("No se pudo abrir la sesión"), loaded.error());
        return false;
    }
    // Lo que otra app (p. ej. la versión de Windows) cambió queda anotado en sync.json.
    if (Status synced = store_->reconcileSync(*loaded); !synced)
        qCWarning(lcApp) << "sync.json:" << synced.error();
    // Fotos escritas pero sin anotar (la app se cerró en medio) vuelven a la sesión.
    QStringList notes;
    if (!loaded->warning.isEmpty()) notes << loaded->warning;
    const CheckReport report = SessionCheck::run(*loaded, false);  // rápido: sin buscar repetidas
    const int adopted = SessionCheck::adoptOrphans(*loaded, report);
    if (adopted > 0) notes << QStringLiteral("Se recuperaron %1 fotos sin anotar").arg(adopted);
    if (!report.missing.isEmpty())
        notes << QStringLiteral("%1 fotos de la lista no están en el disco")
                     .arg(report.missing.size());
    if (!report.ok()) qCWarning(lcSession) << "revisión de" << folder << ":" << report.summary();

    openOpened(std::move(*loaded));
    // CAP-07: una sesión con elegidas se abre mostrando las elegidas.
    // Con elegidas se abre en «Selección» filtrando «Elegidas» (CAP-07).
    if (opened_->session.pickedCount() > 0) photos_.setSelectionModule(true);
    photos_.setFilter(opened_->session.pickedCount() > 0 ? PhotoModel::Picked : PhotoModel::All);
    if (adopted > 0) {
        dirty_ = true;
        flush();
    }
    if (!notes.isEmpty()) setMessage(notes.join(QStringLiteral(" · ")), {});
    return true;
}

void AppController::closeSession() {
    if (!opened_) return;
    if (!flush()) return;  // la sesión sigue abierta hasta que se pueda guardar
    photos_.setSession(nullptr, {});
    deal_->setSession(nullptr);
    opened_.reset();
    awaitingFirstPhoto_ = false;
    dismissMissing();
    updateDestination();
    setLastFile({});
    emit sessionChanged();
    refreshSessions();
}

QStringList AppController::deletePhotos(const QStringList& files) {
    QStringList failed;
    for (const QString& f : files)
        if (!deletePhoto(f)) failed << f;
    if (!failed.isEmpty())
        setMessage(
            QStringLiteral("No se pudieron eliminar: %1").arg(failed.join(QStringLiteral(", "))),
            QStringLiteral("¿Están abiertas en otro programa? Las demás sí se eliminaron."));
    return failed;
}

}  // namespace tetherstudio

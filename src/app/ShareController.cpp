#include "app/ShareController.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>

#include "app/ProfileFile.h"
#include "app/StudioProfiles.h"
#include "core/session/SessionManifest.h"
#include "core/session/SessionName.h"
#include "core/session/SyncSidecar.h"
#include "core/util/AtomicFile.h"
#include "core/util/Log.h"

namespace tetherstudio {

namespace {

constexpr int kMaxFolderSuffix = 999;
/// Tope de pushed.json, como el de sync.json: la copia de lo que se mandó.
constexpr qint64 kMaxPushedBytes = 64LL * 1024 * 1024;

/// `<sesión>/.tetherstudio/pushed.json`: junto a sync.json.
QString pushedPathFor(const QString& sessionFolder) {
    return QFileInfo(SyncSidecar::pathFor(sessionFolder)).dir().filePath(QStringLiteral("pushed.json"));
}

/// Cuántas fotos nuevas y registros cambiados tiene `now` respecto a `before`.
int differences(const QJsonObject& before, const QJsonObject& now) {
    const QJsonObject photosBefore = before.value(QStringLiteral("photos")).toObject();
    const QJsonObject registersBefore = before.value(QStringLiteral("registers")).toObject();
    const QJsonObject photosNow = now.value(QStringLiteral("photos")).toObject();
    const QJsonObject registersNow = now.value(QStringLiteral("registers")).toObject();
    int count = 0;
    for (auto it = photosNow.begin(); it != photosNow.end(); ++it)
        if (!photosBefore.contains(it.key())) ++count;
    for (auto it = registersNow.begin(); it != registersNow.end(); ++it)
        if (registersBefore.value(it.key()) != it.value()) ++count;
    return count;
}

/// Crea `<raíz>/<nombre>` o, si ya existe, «<nombre> (2)», «(3)»…
Result<QString> makeUniqueFolder(const QString& root, const QString& wanted) {
    QDir base(root);
    if (!base.mkpath(QStringLiteral(".")))
        return fail(QObject::tr("No se pudo crear la carpeta de sesiones %1").arg(root));
    QString name = wanted;
    for (int n = 2; !base.mkdir(name); ++n) {
        if (n > kMaxFolderSuffix || !base.exists(name))
            return fail(QObject::tr("No se pudo crear %1").arg(base.filePath(name)));
        name = QStringLiteral("%1 (%2)").arg(wanted).arg(n);
    }
    return base.filePath(name);
}

/// sync.json del otro puesto, si es de esta sesión; si no lo trae, uno nuevo.
SyncSidecar remoteSidecar(const PeerSessionDetail& detail, const QString& sessionId,
                          const QString& stationId) {
    if (detail.sync.isEmpty()) return SyncSidecar::create(sessionId, stationId);
    auto parsed = SyncSidecar::fromJson(QJsonDocument(detail.sync).toJson(QJsonDocument::Compact));
    if (!parsed || parsed->sessionId() != sessionId) return SyncSidecar::create(sessionId, stationId);
    return std::move(*parsed);
}

/// Nombre de foto → id de foto, según el sync.json del otro puesto.
QHash<QString, QString> photoIdsOf(const QJsonObject& sync) {
    QHash<QString, QString> ids;
    const QJsonObject photos = sync.value(QStringLiteral("photos")).toObject();
    for (auto it = photos.begin(); it != photos.end(); ++it) {
        const QString id = it.value().toObject().value(QStringLiteral("photoId")).toString();
        if (!id.isEmpty()) ids.insert(it.key(), id);
    }
    return ids;
}

/// El nombre que tiene aquí la foto con ese id, o vacío si no está.
QString localNameOf(const SyncSidecar& sidecar, const QString& photoId) {
    const QJsonObject photos = sidecar.json().value(QStringLiteral("photos")).toObject();
    for (auto it = photos.begin(); it != photos.end(); ++it)
        if (it.value().toObject().value(QStringLiteral("photoId")).toString() == photoId)
            return it.key();
    return {};
}

}  // namespace

ShareController::ShareController(QObject* parent) : QObject(parent) {
    followTimer_.setInterval(kFollowMs);
    connect(&followTimer_, &QTimer::timeout, this, &ShareController::followTick);
}

ShareController::~ShareController() = default;

void ShareController::openRemote(const QHostAddress& address, const QString& studioKey,
                                 quint16 port, const QString& sessionId) {
    const auto failLater = [this](const QString& error) {
        QMetaObject::invokeMethod(
            this, [this, error] { emit finished(QString(), error); }, Qt::QueuedConnection);
    };
    if (busy()) return failLater(tr("Ya se está copiando una sesión"));
    if (!store_) return failLater(tr("No hay carpeta de sesiones"));
    // Ya se sigue aquí: otra copia competiría con la continua. Basta una vuelta ahora.
    if (!sessionId.isEmpty() && sessionId == following_.sessionId) {
        const QString folder = following_.folder;
        followTick();
        QMetaObject::invokeMethod(
            this, [this, folder] { emit finished(folder, QString()); }, Qt::QueuedConnection);
        return;
    }

    sessionId_ = sessionId;
    folder_.clear();
    photosDir_.clear();
    pending_.clear();
    done_ = 0;
    total_ = 0;
    cancelled_ = false;
    client_ = new PeerClient(address, studioKey, port, this);
    emit progressChanged();
    client_->sessionDetail(sessionId, [this](Result<PeerSessionDetail> detail) {
        if (!detail) return finish(detail.error());
        onDetail(*detail);
    });
}

void ShareController::offerProfiles(PeerServer& server, const StudioProfiles* profiles) {
    server.setProfiles(
        [profiles] {
            QVector<PeerProfile> list;
            for (const StudioProfile& profile : profiles->all())
                list.append({profile.id, profile.name});
            return list;
        },
        [profiles](const QString& id) -> std::optional<QByteArray> {
            for (const StudioProfile& profile : profiles->all())
                if (profile.id == id) return ProfileFile::write(profile);
            return std::nullopt;
        });
}

void ShareController::importProfile(const QHostAddress& address, const QString& studioKey,
                                    quint16 port, const QString& profileId) {
    if (!profiles_) {
        QMetaObject::invokeMethod(
            this, [this, profileId] { emit profileImported(profileId, tr("No hay perfiles en este equipo")); },
            Qt::QueuedConnection);
        return;
    }
    // Un cliente por pedido: vive hasta la respuesta.
    auto* client = new PeerClient(address, studioKey, port, this);
    client->profileFile(profileId, [this, client, profileId](Result<QByteArray> file) {
        client->deleteLater();
        if (!profiles_) return emit profileImported(profileId, tr("No hay perfiles en este equipo"));
        const auto imported = file.and_then([this](const QByteArray& bytes) {
            return ProfileFile::import(bytes, profiles_, brandDir_);
        });
        if (!imported) {
            qCWarning(lcSession) << "No se pudo importar el perfil" << profileId << imported.error();
            return emit profileImported(profileId, imported.error());
        }
        emit profileImported(profileId, QString());
    });
}

void ShareController::handOff(const QHostAddress& address, const QString& studioKey, quint16 port,
                              const QString& sessionId, const QString& from) {
    auto* client = new PeerClient(address, studioKey, port, this);
    client->postHandoff(sessionId, from, [this, client, sessionId](Status sent) {
        client->deleteLater();
        if (!sent) {
            qCWarning(lcSession) << "No se pudo pasar la sesión" << sessionId << sent.error();
            return emit handedOff(sessionId, sent.error());
        }
        emit handedOff(sessionId, QString());
    });
}

void ShareController::onDetail(const PeerSessionDetail& detail) {
    const std::optional<QString> existing = localFolderOf(sessionId_);
    auto folder = existing ? mergeLocal(*existing, detail) : createLocal(detail);
    if (!folder) return finish(folder.error());
    folder_ = *folder;

    auto opened = store_->load(folder_, false);
    if (!opened) return finish(opened.error());
    photosDir_ = opened->photosDir();
    // Los nombres de allí que aquí son de otra foto llegan con otro nombre.
    const auto sidecar = SyncSidecar::load(folder_);
    const QHash<QString, QString> remoteIds = photoIdsOf(detail.sync);
    for (const PeerFile& file : detail.files) {
        const QString id = remoteIds.value(file.name);
        if (sidecar && sidecar->isDeleted(id)) continue;
        QString localName = file.name;
        if (sidecar && !id.isEmpty() && sidecar->photoId(file.name) != id) {
            const QString known = localNameOf(*sidecar, id);
            if (!known.isEmpty()) localName = known;
        }
        if (!QFileInfo::exists(QDir(photosDir_).filePath(localName))) pending_.append(file);
    }
    total_ = static_cast<int>(pending_.size());
    emit progressChanged();
    downloadNext();
}

Result<QString> ShareController::createLocal(const PeerSessionDetail& detail) const {
    const QByteArray manifest = QJsonDocument(detail.session).toJson();
    auto session = SessionManifest::fromJson(manifest);
    if (!session) return fail(tr("La sesión del otro puesto no se puede leer: %1").arg(session.error()));
    if (session->id != sessionId_) return fail(tr("El otro puesto mandó otra sesión"));

    auto folder = makeUniqueFolder(store_->root(),
                                   SessionName::folderName(session->name, session->createdAt));
    if (!folder) return folder;
    const auto cleanUp = [&folder] { QDir(*folder).removeRecursively(); };
    if (!QDir(*folder).mkpath(QStringLiteral("photos"))) {
        cleanUp();
        return fail(tr("No se pudo crear %1/photos").arg(*folder));
    }
    const QString manifestPath = QDir(*folder).filePath(QLatin1String(SessionManifest::kFileName));
    if (Status written = AtomicFile::write(manifestPath, manifest); !written) {
        cleanUp();
        return fail(written.error());
    }
    auto opened = store_->load(*folder, false);
    if (!opened) {
        cleanUp();
        return fail(opened.error());
    }
    // Se reescribe con este puesto: la huella de session.json queda como suya.
    if (auto saved = store_->applyMerged(*opened, remoteSidecar(detail, sessionId_, QString()));
        !saved) {
        cleanUp();
        return fail(saved.error());
    }
    return folder;
}

Result<QString> ShareController::mergeLocal(const QString& folder,
                                            const PeerSessionDetail& detail) const {
    auto opened = store_->load(folder, false);
    if (!opened) return fail(opened.error());
    auto remote = SessionManifest::fromJson(QJsonDocument(detail.session).toJson());
    if (!remote) return fail(tr("La sesión del otro puesto no se puede leer: %1").arg(remote.error()));

    auto local = SyncSidecar::load(folder);
    SyncSidecar sidecar = local ? std::move(*local) : SyncSidecar::create(sessionId_, QString());
    auto report = sidecar.merge(detail.sync.value(QStringLiteral("registers")).toObject(),
                                photoIdsOf(detail.sync));
    if (!report) return fail(report.error());

    const QHash<QString, QString> remoteIds = photoIdsOf(detail.sync);
    for (const Photo& photo : remote->photos()) {
        if (sidecar.isDeleted(remoteIds.value(photo.file))) continue;  // eliminada aquí o allí
        const QString name = report->renamed.value(photo.file, photo.file);
        if (opened->session.photo(name)) continue;
        opened->session.addPhoto(name, photo.arrivedAt);
        if (!photo.camera.isEmpty()) opened->session.setCamera(name, photo.camera);
    }
    if (auto saved = store_->applyMerged(*opened, sidecar); !saved) return fail(saved.error());
    return folder;
}

std::optional<QString> ShareController::localFolderOf(const QString& sessionId) const {
    for (const SessionSummary& summary : store_->list())
        if (summary.id == sessionId) return summary.folder;
    return std::nullopt;
}

void ShareController::downloadNext() {
    if (cancelled_) return finish(tr("Copia cancelada"));
    if (pending_.isEmpty()) return finish(QString());
    const PeerFile file = pending_.takeFirst();
    client_->downloadPhoto(sessionId_, file, photosDir_, [this](Result<QString> saved) {
        if (!saved) return finish(saved.error());
        ++done_;
        emit progressChanged();
        downloadNext();
    });
}

void ShareController::finish(const QString& error) {
    if (client_) {
        client_->deleteLater();
        client_ = nullptr;
    }
    emit progressChanged();
    emit finished(folder_, error);
}

// --- Copia continua ---------------------------------------------------------

void ShareController::setFollowSources(const QString& studioKey, QVector<FollowSource> sources) {
    followKey_ = studioKey;
    followSources_ = std::move(sources);
}

void ShareController::follow(const QString& sessionId, const QString& folder) {
    stopFollowing();
    if (!store_) return;
    auto opened = store_->load(folder, false);
    if (!opened || opened->session.id != sessionId) {
        qCWarning(lcSession) << "no se puede seguir" << folder << ":"
                             << (opened ? QStringLiteral("es otra sesión") : opened.error());
        return;
    }
    following_ = {sessionId, folder, opened->photosDir()};
    refreshPending();
    followTimer_.start();
    followTick();
}

void ShareController::stopFollowing() {
    ++followRound_;
    followTimer_.stop();
    following_ = {};
    roundSources_.clear();
    incoming_.clear();
    if (followClient_) {
        followClient_->deleteLater();
        followClient_ = nullptr;
    }
    setPending(0);
}

void ShareController::followTick() {
    refreshPending();
    // Una vuelta a la vez, y nunca a la par de «Abrir aquí»: bajarían lo mismo.
    if (following_.sessionId.isEmpty() || followClient_ || busy()) return;
    roundSources_.clear();
    for (const FollowSource& source : followSources_)
        if (source.sessionIds.contains(following_.sessionId)) roundSources_.append(source);
    roundOk_ = !roundSources_.isEmpty();
    roundPushed_ = {};
    followNextSource();
}

void ShareController::followNextSource() {
    if (followClient_) {
        followClient_->deleteLater();
        followClient_ = nullptr;
    }
    incoming_.clear();
    if (roundSources_.isEmpty()) return followRoundEnded();
    const FollowSource source = roundSources_.takeFirst();
    followClient_ = new PeerClient(source.address, followKey_, source.port, this);
    const quint64 round = followRound_;
    followClient_->sessionDetail(following_.sessionId,
                                 [this, round](Result<PeerSessionDetail> detail) {
                                     if (round != followRound_) return;
                                     if (!detail) {
                                         // Sin red con ese puesto: se intenta en la próxima vuelta.
                                         qCInfo(lcSession) << "copia continua:" << detail.error();
                                         roundOk_ = false;
                                         return followNextSource();
                                     }
                                     onFollowDetail(*detail);
                                 });
}

void ShareController::onFollowDetail(const PeerSessionDetail& detail) {
    mergeRemote(following_.sessionId, detail.sync.value(QStringLiteral("registers")).toObject());
    auto manifest = SessionManifest::fromJson(QJsonDocument(detail.session).toJson());
    if (!manifest) {
        qCWarning(lcSession) << "copia continua: session.json ilegible:" << manifest.error();
        roundOk_ = false;
        return followNextSource();
    }
    const auto sidecar = SyncSidecar::load(following_.folder);
    const QHash<QString, QString> remoteIds = photoIdsOf(detail.sync);
    for (const PeerFile& file : detail.files) {
        const QString id = remoteIds.value(file.name);
        if (sidecar && sidecar->isDeleted(id)) continue;  // eliminada en algún puesto: no vuelve
        const bool here = id.isEmpty()
                              ? QFileInfo::exists(QDir(following_.photosDir).filePath(file.name))
                              : sidecar && !localNameOf(*sidecar, id).isEmpty();
        if (here) continue;
        const Photo* photo = manifest->photo(file.name);
        incoming_.append({file, id, photo ? photo->arrivedAt : QDateTime(),
                          photo ? photo->camera : QString()});
    }
    followDownloadNext();
}

void ShareController::followDownloadNext() {
    if (incoming_.isEmpty()) return followPushMarks();
    const Incoming next = incoming_.takeFirst();
    const quint64 round = followRound_;
    followClient_->downloadPhoto(
        following_.sessionId, next.file, following_.photosDir,
        [this, round, next](Result<QString> saved) {
            if (round != followRound_) return;
            if (!saved) {
                // Las demás fotos y las marcas no esperan por esta: vuelve en otra vuelta.
                qCInfo(lcSession) << "copia continua:" << next.file.name << saved.error();
                roundOk_ = false;
                return followDownloadNext();
            }
            if (!next.photoId.isEmpty()) recordPhotoId(QFileInfo(*saved).fileName(), next.photoId);
            emit photoCopied(*saved, next.arrivedAt, next.camera);
            followDownloadNext();
        });
}

void ShareController::followPushMarks() {
    const auto sidecar = SyncSidecar::load(following_.folder);
    if (!sidecar) return followNextSource();  // aún sin marcas que mandar
    if (roundPushed_.isEmpty()) roundPushed_ = sidecar->json();
    const quint64 round = followRound_;
    followClient_->postChanges(following_.sessionId,
                               sidecar->json().value(QStringLiteral("registers")).toObject(),
                               [this, round](Status sent) {
                                   if (round != followRound_) return;
                                   if (!sent) {
                                       qCInfo(lcSession) << "copia continua:" << sent.error();
                                       roundOk_ = false;
                                   }
                                   followNextSource();
                               });
}

void ShareController::followRoundEnded() {
    if (roundOk_ && !roundPushed_.isEmpty()) {
        const QString path = pushedPathFor(following_.folder);
        QDir().mkpath(QFileInfo(path).absolutePath());
        if (Status saved = AtomicFile::write(path, QJsonDocument(roundPushed_).toJson(QJsonDocument::Compact));
            !saved)
            qCWarning(lcSession) << "copia continua: no se anotó lo mandado:" << saved.error();
    }
    roundPushed_ = {};
    refreshPending();
}

void ShareController::refreshPending() {
    if (following_.folder.isEmpty()) return setPending(0);
    QFile file(pushedPathFor(following_.folder));
    // Nunca compartida: no hay a quién deberle nada.
    if (!file.exists()) return setPending(0);
    const auto sidecar = SyncSidecar::load(following_.folder);
    if (!sidecar) return setPending(0);
    if (!file.open(QIODevice::ReadOnly) || file.size() > kMaxPushedBytes) {
        qCWarning(lcSession) << "copia continua: no se lee" << file.fileName();
        return;
    }
    const QJsonObject pushed = QJsonDocument::fromJson(file.readAll()).object();
    setPending(differences(pushed, sidecar->json()));
}

void ShareController::setPending(int pending) {
    if (pending == unsent_) return;
    unsent_ = pending;
    emit pendingChanged();
}

void ShareController::mergeRemote(const QString& sessionId, const QJsonObject& registers,
                                  const PeerDevice& device) {
    if (!store_ || (registers.isEmpty() && device.id.isEmpty())) return;
    const bool isOpen = sessionId == following_.sessionId && openMerge_;
    const std::optional<QString> folder = isOpen ? following_.folder : localFolderOf(sessionId);
    if (!folder) return;  // esa sesión no está en este puesto
    if (isOpen) {
        if (Status merged = registers.isEmpty() ? Status() : openMerge_(registers, device); !merged)
            qCWarning(lcSession) << "no se mezclaron las marcas de otro puesto:" << merged.error();
    } else if (!registers.isEmpty()) {
        auto opened = store_->load(*folder, false);
        auto merged = opened ? mergeMarks(*store_, *opened, registers)
                             : Result<MarksMerged>(fail(opened.error()));
        if (!merged)
            qCWarning(lcSession) << "no se mezclaron las marcas de otro puesto en" << *folder << ":"
                                 << merged.error();
    }
    if (device.id.isEmpty()) return;
    if (Status saved = recordLastDevice(*folder, sessionId, device); !saved)
        qCWarning(lcSession) << "no se anotó el dispositivo" << device.name << ":" << saved.error();
}

Status ShareController::recordLastDevice(const QString& folder, const QString& sessionId,
                                         const PeerDevice& device) {
    auto loaded = SyncSidecar::loadOrCreate(folder, sessionId, QString());
    if (!loaded) return fail(loaded.error());
    SyncSidecar sidecar = std::move(*loaded);
    sidecar.setLastDevice(QJsonObject{{QStringLiteral("id"), device.id},
                                      {QStringLiteral("name"), device.name},
                                      {QStringLiteral("mode"), device.mode}});
    return sidecar.save(folder);
}

Result<ShareController::MarksMerged> ShareController::mergeMarks(const SessionStore& store, OpenedSession& opened,
                                         const QJsonObject& registers) {
    auto loaded = SyncSidecar::loadOrCreate(opened.folder, opened.session.id, QString());
    if (!loaded) return fail(loaded.error());
    SyncSidecar sidecar = std::move(*loaded);
    // Sin nombres: los registros de fotos que aún no llegaron esperan a su foto.
    auto report = sidecar.merge(registers, {});
    if (!report) return fail(report.error());
    if (report->changed == 0) return MarksMerged{};
    auto trashed = store.applyMerged(opened, sidecar);
    if (!trashed) return fail(trashed.error());
    return MarksMerged{true, std::move(*trashed)};
}

void ShareController::recordPhotoId(const QString& name, const QString& photoId) const {
    auto loaded = SyncSidecar::load(following_.folder);
    SyncSidecar sidecar =
        loaded ? std::move(*loaded) : SyncSidecar::create(following_.sessionId, QString());
    // Sin registros: solo el nombre con su id. Las marcas se mezclan aparte.
    auto merged = sidecar.merge(QJsonObject(), {{name, photoId}});
    Status saved = merged ? sidecar.save(following_.folder) : Status(fail(merged.error()));
    if (!saved)
        qCWarning(lcSession) << "copia continua: no se anotó el id de" << name << ":" << saved.error();
}

}  // namespace tetherstudio

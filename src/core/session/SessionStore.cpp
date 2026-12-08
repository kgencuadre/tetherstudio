#include "core/session/SessionStore.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>
#include <QUuid>
#include <algorithm>

#include "core/session/SessionManifest.h"
#include "core/session/SessionName.h"
#include "core/session/SyncSidecar.h"
#include "core/util/AtomicFile.h"
#include "core/util/Log.h"

namespace tetherstudio {

namespace {
constexpr int kMaxFolderSuffix = 999;
}  // namespace

QString resolvePhotoPath(const QString& photosDir, const QString& folder, const QString& file) {
    const QString expected = photosDir + QLatin1Char('/') + file;
    if (photosDir == folder || QFileInfo::exists(expected)) return expected;
    const QString beside = folder + QLatin1Char('/') + file;
    return QFileInfo(beside).isFile() ? beside : expected;
}

QString OpenedSession::photosDir() const {
    const QString sub = folder + QStringLiteral("/photos");
    return QFileInfo(sub).isDir() ? sub : folder;
}

SessionStore::SessionStore(QString root) : root_(QDir(std::move(root)).absolutePath()) {}

Result<OpenedSession> SessionStore::create(const QString& name, const QDateTime& createdAt) {
    QDir base(root_);
    if (!base.mkpath(QStringLiteral(".")))
        return fail(QStringLiteral("No se pudo crear la carpeta de sesiones %1").arg(root_));

    // mkdir() falla si la carpeta ya existe: dos procesos nunca comparten sesión.
    const QString wanted = SessionName::folderName(name, createdAt);
    QString folderName = wanted;
    for (int n = 2; !base.mkdir(folderName); ++n) {
        if (n > kMaxFolderSuffix || !base.exists(folderName))
            return fail(QStringLiteral("No se pudo crear %1").arg(base.filePath(folderName)));
        folderName = QStringLiteral("%1 (%2)").arg(wanted).arg(n);
    }

    OpenedSession opened;
    opened.folder = base.filePath(folderName);
    if (!base.mkpath(folderName + QStringLiteral("/photos")))
        return fail(QStringLiteral("No se pudo crear %1/photos").arg(opened.folder));

    opened.session.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    opened.session.name = name.trimmed().isEmpty() ? SessionName::sanitize(name) : name.trimmed();
    opened.session.createdAt = createdAt;
    if (auto saved = save(opened); !saved) return fail(saved.error());
    return opened;
}

Result<OpenedSession> SessionStore::load(const QString& folder, bool backupIfDamaged) const {
    const QString path = QDir(folder).filePath(QLatin1String(SessionManifest::kFileName));
    QFile file(path);
    if (!QFileInfo(path).isFile()) return fail(QStringLiteral("%1 no es un archivo").arg(path));
    if (!file.open(QIODevice::ReadOnly))
        return fail(QStringLiteral("No se pudo leer %1: %2").arg(path, file.errorString()));
    // Lectura acotada: un session.json enorme no agota la memoria al listar sesiones.
    const QByteArray bytes = file.read(kMaxManifestBytes + 1);
    if (bytes.size() > kMaxManifestBytes)
        return fail(QStringLiteral("%1 es demasiado grande").arg(path));
    int skipped = 0;
    auto session = SessionManifest::fromJson(bytes, &skipped);
    if (!session)
        return fail(QStringLiteral("session.json de %1: %2").arg(folder, session.error()));
    OpenedSession opened{QDir(folder).absolutePath(), std::move(*session), {}};
    // Sin id en session.json: el de sync.json (lo calculó la versión de Windows);
    // si tampoco hay, uno nuevo que se escribe al guardar y la otra app conserva.
    if (opened.session.id.isEmpty()) {
        const auto sync = SyncSidecar::load(opened.folder);
        opened.session.id = sync && !sync->sessionId().isEmpty()
                                ? sync->sessionId()
                                : QUuid::createUuid().toString(QUuid::WithoutBraces);
    }
    // Una sola copia por contenido: abrir varias veces la misma sesión dañada no
    // amontona copias idénticas.
    QString existing;
    if (skipped > 0)
        for (const QFileInfo& f :
             QDir(folder).entryInfoList({QStringLiteral("session-*.json.bak")}, QDir::Files)) {
            QFile old(f.absoluteFilePath());
            if (f.size() == bytes.size() && old.open(QIODevice::ReadOnly) &&
                old.readAll() == bytes) {
                existing = f.fileName();
                break;
            }
        }
    if (skipped > 0 && backupIfDamaged && !existing.isEmpty()) {
        opened.warning = QStringLiteral(
                             "%1 entradas de session.json no se pudieron leer; copia "
                             "del original en %2")
                             .arg(skipped)
                             .arg(existing);
    } else if (skipped > 0 && backupIfDamaged) {
        const QString backup = AtomicFile::uniquePath(
            folder,
            QStringLiteral("session-%1.json.bak")
                .arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss"))));
        const bool copied = QFile::copy(path, backup);
        qCWarning(lcSession) << skipped << "entradas inválidas en" << path << "copia:" << backup;
        opened.warning =
            copied ? QStringLiteral(
                         "%1 entradas de session.json no se pudieron leer; "
                         "copia del original en %2")
                         .arg(skipped)
                         .arg(QFileInfo(backup).fileName())
                   : QStringLiteral("%1 entradas de session.json no se pudieron leer").arg(skipped);
    }
    return opened;
}

void SessionStore::keepUnreadableSync(const QString& folder, const QString& error) {
    // Uno ilegible no se pisa con uno vacío: guarda los ids y las eliminadas.
    const QString path = SyncSidecar::pathFor(folder);
    if (!QFileInfo::exists(path)) return;
    const QString backup =
        AtomicFile::uniquePath(QFileInfo(path).absolutePath(),
                               QFileInfo(path).fileName() + QStringLiteral(".bak"));
    const bool moved = QFile::rename(path, backup);
    qCWarning(lcSession) << "sync.json ilegible (" << error << "):"
                         << (moved ? "guardado como " + backup : QStringLiteral("no se pudo apartar"));
}

Status SessionStore::save(const OpenedSession& opened) const {
    if (stationId_.isEmpty()) return write(opened, std::nullopt);  // sin equipo: solo session.json
    auto sync = SyncSidecar::load(opened.folder);
    if (!sync) keepUnreadableSync(opened.folder, sync.error());
    return write(opened, sync ? std::move(*sync)
                              : SyncSidecar::create(opened.session.id, stationId_));
}

Result<QStringList> SessionStore::applyMerged(OpenedSession& opened,
                                              const SyncSidecar& merged) const {
    const QJsonObject regs = merged.json().value(QStringLiteral("registers")).toObject();
    QStringList trashed;
    for (const Photo& p : QVector<Photo>(opened.session.photos())) {
        if (merged.isDeleted(merged.photoId(p.file))) {
            const QString path = opened.photoPath(p.file);
            const bool moved = !QFileInfo::exists(path) ||
                               (useTrash_ ? QFile::moveToTrash(path) : QFile::remove(path));
            if (!moved) {
                qCWarning(lcSession) << "no se pudo mover a la papelera, eliminada en otro puesto:"
                                     << path;
                continue;
            }
            opened.session.removePhoto(p.file);
            trashed << p.file;
            continue;
        }
        const QJsonObject reg = regs.value(merged.photoId(p.file)).toObject();
        const QJsonArray picked = reg.value(QStringLiteral("picked")).toArray();
        const QJsonArray rating = reg.value(QStringLiteral("rating")).toArray();
        if (!picked.isEmpty()) opened.session.setPicked(p.file, picked.at(0).toBool());
        if (!rating.isEmpty()) opened.session.setRating(p.file, rating.at(0).toInt());
    }
    if (Status written = write(opened, merged); !written) return fail(written.error());
    return trashed;
}

Status SessionStore::recordDeleted(const QString& folder, const QStringList& photoIds) const {
    if (stationId_.isEmpty()) return {};  // sin equipo no hay sync.json
    auto sync = SyncSidecar::load(folder);
    if (!sync) return fail(sync.error());
    if (sync->markDeleted(photoIds, stationId_, QDateTime::currentMSecsSinceEpoch()) == 0) return {};
    return sync->save(folder);
}

Status SessionStore::write(const OpenedSession& opened, std::optional<SyncSidecar> sidecar) const {
    // Se parte del archivo actual para no perder lo que escribió otra app.
    // El archivo se cierra antes de reemplazarlo: en Windows no se puede reemplazar un
    // archivo abierto («Acceso denegado») y la sesión nunca se guardaba.
    const QJsonObject base = [&opened] {
        QFile current(opened.manifestPath());
        if (!current.open(QIODevice::ReadOnly)) return QJsonObject();
        const QJsonDocument doc = QJsonDocument::fromJson(current.readAll());
        return doc.isObject() ? doc.object() : QJsonObject();
    }();
    const QByteArray manifest = SessionManifest::toJson(opened.session, base);
    if (Status written = AtomicFile::write(opened.manifestPath(), manifest); !written)
        return written;
    if (!sidecar) return {};
    // Archivo lateral: ids de foto, marcas HLC de lo que cambió y huella de lo escrito.
    sidecar->recordSave(
        opened.session, manifest, stationId_, QDateTime::currentMSecsSinceEpoch(),
        [&opened](const QString& file) { return QFileInfo(opened.photoPath(file)).size(); });
    if (Status saved = sidecar->save(opened.folder); !saved)
        return fail(
            QStringLiteral("session.json se guardó, pero sync.json no: %1").arg(saved.error()));
    return {};
}

Status SessionStore::assignProfile(const QString& folder, const QString& profileId) const {
    if (profileId.isEmpty()) return fail(QStringLiteral("Falta el perfil"));
    if (!isSessionFolder(folder))
        return fail(QStringLiteral("%1 no es una carpeta de sesión").arg(folder));
    auto opened = load(folder, false);
    if (!opened) return fail(opened.error());
    if (!opened->session.origin.profileId.isEmpty())
        return fail(QStringLiteral("La sesión ya tiene perfil"));
    opened->session.origin.profileId = profileId;
    return save(*opened);
}

Status SessionStore::reconcileSync(const OpenedSession& opened) const {
    if (stationId_.isEmpty()) return {};
    auto sync = SyncSidecar::load(opened.folder);
    if (!sync) return {};  // se crea al guardar, sin marcar nada como «legacy»
    QFile file(opened.manifestPath());
    if (!file.open(QIODevice::ReadOnly))
        return fail(QStringLiteral("No se pudo leer session.json"));
    if (!sync->reconcileOnOpen(opened.session, file.read(kMaxManifestBytes + 1), hostName_,
                               QDateTime::currentMSecsSinceEpoch()))
        return {};
    return sync->save(opened.folder);
}

QFileInfoList SessionStore::candidateFolders() const {
    QFileInfoList out;
    QSet<QString> seen;  // la misma carpeta puede estar dos veces entre las raíces
    for (const QString& root : QStringList{root_} + olderRoots_) {
        const QFileInfo info(root);
        const QString canonical = info.canonicalFilePath();
        if (canonical.isEmpty() || seen.contains(canonical)) continue;
        seen.insert(canonical);
        out << QDir(info.absoluteFilePath()).entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot);
    }
    return out;
}

namespace {

void addMosaicFiles(SessionSummary& summary, const OpenedSession& opened) {
    QVector<Photo> shown;
    for (const Photo& p : opened.session.photos())
        if (p.renderable) shown << p;
    QVector<Photo> starred;
    for (const Photo& p : std::as_const(shown)) {
        if (p.rating > 0)
            starred << p;
        else if (p.picked)
            summary.unratedPickedFiles << opened.photoPath(p.file);
    }
    // A igualdad de estrellas, en el orden en que se dispararon.
    std::stable_sort(starred.begin(), starred.end(),
                     [](const Photo& a, const Photo& b) { return a.rating > b.rating; });
    for (const Photo& p : std::as_const(starred)) summary.starredFiles << opened.photoPath(p.file);
    const qsizetype step = std::max<qsizetype>(1, shown.size() / SessionStore::kSampleFiles);
    for (qsizetype i = 0;
         i < shown.size() && summary.sampleFiles.size() < SessionStore::kSampleFiles; i += step)
        summary.sampleFiles << opened.photoPath(shown.at(i).file);
}

}  // namespace

QVector<SessionSummary> SessionStore::list() const {
    QVector<SessionSummary> out;
    for (const QFileInfo& entry : candidateFolders()) {
        const auto loaded = load(entry.absoluteFilePath(), false);  // listar no deja copias
        if (!loaded) {
            // Solo carpetas que parecen sesiones; el resto de la raíz se ignora.
            if (QFileInfo::exists(QDir(entry.absoluteFilePath())
                                      .filePath(QLatin1String(SessionManifest::kFileName)))) {
                SessionSummary broken;
                broken.folder = entry.absoluteFilePath();
                broken.name = entry.fileName();
                broken.error = loaded.error();
                out.push_back(std::move(broken));
            }
            continue;
        }
        const Session& s = loaded->session;
        SessionSummary summary;
        summary.folder = loaded->folder;
        summary.id = s.id;
        summary.name = s.name;
        summary.createdAt = s.createdAt;
        summary.photoCount = static_cast<int>(s.photos().size());
        summary.pickedCount = s.pickedCount();
        const auto picked = s.filtered(PhotoFilter::Picked);
        // Repartidas por la sesión, no solo las primeras.
        const qsizetype step = std::max<qsizetype>(1, picked.size() / kMaxPickedFiles);
        for (qsizetype i = 0; i < picked.size() && summary.pickedFiles.size() < kMaxPickedFiles;
             i += step)
            summary.pickedFiles << loaded->photoPath(picked.at(i).file);
        if (s.deal) summary.sessionType = s.deal->sessionType;
        summary.profileId = s.origin.profileId;
        addMosaicFiles(summary, *loaded);
        if (!picked.isEmpty())
            summary.coverFile = loaded->photoPath(picked.first().file);
        else if (!s.photos().isEmpty())
            summary.coverFile = loaded->photoPath(s.photos().first().file);
        out.push_back(std::move(summary));
    }
    std::sort(out.begin(), out.end(), [](const SessionSummary& a, const SessionSummary& b) {
        return a.createdAt > b.createdAt;
    });
    return out;
}

bool SessionStore::isSessionFolder(const QString& folder) const {
    const QFileInfo info(folder);
    if (info.isSymLink()) return false;
    const QString canonical = info.canonicalFilePath();
    if (canonical.isEmpty()) return false;
    // Solo hijos directos de una raíz que tengan session.json: nunca «photos/» ni otra carpeta.
    const QString parent = QFileInfo(canonical).absolutePath();
    const QStringList roots = QStringList{root_} + olderRoots_;
    const bool inside = std::any_of(roots.cbegin(), roots.cend(), [&](const QString& root) {
        const QString canonicalRoot = QFileInfo(root).canonicalFilePath();
        return !canonicalRoot.isEmpty() && canonical != canonicalRoot && parent == canonicalRoot;
    });
    // Una raíz dentro de otra tampoco es una sesión.
    const bool isRoot = std::any_of(roots.cbegin(), roots.cend(), [&](const QString& root) {
        return QFileInfo(root).canonicalFilePath() == canonical;
    });
    if (!inside || isRoot) return false;
    return QFileInfo(QDir(canonical).filePath(QLatin1String(SessionManifest::kFileName))).isFile();
}

Status SessionStore::remove(const QString& folder) const {
    if (!isSessionFolder(folder))
        return fail(QStringLiteral("La carpeta %1 no es una sesión de %2").arg(folder, root_));
    const QString canonical = QFileInfo(folder).canonicalFilePath();
    if (useTrash_) {
        // Si la papelera no está disponible no se borra a la fuerza: las fotos son del cliente.
        if (QFile::moveToTrash(canonical)) return {};
        return fail(QStringLiteral("No se pudo mover %1 a la papelera").arg(folder));
    }
    if (QDir(canonical).removeRecursively()) return {};
    return fail(QStringLiteral("No se pudo eliminar %1").arg(folder));
}

}  // namespace tetherstudio

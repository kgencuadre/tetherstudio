#include "core/session/SyncSidecar.h"

#include "core/session/SessionName.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QUuid>

#include "core/util/AtomicFile.h"

namespace tetherstudio {

// --- Reloj --------------------------------------------------------------------

QString Hlc::toString() const { return QStringLiteral("%1:%2:%3").arg(ms).arg(counter).arg(actor); }

std::optional<Hlc> Hlc::parse(const QString& text) {
    // El actor puede llevar «:» (p. ej. «legacy:estudio-mac»): se parte solo dos veces.
    const qsizetype a = text.indexOf(QLatin1Char(':'));
    const qsizetype b = a < 0 ? -1 : text.indexOf(QLatin1Char(':'), a + 1);
    if (a <= 0 || b <= a + 1 || b + 1 >= text.size()) return std::nullopt;
    bool okMs = false, okCounter = false;
    Hlc h;
    h.ms = text.left(a).toLongLong(&okMs);
    h.counter = text.mid(a + 1, b - a - 1).toInt(&okCounter);
    h.actor = text.mid(b + 1);
    if (!okMs || !okCounter || h.ms < 0 || h.counter < 0) return std::nullopt;
    return h;
}

Hlc HlcClock::tick(qint64 wallMs) {
    if (wallMs > ms_) {
        ms_ = wallMs;
        counter_ = 0;
    } else {
        ++counter_;  // mismo ms o reloj atrás: nunca retrocede
    }
    return {ms_, counter_, actor_};
}

void HlcClock::observe(const Hlc& seen) {
    if (seen.ms > ms_ || (seen.ms == ms_ && seen.counter > counter_)) {
        ms_ = seen.ms;
        counter_ = seen.counter;
    }
}

// --- Archivo lateral ------------------------------------------------------------

namespace {

const QString kPhotos = QStringLiteral("photos");
const QString kRegisters = QStringLiteral("registers");
const QString kPicked = QStringLiteral("picked");
const QString kRating = QStringLiteral("rating");
const QString kDeleted = QStringLiteral("deleted");

/// Marca de un valor `[valor, "hlc"]`; vacía si no lo es.
std::optional<Hlc> stampOf(const QJsonValue& value) {
    if (!value.isArray()) return std::nullopt;
    return Hlc::parse(value.toArray().at(1).toString());
}

QByteArray textOf(const QJsonValue& value) {
    return QJsonDocument(QJsonArray{value}).toJson(QJsonDocument::Compact);
}

/// ¿Debe `remote` reemplazar a `local`? Orden total: marca, luego valor como texto.
bool remoteWins(const QJsonValue& local, const QJsonValue& remote) {
    const auto theirs = stampOf(remote);
    if (!theirs) return false;  // ilegible: no gana a nada
    const auto ours = stampOf(local);
    if (!ours) return local.isUndefined() || local.isArray();
    if (*ours < *theirs) return true;
    if (*theirs < *ours) return false;
    return textOf(local) < textOf(remote);
}

constexpr int kMaxStampLength = 128;
constexpr int kMaxMarksPerRegister = 16;
constexpr int kMaxMarkNameLength = 32;
constexpr int kMaxTextValueLength = 64;

bool isMark(const QJsonValue& value) {
    const QJsonArray mark = value.toArray();
    const QJsonValue v = mark.at(0);
    const QString stamp = mark.at(1).toString();
    const bool shortValue =
        v.isBool() || v.isDouble() || (v.isString() && v.toString().size() <= kMaxTextValueLength);
    return value.isArray() && mark.size() == 2 && shortValue && !stamp.isEmpty() &&
           stamp.size() <= kMaxStampLength;
}

/// Solo marcas «[valor corto, "hlc"]», también las de una versión más nueva: sin marca
/// o con otra forma no entran, para que otro puesto no pueda llenar sync.json de basura.
QJsonObject validMarks(const QJsonObject& remote) {
    QJsonObject out;
    for (auto it = remote.begin(); it != remote.end() && out.size() < kMaxMarksPerRegister; ++it)
        if (it.key().size() <= kMaxMarkNameLength && isMark(it.value()))
            out.insert(it.key(), it.value());
    return out;
}

/// Mezcla un registro; devuelve cuántas claves tomó de `remote`.
int mergeRegister(QJsonObject& local, const QJsonObject& remote) {
    int taken = 0;
    for (auto it = remote.begin(); it != remote.end(); ++it) {
        const QJsonValue mine = local.value(it.key());
        // Sin marca solo se copia lo que aquí falta: nunca pisa nada.
        const bool take = stampOf(it.value()) ? remoteWins(mine, it.value())
                                              : mine.isUndefined();
        if (take) {
            local.insert(it.key(), it.value());
            ++taken;
        }
    }
    return taken;
}

/// «A.JPG» → «A-2.JPG», «A-3.JPG»…: el primero que no esté en `photos`.
QString freeNameFor(const QJsonObject& photos, const QString& name) {
    const qsizetype dot = name.lastIndexOf(QLatin1Char('.'));
    const QString base = dot > 0 ? name.left(dot) : name;
    const QString ext = dot > 0 ? name.mid(dot) : QString();
    for (int n = 2;; ++n)
        if (const QString candidate = QStringLiteral("%1-%2%3").arg(base, QString::number(n), ext);
            !photos.contains(candidate))
            return candidate;
}

QString newId() { return QUuid::createUuid().toString(QUuid::WithoutBraces); }

}  // namespace

QString SyncSidecar::pathFor(const QString& sessionFolder) {
    return QDir(sessionFolder).filePath(QStringLiteral(".tetherstudio/sync.json"));
}

QString SyncSidecar::hashOf(const QByteArray& manifest) {
    return QString::fromLatin1(
        QCryptographicHash::hash(manifest, QCryptographicHash::Sha256).toHex());
}

SyncSidecar SyncSidecar::create(const QString& sessionId, const QString& stationId) {
    return SyncSidecar(QJsonObject{{QStringLiteral("schemaVersion"), kSchemaVersion},
                                   {QStringLiteral("sessionId"), sessionId},
                                   {QStringLiteral("originStationId"), stationId},
                                   {kPhotos, QJsonObject{}},
                                   {kRegisters, QJsonObject{}},
                                   {QStringLiteral("lastProjectionHash"), QString()},
                                   {QStringLiteral("serverSeq"), 0}});
}

Result<SyncSidecar> SyncSidecar::fromJson(const QByteArray& json) {
    const QJsonDocument doc = QJsonDocument::fromJson(json);
    if (!doc.isObject()) return fail(QStringLiteral("sync.json no es un objeto JSON"));
    if (doc.object().value(QStringLiteral("schemaVersion")).toInt(0) > kSchemaVersion)
        return fail(QStringLiteral("sync.json es de una versión más nueva de la app"));
    return SyncSidecar(doc.object());
}

Result<SyncSidecar> SyncSidecar::load(const QString& sessionFolder) {
    QFile f(pathFor(sessionFolder));
    if (!f.open(QIODevice::ReadOnly)) return fail(QStringLiteral("No hay sync.json"));
    const QByteArray data = f.read(kMaxBytes + 1);
    if (data.size() > kMaxBytes) return fail(QStringLiteral("sync.json demasiado grande"));
    return fromJson(data);
}

Result<SyncSidecar> SyncSidecar::loadOrCreate(const QString& sessionFolder, const QString& sessionId,
                                              const QString& stationId) {
    if (!QFileInfo::exists(pathFor(sessionFolder))) return create(sessionId, stationId);
    return load(sessionFolder);
}

Status SyncSidecar::save(const QString& sessionFolder) const {
    if (!QDir(sessionFolder).mkpath(QStringLiteral(".tetherstudio")))
        return fail(QStringLiteral("No se pudo crear la carpeta .tetherstudio"));
    return AtomicFile::write(pathFor(sessionFolder),
                             QJsonDocument(json_).toJson(QJsonDocument::Indented));
}

QString SyncSidecar::sessionId() const {
    return json_.value(QStringLiteral("sessionId")).toString();
}

QString SyncSidecar::photoId(const QString& file) const {
    return json_.value(kPhotos)
        .toObject()
        .value(file)
        .toObject()
        .value(QStringLiteral("photoId"))
        .toString();
}

bool SyncSidecar::isDeleted(const QString& photoId) const {
    return json_.value(kRegisters)
        .toObject()
        .value(photoId)
        .toObject()
        .value(kDeleted)
        .toArray()
        .at(0)
        .toBool(false);
}

int SyncSidecar::markDeleted(const QStringList& photoIds, const QString& stationId, qint64 nowMs) {
    HlcClock clock = clockFor(stationId);
    QJsonObject regs = json_.value(kRegisters).toObject();
    int marked = 0;
    for (const QString& id : photoIds) {
        if (id.isEmpty() || isDeleted(id)) continue;
        QJsonObject reg = regs.value(id).toObject();
        reg.insert(kDeleted, QJsonArray{true, clock.tick(nowMs).toString()});
        regs.insert(id, reg);
        json_.insert(kRegisters, regs);  // isDeleted ve las anteriores de esta misma lista
        ++marked;
    }
    return marked;
}

HlcClock SyncSidecar::clockFor(const QString& actor) const {
    // El reloj se adelanta a todas las marcas ya escritas, de cualquier equipo.
    HlcClock clock(actor);
    const QJsonObject regs = json_.value(kRegisters).toObject();
    for (auto it = regs.begin(); it != regs.end(); ++it)
        for (const QString& key : {kPicked, kRating, kDeleted})
            if (const auto h =
                    Hlc::parse(it.value().toObject().value(key).toArray().at(1).toString()))
                clock.observe(*h);
    return clock;
}

void SyncSidecar::assignPhotoIds(const Session& session,
                                 const std::function<qint64(const QString&)>& sizeOf) {
    QJsonObject photos = json_.value(kPhotos).toObject();
    QJsonObject current;
    for (const Photo& p : session.photos()) {
        QJsonObject entry = photos.value(p.file).toObject();
        if (entry.value(QStringLiteral("photoId")).toString().isEmpty())
            entry.insert(QStringLiteral("photoId"), newId());
        entry.insert(QStringLiteral("size"), double(sizeOf(p.file)));
        current.insert(p.file, entry);
    }
    // Las borradas salen de «photos» (su nombre queda libre) pero no de «registers».
    json_.insert(kPhotos, current);
}

int SyncSidecar::stampDifferences(const Session& session, HlcClock& clock, qint64 nowMs) {
    QJsonObject regs = json_.value(kRegisters).toObject();
    int changed = 0;
    for (const Photo& p : session.photos()) {
        const QString id = photoId(p.file);
        if (id.isEmpty()) continue;
        QJsonObject reg = regs.value(id).toObject();
        const QJsonArray picked = reg.value(kPicked).toArray();
        const QJsonArray rating = reg.value(kRating).toArray();
        // Sin registro vale lo de siempre: no elegida y sin estrellas.
        if (picked.at(0).toBool(false) != p.picked) {
            reg.insert(kPicked, QJsonArray{p.picked, clock.tick(nowMs).toString()});
            ++changed;
        }
        if (rating.at(0).toInt(0) != p.rating) {
            reg.insert(kRating, QJsonArray{p.rating, clock.tick(nowMs).toString()});
            ++changed;
        }
        if (!reg.isEmpty()) regs.insert(id, reg);
    }
    json_.insert(kRegisters, regs);
    return changed;
}

void SyncSidecar::recordSave(const Session& session, const QByteArray& manifest,
                             const QString& stationId, qint64 nowMs,
                             const std::function<qint64(const QString&)>& sizeOf) {
    assignPhotoIds(session, sizeOf);
    HlcClock clock = clockFor(stationId);
    stampDifferences(session, clock, nowMs);
    json_.insert(QStringLiteral("schemaVersion"), kSchemaVersion);
    if (json_.value(QStringLiteral("sessionId")).toString().isEmpty() && !session.id.isEmpty())
        json_.insert(QStringLiteral("sessionId"), session.id);
    json_.insert(QStringLiteral("lastProjectionHash"), hashOf(manifest));
}

bool SyncSidecar::reconcileOnOpen(const Session& session, const QByteArray& manifest,
                                  const QString& hostName, qint64 nowMs) {
    if (json_.value(QStringLiteral("lastProjectionHash")).toString() == hashOf(manifest))
        return false;
    HlcClock clock = clockFor(QStringLiteral("legacy:") + hostName);
    // Una foto nueva que trajo la otra app necesita su id antes de registrarla.
    QJsonObject photos = json_.value(kPhotos).toObject();
    for (const Photo& p : session.photos())
        if (!photos.contains(p.file))
            photos.insert(p.file, QJsonObject{{QStringLiteral("photoId"), newId()},
                                              {QStringLiteral("size"), 0}});
    json_.insert(kPhotos, photos);
    const int changed = stampDifferences(session, clock, nowMs);
    json_.insert(QStringLiteral("lastProjectionHash"), hashOf(manifest));
    return changed > 0;
}

Result<MergeReport> SyncSidecar::merge(const QJsonObject& remoteRegisters,
                                       const QHash<QString, QString>& photoIds) {
    if (remoteRegisters.size() > kMaxRegisters)
        return fail(QStringLiteral("Demasiados registros remotos: %1").arg(remoteRegisters.size()));
    for (auto it = remoteRegisters.begin(); it != remoteRegisters.end(); ++it)
        if (!it.value().isObject() || it.key().isEmpty() || it.key().size() > kMaxIdLength)
            return fail(QStringLiteral("Registro remoto dañado: %1").arg(it.key().left(kMaxIdLength)));

    MergeReport report;
    QJsonObject regs = json_.value(kRegisters).toObject();
    for (auto it = remoteRegisters.begin(); it != remoteRegisters.end(); ++it) {
        QJsonObject reg = regs.value(it.key()).toObject();
        const int taken = mergeRegister(reg, validMarks(it.value().toObject()));
        if (taken == 0) continue;
        regs.insert(it.key(), reg);
        report.changed += taken;
    }
    json_.insert(kRegisters, regs);

    QJsonObject photos = json_.value(kPhotos).toObject();
    QHash<QString, QString> nameOfId;
    for (auto it = photos.begin(); it != photos.end(); ++it)
        nameOfId.insert(it.value().toObject().value(QStringLiteral("photoId")).toString(),
                        it.key());
    for (auto it = photoIds.begin(); it != photoIds.end(); ++it) {
        if (it.value().isEmpty() || isDeleted(it.value())) continue;  // eliminada: no vuelve
        if (!SessionName::isSafeFileName(it.key())) continue;  // nunca fuera de la carpeta
        if (const QString known = nameOfId.value(it.value()); !known.isEmpty()) {
            if (known != it.key()) report.renamed.insert(it.key(), known);
            continue;  // ya está aquí (quizá con otro nombre)
        }
        const QString name = photos.contains(it.key()) ? freeNameFor(photos, it.key()) : it.key();
        photos.insert(name, QJsonObject{{QStringLiteral("photoId"), it.value()},
                                        {QStringLiteral("size"), 0}});
        nameOfId.insert(it.value(), name);
        if (name != it.key()) report.renamed.insert(it.key(), name);
        ++report.photosAdded;
    }
    json_.insert(kPhotos, photos);
    return report;
}

}  // namespace tetherstudio

#pragma once

#include <QByteArray>
#include <QHash>
#include <QJsonObject>
#include <QString>
#include <functional>
#include <optional>

#include "core/session/Session.h"
#include "core/util/Result.h"

namespace tetherstudio {

/// Marca de un reloj lógico híbrido: «ms:contador:actor». Se ordena por ms,
/// luego contador y luego actor (desempate fijo, igual en todos los equipos).
struct Hlc {
    qint64 ms = 0;
    int counter = 0;
    QString actor;

    QString toString() const;
    static std::optional<Hlc> parse(const QString& text);
    friend bool operator<(const Hlc& a, const Hlc& b) {
        if (a.ms != b.ms) return a.ms < b.ms;
        if (a.counter != b.counter) return a.counter < b.counter;
        return a.actor < b.actor;
    }
};

/// Reloj que nunca retrocede: si el del equipo va atrás, se mantiene la ms y sube
/// el contador; al ver marcas de otros equipos se adelanta a ellas.
class HlcClock {
public:
    explicit HlcClock(QString actor) : actor_(std::move(actor)) {}
    Hlc tick(qint64 wallMs);
    void observe(const Hlc& seen);

private:
    QString actor_;
    qint64 ms_ = 0;
    int counter_ = -1;
};

/// Resultado de fusionar los registros de otro puesto.
struct MergeReport {
    int changed = 0;      ///< valores que tomó del otro puesto
    int photosAdded = 0;  ///< nombres de foto nuevos para este puesto
    /// Fotos del otro puesto cuyo nombre aquí es de otra foto: nombre allí → nombre aquí.
    QHash<QString, QString> renamed;
};

/// Archivo lateral `<sesión>/.tetherstudio/sync.json`, común con la versión de
/// Windows (base para sincronizar en el futuro; por ahora solo local):
///   { schemaVersion, sessionId, originStationId,
///     photos: { "<nombre>": { photoId, size } },
///     registers: { "<photoId>": { picked: [bool, "<hlc>"], rating: [0..5, "<hlc>"],
///                                 deleted: [true, "<hlc>"] } },
///     lastDevice: { id, name, mode },
///     lastProjectionHash: "<sha256 del último session.json escrito por esta app>",
///     serverSeq }
/// Las claves que no conoce se conservan.
class SyncSidecar {
public:
    static constexpr int kSchemaVersion = 2;
    /// Tope al leer sync.json: uno más grande se rechaza en vez de cargarlo entero.
    static constexpr qint64 kMaxBytes = 16LL * 1024 * 1024;
    /// Tope de registros que acepta una mezcla, y de largo del id de cada uno.
    static constexpr int kMaxRegisters = 100'000;
    static constexpr int kMaxIdLength = 64;
    static QString pathFor(const QString& sessionFolder);
    static QString hashOf(const QByteArray& manifest);

    static SyncSidecar create(const QString& sessionId, const QString& stationId);
    static Result<SyncSidecar> fromJson(const QByteArray& json);
    static Result<SyncSidecar> load(const QString& sessionFolder);
    /// Crea uno nuevo solo si no hay sync.json; uno ilegible o más nuevo es un error,
    /// para que quien guarda después no lo pise con uno vacío.
    static Result<SyncSidecar> loadOrCreate(const QString& sessionFolder, const QString& sessionId,
                                            const QString& stationId);
    Status save(const QString& sessionFolder) const;

    QString sessionId() const;
    QString photoId(const QString& file) const;
    /// La foto `photoId` se eliminó en algún puesto (registro `deleted`).
    bool isDeleted(const QString& photoId) const;
    /// Anota como eliminadas las fotos `photoIds`, firmadas por `stationId`; las que ya
    /// lo estaban no se vuelven a marcar. Devuelve cuántas marcó.
    int markDeleted(const QStringList& photoIds, const QString& stationId, qint64 nowMs);
    const QJsonObject& json() const { return json_; }
    /// El último dispositivo (móvil) que mandó cambios: `lastDevice: { id, name, mode }`.
    void setLastDevice(const QJsonObject& device) { json_.insert(QStringLiteral("lastDevice"), device); }

    /// Tras escribir `manifest`: ids para las fotos nuevas (y se libera el nombre
    /// de las borradas), marca con `stationId` solo lo que cambió y guarda la huella.
    void recordSave(const Session& session, const QByteArray& manifest, const QString& stationId,
                    qint64 nowMs, const std::function<qint64(const QString&)>& sizeOf);
    /// Al abrir: si la huella no coincide, otra app cambió session.json y las
    /// diferencias se registran como «legacy:<equipo>». true si hubo que marcar algo.
    bool reconcileOnOpen(const Session& session, const QByteArray& manifest,
                         const QString& hostName, qint64 nowMs);
    /// Mezcla los registros de otro puesto: en cada clave gana la marca HLC mayor
    /// (empate: el valor mayor como texto), así que da igual el orden y repetirla no
    /// cambia nada. Conserva las claves que no conoce. `photoIds` (nombre → id) añade
    /// los nombres que aquí no hay, con el id de origen (nunca los de fotos eliminadas);
    /// si el nombre ya es de otra foto,
    /// la que llega se llama «<nombre>-2» (o el primer número libre). Si algún
    /// registro no es un objeto, falla sin tocar nada.
    Result<MergeReport> merge(const QJsonObject& remoteRegisters,
                              const QHash<QString, QString>& photoIds);

private:
    explicit SyncSidecar(QJsonObject json) : json_(std::move(json)) {}
    /// Marca lo que difiere de los registros. Devuelve cuántos registros cambió.
    int stampDifferences(const Session& session, HlcClock& clock, qint64 nowMs);
    void assignPhotoIds(const Session& session,
                        const std::function<qint64(const QString&)>& sizeOf);
    HlcClock clockFor(const QString& actor) const;

    QJsonObject json_;
};

}  // namespace tetherstudio

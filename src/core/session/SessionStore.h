#pragma once

#include <QDateTime>
#include <QFileInfo>
#include <QString>
#include <QVector>
#include <optional>

#include "core/session/Session.h"
#include "core/session/SyncSidecar.h"
#include "core/util/Result.h"

namespace tetherstudio {

/// Ruta de una foto: en `photosDir`; si no está ahí y sí en `folder`, en `folder`
/// (sesiones de la versión anterior en las que esta app ya guardó fotos nuevas).
QString resolvePhotoPath(const QString& photosDir, const QString& folder, const QString& file);

/// Sesión abierta: su estado y la carpeta donde vive.
struct OpenedSession {
    QString folder;
    Session session;
    /// Aviso de la carga (entradas del manifiesto descartadas, copia de seguridad…).
    QString warning;

    /// «photos/», o la propia carpeta en las sesiones de la versión anterior, que
    /// dejan las fotos junto a session.json.
    QString photosDir() const;
    QString manifestPath() const { return folder + QStringLiteral("/session.json"); }
    QString photoPath(const QString& file) const {
        return resolvePhotoPath(photosDir(), folder, file);
    }
};

/// Resumen para la lista de sesiones anteriores.
struct SessionSummary {
    QString folder;
    QString id;
    QString name;
    QDateTime createdAt;
    int photoCount = 0;
    int pickedCount = 0;
    QString coverFile;        ///< ruta absoluta de la portada (primera elegida, o primera foto)
    QString error;            ///< no vacío si session.json no se pudo leer: la sesión no se esconde
    QStringList pickedFiles;  ///< rutas de las elegidas, para que la tarjeta las vaya mostrando
    QString sessionType;      ///< del paquete, si tiene
    QString profileId;        ///< perfil con que se creó; vacío si no se sabe
    // Para el mosaico de Inicio (rutas de fotos que se pueden mostrar).
    QStringList starredFiles = {};        ///< con estrellas, de más a menos
    QStringList unratedPickedFiles = {};  ///< elegidas sin estrellas
    QStringList sampleFiles = {};         ///< repartidas por la sesión, para cuando no hay marcas
};

/// ¿Se muestra la sesión con el perfil activo? Sin perfil activo o con «mostrar
/// todas», sí. Si no, solo se esconden las de OTRO perfil de este equipo. Las de
/// versiones anteriores (sin perfil), las de un perfil que aquí no existe y las que
/// no se pueden leer se ven siempre: nunca desaparece el trabajo de nadie.
inline bool isVisibleFor(const SessionSummary& s, const QString& activeProfileId, bool showAll,
                         const QStringList& knownProfileIds) {
    return showAll || activeProfileId.isEmpty() || !s.error.isEmpty() ||
           s.profileId == activeProfileId || !knownProfileIds.contains(s.profileId);
}

/// Carpetas de sesión bajo una raíz:
///   <raíz>/<yyyy-MM-dd Nombre>/session.json
///   <raíz>/<yyyy-MM-dd Nombre>/photos/…
/// Las de la versión anterior tienen las fotos junto a session.json y pueden estar
/// en otras carpetas (setOlderRoots): se listan, abren y borran igual, sin moverlas.
class SessionStore {
public:
    /// Elegidas que se guardan en el resumen de cada sesión (las tarjetas rotan entre ellas).
    static constexpr int kMaxPickedFiles = 12;
    /// Muestra repartida de cada sesión: un turno del mosaico a pantalla completa
    /// (mosaic::kWallTiles); en Inicio se toman 6 de ellas.
    static constexpr int kSampleFiles = 36;
    explicit SessionStore(QString root);

    const QString& root() const { return root_; }
    /// Carpetas de sesiones de versiones anteriores. Aquí nunca se crean sesiones.
    void setOlderRoots(QStringList roots) { olderRoots_ = std::move(roots); }
    void setUseTrash(bool useTrash) { useTrash_ = useTrash; }
    /// Equipo que firma los cambios en sync.json (UUID guardado en los ajustes) y
    /// nombre del equipo para lo que cambie otra app («legacy:<nombre>»).
    void setStation(QString stationId, QString hostName) {
        stationId_ = std::move(stationId);
        hostName_ = std::move(hostName);
    }
    /// Al abrir una sesión: si otra app cambió session.json desde la última vez que
    /// esta lo escribió, sus cambios se anotan en sync.json. Sin sync.json, nada.
    Status reconcileSync(const OpenedSession& opened) const;

    Result<OpenedSession> create(const QString& name, const QDateTime& createdAt);
    /// Si el manifiesto tenía entradas inválidas, guarda antes una copia
    /// `session-<fecha>.json.bak` para que el siguiente save() no las borre sin rastro.
    Result<OpenedSession> load(const QString& folder, bool backupIfDamaged = true) const;
    Status save(const OpenedSession& opened) const;
    /// Tras fusionar lo de otro puesto: pasa elegidas y estrellas de `merged` a la
    /// sesión y la guarda con ese sync.json, sin volver a sellar lo que vino de fuera.
    /// Las fotos eliminadas en otro puesto van a la papelera (nunca se borran del todo
    /// salvo con `setUseTrash(false)`) y salen de la sesión; si el archivo no se puede
    /// mover, la foto se queda. Devuelve los nombres que se fueron a la papelera.
    Result<QStringList> applyMerged(OpenedSession& opened, const SyncSidecar& merged) const;
    /// Aparta un sync.json ilegible como «sync.json.bak» antes de crear otro.
    static void keepUnreadableSync(const QString& folder, const QString& error);
    /// Tras eliminar fotos de una sesión guardada: anota en su sync.json que
    /// `photoIds` se eliminaron, para que los otros puestos también las quiten.
    Status recordDeleted(const QString& folder, const QStringList& photoIds) const;
    QVector<SessionSummary> list() const;
    /// Asigna un perfil a una sesión que no tiene (las de versiones anteriores). Solo
    /// carpetas de sesión de sus raíces; si ya tiene perfil, error. Conserva las claves
    /// de session.json que esta app no conoce.
    Status assignProfile(const QString& folder, const QString& profileId) const;

    /// Manda la sesión a la papelera, o la borra si `setUseTrash(false)`. Si la
    /// papelera falla, devuelve error y no borra. Solo acepta hijos directos de una
    /// de sus raíces con session.json, nunca enlaces simbólicos.
    Status remove(const QString& folder) const;

    /// Tope de session.json: unas 100 000 fotos.
    static constexpr qint64 kMaxManifestBytes = 16LL * 1024 * 1024;

private:
    /// Escribe session.json y, con `sidecar`, sync.json (marcando solo lo que difiera).
    Status write(const OpenedSession& opened, std::optional<SyncSidecar> sidecar) const;
    bool isSessionFolder(const QString& folder) const;
    /// Subcarpetas de todas las raíces, sin repetir raíces.
    QFileInfoList candidateFolders() const;

    QString root_;
    QStringList olderRoots_;
    bool useTrash_ = true;
    QString stationId_;
    QString hostName_;
};

}  // namespace tetherstudio

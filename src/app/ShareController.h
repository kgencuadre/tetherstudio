#pragma once

#include <QHostAddress>
#include <QDateTime>
#include <QObject>
#include <QSet>
#include <QString>
#include <QTimer>
#include <QVector>
#include <functional>
#include <optional>

#include "core/network/PeerClient.h"
#include "core/network/PeerServer.h"
#include "core/session/SessionStore.h"
#include "core/util/Result.h"

namespace tetherstudio {

class StudioProfiles;

/// Abre en este puesto una sesión de otro: crea la carpeta local con el mismo id,
/// copia session.json y sync.json y luego las fotos, una a una, con progreso. Si la
/// sesión ya está aquí, mezcla elegidas y estrellas, añade las fotos nuevas y copia
/// solo los archivos que faltan. Primero se escriben los datos y después las fotos:
/// si la copia se corta, la sesión ya existe y la siguiente vez sigue donde quedó.
///
/// Copia continua: con una sesión abierta aquí, cada kFollowMs pide su detalle a los
/// puestos que también la tienen, trae las fotos cuyo id aún no está aquí, mezcla sus
/// elegidas y estrellas y les manda las de aquí (gana la marca HLC más reciente).
///
/// Sin red: lo que aún no recibió ningún otro puesto queda pendiente. La cola es el
/// estado entero: `.tetherstudio/pushed.json` guarda lo último que llegó a todos y lo
/// pendiente es la diferencia con sync.json. Al volver el otro puesto, la siguiente
/// vuelta se lo manda todo y la mezcla por HLC lo pone al día.
class ShareController : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool busy READ busy NOTIFY progressChanged)
    Q_PROPERTY(int done READ done NOTIFY progressChanged)
    Q_PROPERTY(int total READ total NOTIFY progressChanged)
    Q_PROPERTY(int pending READ pending NOTIFY pendingChanged)

public:
    /// Un puesto en línea y las sesiones que tiene.
    struct FollowSource {
        QHostAddress address;
        quint16 port = PeerServer::kPort;
        QSet<QString> sessionIds;
    };

    static constexpr int kFollowMs = 3'000;

    explicit ShareController(QObject* parent = nullptr);
    ~ShareController() override;

    void setStore(SessionStore store) { store_ = std::move(store); }
    /// Dónde se importan los perfiles de otros puestos y dónde va su imagen de marca.
    void setProfiles(StudioProfiles* profiles, const QString& brandDir) {
        profiles_ = profiles;
        brandDir_ = brandDir;
    }

    /// Ofrece a los demás puestos los perfiles de `profiles` (sin PIN, `.tetherprofile`).
    static void offerProfiles(PeerServer& server, const StudioProfiles* profiles);
    /// Trae del puesto en `address` el perfil `profileId` (un UUID) y lo importa: si ya
    /// está aquí se actualiza, conservando el PIN y el modo cliente de este equipo.
    /// Termina siempre con `profileImported`, más tarde.
    void importProfile(const QHostAddress& address, const QString& studioKey, quint16 port,
                       const QString& profileId);

    /// «Pasar sesión»: avisa al puesto en `address` de que `sessionId` se cerró aquí
    /// (`from`: el stationId de este puesto). Termina siempre con `handedOff`, más tarde.
    void handOff(const QHostAddress& address, const QString& studioKey, quint16 port,
                 const QString& sessionId, const QString& from);

    bool busy() const { return client_ != nullptr; }
    int done() const { return done_; }
    int total() const { return total_; }
    /// Fotos y marcas de la sesión seguida que aún no recibió ningún otro puesto.
    int pending() const { return unsent_; }

    /// Empieza a copiar la sesión `sessionId` del puesto en `address`. Termina siempre
    /// con `finished`, más tarde.
    void openRemote(const QHostAddress& address, const QString& studioKey, quint16 port,
                    const QString& sessionId);
    /// Deja de copiar tras la foto en curso; lo copiado se queda.
    Q_INVOKABLE void cancel() { cancelled_ = true; }

    /// Los puestos en línea, con la clave del estudio para hablarles.
    void setFollowSources(const QString& studioKey, QVector<FollowSource> sources);
    /// Sigue la sesión `sessionId`, abierta aquí en `folder`: cada foto nueva de otro
    /// puesto llega con `photoCopied`. Seguir otra deja la anterior.
    void follow(const QString& sessionId, const QString& folder);
    void stopFollowing();
    QString followedSession() const { return following_.sessionId; }

    /// Mezcla en la sesión abierta (la seguida): la sesión en memoria manda sobre el disco.
    using OpenSessionMerge =
        std::function<Status(const QJsonObject& registers, const PeerDevice& device)>;
    void setOpenSessionMerge(OpenSessionMerge merge) { openMerge_ = std::move(merge); }
    /// Elegidas y estrellas de otro puesto para la sesión `sessionId`: en la abierta las
    /// mezcla `setOpenSessionMerge`; en las demás, el disco. Si no está aquí, nada.
    /// Si vienen de un móvil (`device` con id), se anota como `lastDevice` en sync.json.
    void mergeRemote(const QString& sessionId, const QJsonObject& registers,
                     const PeerDevice& device = {});
    struct MarksMerged {
        bool changed = false;
        QStringList trashed;  ///< eliminadas en otro puesto, ya en la papelera
    };
    /// Mezcla `registers` en sync.json de `opened` y, si algo cambió, pasa las marcas a
    /// la sesión (y a la papelera las eliminadas en otro puesto) y la guarda.
    /// Anota en sync.json de `folder` el último dispositivo que mandó cambios.
    static Status recordLastDevice(const QString& folder, const QString& sessionId,
                                   const PeerDevice& device);
    static Result<MarksMerged> mergeMarks(const SessionStore& store, OpenedSession& opened,
                                   const QJsonObject& registers);

signals:
    void progressChanged();
    void pendingChanged();
    /// `folder`: la carpeta local, para abrirla; `error` vacío si todo fue bien.
    void finished(const QString& folder, const QString& error);
    /// Una foto de otro puesto ya está en la sesión seguida, con su id de origen
    /// anotado en sync.json; falta añadirla a la sesión abierta.
    void photoCopied(const QString& path, const QDateTime& arrivedAt, const QString& camera);
    /// `profileId`: el pedido; `error` vacío si quedó importado (y activo).
    void profileImported(const QString& profileId, const QString& error);
    /// `error` vacío si el otro puesto recibió el aviso de «Pasar sesión».
    void handedOff(const QString& sessionId, const QString& error);

private:
    void onDetail(const PeerSessionDetail& detail);
    /// Carpeta nueva con los datos del otro puesto tal cual.
    Result<QString> createLocal(const PeerSessionDetail& detail) const;
    /// Mezcla lo del otro puesto en la sesión que ya está aquí.
    Result<QString> mergeLocal(const QString& folder, const PeerSessionDetail& detail) const;
    std::optional<QString> localFolderOf(const QString& sessionId) const;
    void downloadNext();
    void finish(const QString& error);

    /// Una foto de otro puesto que falta aquí.
    struct Incoming {
        PeerFile file;
        QString photoId;  ///< vacío si el otro puesto no lo anotó
        QDateTime arrivedAt;
        QString camera;
    };
    struct Following {
        QString sessionId;
        QString folder;
        QString photosDir;
    };

    void followTick();
    /// Pregunta a la siguiente fuente de la vuelta; sin más, la vuelta termina.
    void followNextSource();
    void onFollowDetail(const PeerSessionDetail& detail);
    void followDownloadNext();
    /// Manda a la fuente en curso las marcas de aquí y sigue con la siguiente.
    void followPushMarks();
    /// Anota en sync.json el id de origen de la foto que acaba de llegar.
    void recordPhotoId(const QString& name, const QString& photoId) const;
    /// Fin de una vuelta: si llegó a todos, anota lo mandado como recibido.
    void followRoundEnded();
    void refreshPending();
    void setPending(int pending);

    std::optional<SessionStore> store_;
    StudioProfiles* profiles_ = nullptr;
    QString brandDir_;
    PeerClient* client_ = nullptr;  ///< hijo mientras dura la copia
    QString sessionId_;
    QString folder_;
    QString photosDir_;
    QVector<PeerFile> pending_;
    int done_ = 0;
    int total_ = 0;
    bool cancelled_ = false;

    OpenSessionMerge openMerge_;
    QTimer followTimer_;
    QString followKey_;
    QVector<FollowSource> followSources_;
    Following following_;
    QVector<FollowSource> roundSources_;  ///< las que faltan en esta vuelta
    QVector<Incoming> incoming_;
    PeerClient* followClient_ = nullptr;  ///< hijo mientras dura una vuelta
    quint64 followRound_ = 0;             ///< descarta respuestas tras dejar de seguir
    bool roundOk_ = false;                ///< todas las fuentes de la vuelta respondieron
    QJsonObject roundPushed_;             ///< sync.json tal como se mandó en esta vuelta
    int unsent_ = 0;
};

}  // namespace tetherstudio

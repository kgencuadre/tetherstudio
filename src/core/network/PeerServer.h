#pragma once

#include <QHostAddress>
#include <QJsonObject>
#include <QObject>
#include <QString>

#include <QByteArray>
#include <QVector>

#include <functional>
#include <memory>
#include <optional>

#include "core/media/HashCache.h"
#include "core/network/PeerProtocol.h"
#include "core/session/SessionStore.h"
#include "core/util/Result.h"

class QHttpServer;
class QHttpServerRequest;
class QHttpServerResponse;

namespace tetherstudio {

/// Protocolo de puesto: el servidor HTTP con el que los equipos del estudio se
/// piden sesiones y fotos. Escucha solo en la dirección Tailscale de este equipo
/// (o en el bucle local, para las pruebas) y exige la clave del estudio en cada
/// petición: nada queda abierto a la LAN ni a internet.
///
/// Rutas para la app del móvil (Selección); nunca mandan RAW ni originales:
/// - `GET /peer/v1/peers`: este puesto y los que ve en línea,
///   `{ peers: [{stationId, name, host, address, port, color}] }`.
/// - `GET /peer/v1/sessions/{id}/photo-list`: `[{name, photoId, order, width, height}]`,
///   sin eliminadas y una sola entrada por RAW+JPEG.
/// - `GET /peer/v1/sessions/{id}/previews/{photoId}?size=1024|2048`: JPEG de ese lado largo.
/// `hello` lo anuncia con `features: ["mobile"]`.
class PeerServer : public QObject {
    Q_OBJECT

public:
    static constexpr quint16 kPort = PeerProtocol::kPort;
    static constexpr qint64 kMaxBodyBytes = PeerProtocol::kMaxBodyBytes;

    explicit PeerServer(QObject* parent = nullptr);
    ~PeerServer() override;

    /// Ver PeerProtocol::isAllowedAddress.
    static bool isAllowedAddress(const QHostAddress& address) {
        return PeerProtocol::isAllowedAddress(address);
    }
    /// Ver PeerProtocol::isSessionId.
    static bool isSessionId(const QString& id) { return PeerProtocol::isSessionId(id); }
    /// ¿Trae la petición «Authorization: Bearer <clave>» con esta clave?
    static bool isAuthorized(const QHttpServerRequest& request, const QString& key);

    /// Empieza a escuchar en esa dirección. Con el puerto 0 elige uno libre.
    Status start(const QHostAddress& address, const QString& studioKey, quint16 port = kPort);
    void stop();

    /// Lo que contesta «hello». Se puede cambiar con el servicio en marcha.
    void setStation(const PeerStation& station) { station_ = station; }
    /// Sesiones que se ofrecen a los demás puestos. Sin almacén, la lista va vacía.
    void setStore(SessionStore store) { store_ = std::move(store); }

    /// Perfiles que se ofrecen: la lista y el archivo `.tetherprofile` de cada uno
    /// (sin PIN), o nada si ese id no está. Se llaman en este hilo.
    using ProfileList = std::function<QVector<PeerProfile>()>;
    using ProfileFile = std::function<std::optional<QByteArray>(const QString& id)>;
    void setProfiles(ProfileList list, ProfileFile file) {
        profileList_ = std::move(list);
        profileFile_ = std::move(file);
    }

    /// Los otros puestos que este ve en línea; la lista añade siempre a este mismo.
    using PeerList = std::function<QVector<PeerListing>()>;
    void setPeers(PeerList list) { peerList_ = std::move(list); }

    bool isListening() const;
    QHostAddress address() const;
    quint16 port() const;

    /// Valida el cuerpo de `POST …/changes`: `{ "registers": { … }, "device"?: { id, name, mode } }`.
    /// Un `device` roto rechaza el cuerpo entero.
    static Result<PeerChanges> parseChanges(const QByteArray& body);
    /// Valida el cuerpo de `POST /peer/v1/handoff`: `{ "sessionId": UUID, "from": UUID }`.
    static Result<PeerHandoff> parseHandoff(const QByteArray& body);

signals:
    /// Otro puesto o un móvil mandó sus elegidas y estrellas de la sesión `sessionId`
    /// (`POST /peer/v1/sessions/{id}/changes`). Quien la tenga, las mezcla. `device`
    /// lleva id vacío si no vino de un móvil.
    void changesReceived(const QString& sessionId, const QJsonObject& registers,
                         const tetherstudio::PeerDevice& device);
    /// Otro puesto cerró la sesión `sessionId` para que siga en este (`POST /peer/v1/handoff`).
    void handoffReceived(const QString& sessionId, const QString& from);

private:
    void addRoutes(QHttpServer& http);
    QHttpServerResponse hello() const;
    QHttpServerResponse profilesResponse() const;
    QHttpServerResponse peersResponse() const;
    QHttpServerResponse profileFileResponse(const QString& id) const;

    std::unique_ptr<QHttpServer> http_;
    PeerStation station_;
    std::optional<SessionStore> store_;
    ProfileList profileList_;
    ProfileFile profileFile_;
    PeerList peerList_;
    /// Huellas ya calculadas: pedir el detalle dos veces no relee las fotos.
    HashCache hashes_;
    QString key_;
    QHostAddress address_;
    quint16 port_ = 0;
};

}  // namespace tetherstudio

#pragma once

#include <QHostAddress>
#include <QJsonObject>
#include <QString>
#include <QStringList>

namespace tetherstudio {

/// Versión del protocolo de puesto. Un puesto que no la dice habla la 1.
/// Se anuncia la 1 aunque haya rutas para el móvil: los puestos ya instalados solo
/// aceptan la 1, y el móvil reconoce las rutas nuevas por `features` (Selección P024).
inline constexpr int kPeerProtocol = 1;
inline constexpr int kOldestPeerProtocol = 1;
/// La más nueva con la que se comparte: compilaciones del 5-dic anunciaban la 2.
inline constexpr int kNewestPeerProtocol = 2;

/// Cómo se presenta este puesto a los demás (`GET /peer/v1/hello`).
struct PeerStation {
    QString stationId;
    QString name;
    QString color;  ///< «#rrggbb»
    QString version;
    int protocol = kPeerProtocol;
    QStringList features = {};  ///< lo que anuncia hello, p. ej. «mobile»; vacío en los viejos
};

/// Qué hacer con otro puesto según su presentación.
enum class PeerMatch {
    Compatible,    ///< se comparte
    TheirsNewer,   ///< se comparte, y se avisa de que tiene una versión más nueva
    Incompatible,  ///< otro protocolo: no se comparte
};
PeerMatch matchPeer(const QString& myVersion, const PeerStation& theirs);

/// Un perfil de estudio que este puesto ofrece (`GET /peer/v1/profiles`).
/// «Pasar sesión»: la sesión `sessionId` (UUID) se cerró en el puesto `from` (su stationId).
struct PeerHandoff {
    QString sessionId;
    QString from;
};

/// Un puesto del estudio tal como se lista al móvil (`GET /peer/v1/peers`).
struct PeerListing {
    QString stationId;
    QString name;
    QString host;     ///< nombre del equipo (Tailscale o del sistema)
    QString address;  ///< dirección donde escucha su servicio de puesto
    quint16 port = 0;
    QString color;
};

/// Dispositivo que manda los cambios (la app del móvil). Sin id: no vino ninguno.
struct PeerDevice {
    static constexpr qsizetype kMaxNameLength = 40;
    QString id;    ///< UUID
    QString name;  ///< 1 a 40 caracteres
    QString mode;  ///< «client» o «photographer»
};

/// Cuerpo ya validado de `POST …/changes`.
struct PeerChanges {
    QJsonObject registers;
    PeerDevice device;
};

struct PeerProfile {
    QString id;  ///< UUID
    QString name;
};

/// Reglas del protocolo que comparten el servidor, el cliente y la app del móvil
/// (Selección). Sin red ni Tailscale: solo validaciones.
namespace PeerProtocol {

inline constexpr quint16 kPort = 8481;
inline constexpr qint64 kMaxBodyBytes = 1024 * 1024;

/// ¿Está en la red de Tailscale (100.64.0.0/10)?
bool isTailnetAddress(const QHostAddress& address);
/// ¿Se puede escuchar o conectar en esta dirección? Solo Tailscale o el bucle
/// local; nunca 0.0.0.0, :: ni una dirección de la LAN.
bool isAllowedAddress(const QHostAddress& address);
/// Solo un UUID en minúsculas y sin llaves, como los crea SessionStore.
bool isSessionId(const QString& id);

}  // namespace PeerProtocol
}  // namespace tetherstudio

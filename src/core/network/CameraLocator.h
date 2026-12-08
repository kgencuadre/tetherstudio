#pragma once

#include <QDateTime>
#include <QString>
#include <QStringList>
#include <QVector>

namespace tetherstudio {

/// Lo que identifica a una cámara Wi-Fi aunque cambie de IP: su MAC (de la tabla
/// de vecinos del sistema) y su UDN de UPnP («uuid:…», del anuncio SSDP o de la
/// descripción). Cualquiera de las dos vale; si las dos están, manda la MAC.
struct CameraIdentity {
    QString mac;  ///< «10:a5:d0:01:02:03», o vacío
    QString udn;  ///< «uuid:…», o vacío

    bool isEmpty() const { return mac.isEmpty() && udn.isEmpty(); }
    /// Mismo aparato: MAC igual; sin MAC en alguno, UDN igual. Vacío nunca coincide.
    bool sameDevice(const CameraIdentity& other) const;
    /// Clave estable para guardar: la MAC, o el UDN si no hay MAC.
    QString key() const { return mac.isEmpty() ? udn : mac; }
    /// «mac|udn» para los ajustes.
    QString toText() const { return mac + QLatin1Char('|') + udn; }
    static CameraIdentity fromText(const QString& text);
};

/// Partes puras para leer la identidad de lo que dice la red y el sistema.
namespace camera_identity {

/// «a:b:c:d:e:f», «0A-0B-…» o «0a:0b:…» → «0a:0b:0c:0d:0e:0f». Vacío si no son
/// seis bytes, o si son todo ceros o difusión.
QString normalizeMac(const QString& raw);
/// La MAC de `ip` en la salida de «arp -n» (macOS), «arp -a» (Windows) o
/// «ip neigh» (Linux). Solo la línea de esa IP exacta.
QString macFromNeighbourTable(const QString& output, const QString& ip);
/// «uuid:…::urn:…» (cabecera USN de SSDP) → «uuid:…». Vacío si no es un uuid.
QString udnFromUsn(const QString& usn);
/// Programa y argumentos que listan la entrada de `ip` en este sistema.
QStringList neighbourCommand(const QString& ip);

}  // namespace camera_identity

/// Dónde está ahora cada cámara Wi-Fi guardada. Lógica pura, sin red ni ajustes:
/// recibe lo guardado y lo visto, y devuelve qué origen pasa a cuál. Así la app no
/// depende de la IP con que se emparejó una cámara (los routers la cambian).
namespace CameraLocator {

/// Una cámara guardada: su origen («wifi:<ip>», o «wifi:@<clave>» si se busca) e identidad.
struct Known {
    QString source;
    CameraIdentity id;
};
/// Una cámara que la red anuncia ahora.
struct Seen {
    QString ip;
    CameraIdentity id;
    QDateTime lastSeen;
};
struct Move {
    QString from;
    QString to;
};

QString wifiSource(const QString& ip);
/// Origen de una cámara guardada cuya IP no se sabe: «wifi:@<clave>». Vacío sin identidad.
QString waitingSource(const CameraIdentity& id);
/// true si el origen es de una cámara que se está buscando: nunca es una dirección.
bool isWaiting(const QString& source);

/// Los cambios de origen, todos a la vez (dos cámaras pueden intercambiarse la IP):
///  - una cámara guardada vista en otra IP pasa a esa IP (vale la vista más reciente);
///  - una cámara cuya IP guardada la ocupa otro aparato pasa a «buscándose»;
///  - sin identidad, o sin verla, no se mueve. USB nunca se mueve.
QVector<Move> moves(const QVector<Known>& known, const QVector<Seen>& seen);

}  // namespace CameraLocator

}  // namespace tetherstudio

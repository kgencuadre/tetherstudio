#pragma once

#include <QObject>
#include <functional>

#include "core/camera/KnownCameras.h"
#include "core/network/NetworkDiscovery.h"

namespace tetherstudio {

/// Sigue a las cámaras Wi-Fi de «Mis cámaras» por su identidad (MAC o UDN), no por
/// la IP con que se emparejaron: cuando el router les da otra IP, las cambia de
/// origen y avisa para reconectar. Es el único sitio de la app que decide eso; la
/// regla vive en CameraLocator (núcleo, con sus pruebas).
class WifiCameraTracker : public QObject {
    Q_OBJECT
public:
    /// Un origen guardado pasa a otro («wifi:<ip nueva>» o «wifi:@…» si se busca).
    using Moved = std::function<void(const QString& from, const QString& to)>;

    WifiCameraTracker(NetworkDiscovery* discovery, KnownCameras* known, Moved moved,
                      QObject* parent = nullptr);

    /// Lee lo que la red anuncia ahora: completa la identidad de las cámaras
    /// guardadas que se ven en su IP y mueve las que aparecen en otra.
    void update();
    /// Las cámaras vistas, con su identidad (para las pruebas y la interfaz).
    QVector<CameraLocator::Seen> seen() const;

private:
    NetworkDiscovery* discovery_;
    KnownCameras* known_;
    Moved moved_;
};

}  // namespace tetherstudio

#pragma once

#include <QHash>
#include <QSettings>
#include <QString>
#include <QVector>

#include "core/network/CameraLocator.h"

namespace tetherstudio {

/// «Mis cámaras»: las cámaras reales (USB o Wi-Fi) que este puesto ya usó. Se
/// guardan en los ajustes del equipo, no en el perfil: dos puestos con el mismo
/// perfil tienen cada uno su cámara fija. Una sola puede ser la automática, la que
/// se conecta sola al abrir la app; las demás se conectan a mano.
class KnownCameras {
public:
    struct Camera {
        QString source;  ///< «usb», «wifi:<ip>» o «wifi:@<clave>» si se busca su IP
        QString name;    ///< lo que se ve en pantalla, p. ej. «Cámara A»
    };

    explicit KnownCameras(QSettings* settings);

    QVector<Camera> all() const;
    QString nameOf(const QString& source) const;
    bool contains(const QString& source) const;

    /// Anota una cámara nueva (manual). false si ya estaba (no cambia su nombre) o
    /// si no es una cámara real (demostración, carpeta).
    bool remember(const QString& source, const QString& name);
    bool rename(const QString& source, const QString& name);
    bool forget(const QString& source);

    /// La automática de este puesto; vacío si ninguna.
    QString autoSource() const;
    /// Vacío quita la automática. Una cámara que no está en la lista se anota.
    void setAutoSource(const QString& source);

    /// Una sola vez: pasa los ajustes de una sola cámara a la lista. La cámara
    /// elegida queda como automática si el perfil tenía «conectar automáticamente».
    void migrate(const QString& currentSource, bool autoConnect);

    static bool isRealCamera(const QString& source);

    // Identidad (MAC o UDN) de las cámaras Wi-Fi: así se las reconoce en otra IP.
    CameraIdentity identityOf(const QString& source) const;
    /// Anota la identidad de una cámara ya guardada; no pisa una distinta.
    bool setIdentity(const QString& source, const CameraIdentity& id);
    /// Cambia de origen las cámaras que se movieron (ver CameraLocator::moves), con
    /// su nombre, identidad y la marca de automática. Todo a la vez.
    void relocate(const QVector<CameraLocator::Move>& moves);

private:
    void store(const QVector<Camera>& cameras);
    QHash<QString, CameraIdentity> identities() const;
    void storeIdentities(const QHash<QString, CameraIdentity>& ids);
    QSettings* settings_;
};

}  // namespace tetherstudio

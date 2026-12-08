#pragma once

#include <QObject>
#include <QTimer>

#include "app/StudioProfiles.h"
#include "core/util/PinLock.h"

namespace tetherstudio {

/// Modo cliente con PIN. Se habilita por perfil al crear un PIN de 4 dígitos
/// (dos veces). Con el candado puesto, la galería queda en «Selección» y a
/// pantalla completa, y no se puede borrar, terminar, cambiar de módulo,
/// mostrar en el Finder, exportar (salvo que el perfil lo permita) ni cerrar la
/// app. Para salir, el PIN; 3 fallos → 30 s de espera.
class ClientModeController : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool enabled READ enabled NOTIFY changed)
    Q_PROPERTY(bool locked READ locked NOTIFY changed)
    Q_PROPERTY(int waitSeconds READ waitSeconds NOTIFY changed)
    Q_PROPERTY(bool canExport READ canExport NOTIFY changed)
    Q_PROPERTY(bool exportAllowed READ exportAllowed WRITE setCanExport NOTIFY changed)
public:
    /// `settings`: guarda el candado, así una caída o un reinicio no lo quitan.
    ClientModeController(StudioProfiles* profiles, QSettings* settings, QObject* parent = nullptr);

    bool enabled() const;
    bool locked() const { return locked_; }
    int waitSeconds() const;
    /// Con el candado puesto, solo si el perfil lo permite.
    bool canExport() const { return !locked_ || exportAllowed(); }
    bool exportAllowed() const;
    void setCanExport(bool on);

    /// Crea el PIN y activa el modo. false si no hay perfil, no son 4 dígitos o no coinciden.
    Q_INVOKABLE bool enable(const QString& pin, const QString& confirm);
    /// Pide el PIN actual, con la misma espera tras 3 fallos que el teclado.
    Q_INVOKABLE bool changePin(const QString& current, const QString& pin, const QString& confirm);
    /// Borra el PIN y apaga el modo (y el candado).
    Q_INVOKABLE void forgetPin();
    Q_INVOKABLE void lock();
    /// "ok", "wrong" o "wait".
    Q_INVOKABLE QString unlock(const QString& pin);
    /// El perfil activo cambió.
    void profileChanged();

signals:
    void changed();

private:
    PinLock::Stored stored() const;

    void setLocked(bool on);

    StudioProfiles* profiles_;
    QSettings* settings_;
    PinLock attempts_;
    bool locked_ = false;
    QTimer countdown_;  ///< refresca la espera cada segundo
};

}  // namespace tetherstudio

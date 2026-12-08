#pragma once

#include <QHash>
#include <QObject>
#include <QSet>
#include <QSettings>
#include <QVariantList>
#include <functional>

#include "core/camera/CameraBackend.h"
#include "core/camera/KnownCameras.h"

namespace tetherstudio {

class CameraHub;
enum class CameraState;

/// El estado tal como lo entiende la interfaz: «connected», «unresponsive»…
QString cameraStateName(CameraState state);

/// Las cámaras del puesto en pantalla: las conectadas (pastillas de la cabecera) y
/// «Mis cámaras» (Ajustes). La principal es la de siempre (AppController la
/// conecta y la suelta); las demás se conectan a mano aquí. Todas guardan en la
/// sesión abierta porque comparten la central (CameraHub).
class CameraDeck : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList cameras READ cameras NOTIFY changed)
    Q_PROPERTY(QVariantList addable READ addable NOTIFY changed)
    /// La lista de Inicio (ver listed()).
    Q_PROPERTY(QVariantList listed READ listed NOTIFY changed)
    Q_PROPERTY(QString shooter READ shooter NOTIFY changed)
    /// Todas las de «Mis cámaras», conectadas o no (Ajustes › Cámara).
    Q_PROPERTY(QVariantList knownList READ known NOTIFY changed)

public:
    /// Lo que la principal necesita de AppController.
    struct Primary {
        std::function<QString()> source;              ///< vacío si no hay
        std::function<void(const QString&)> connect;  ///< la hace principal y la conecta
        std::function<void()> release;                ///< la suelta a pedido del usuario
        std::function<QVariantList()> discovered;     ///< cámaras Wi-Fi vistas en la red
        std::function<void(const QString&, const QString&)> notify;  ///< aviso, pista
    };

    CameraDeck(CameraHub* hub, QSettings* settings, Primary primary, QObject* parent = nullptr);

    /// Conectadas o conectándose, la principal primero. Cada una: source, name,
    /// kind (usb, wifi, demo, folder), state, model, primary, shooter, auto, known.
    QVariantList cameras() const;
    /// Para «+ Cámara»: el USB y las de la red que no están conectadas.
    QVariantList addable() const;
    /// Las cámaras que están ahí: las que contestan, las que se anuncian ahora en la
    /// red y las pedidas a mano. Una emparejada ausente no sale, aunque por detrás se
    /// siga intentando. Además de lo de cameras(): inUse, paired y manufacturer.
    QVariantList listed() const;
    /// true si `source` sale ahora en listed().
    bool isListed(const QString& source) const;
    /// La que dispara desde el ordenador: la elegida si sigue conectada; si no, la
    /// principal, o la primera que conteste si la principal no está.
    QString shooter() const;

    Q_INVOKABLE bool connectCamera(const QString& source);
    /// «Conectar por IP» o «por USB»: se lista aunque la red no la anuncie. Vale
    /// también si ya se estaba intentando.
    Q_INVOKABLE bool connectManually(const QString& source);
    /// «Soltar»: desconecta y no reintenta; para pasar la cámara a otro puesto.
    Q_INVOKABLE void release(const QString& source);
    Q_INVOKABLE void setShooter(const QString& source);
    /// «Conectar sola en este puesto»: solo una; encender otra apaga la anterior.
    Q_INVOKABLE void setAuto(const QString& source, bool on);
    Q_INVOKABLE bool rename(const QString& source, const QString& name);
    Q_INVOKABLE void forget(const QString& source);
    QVariantList known() const;

    KnownCameras& knownCameras() { return known_; }
    /// Nombre para mostrar: el de «Mis cámaras», el modelo o el origen.
    QString displayName(const QString& source) const;
    QString stateOf(const QString& source) const;

signals:
    void changed();

private:
    QVariantMap describe(const QString& source) const;
    /// Lo que la red dice ahora de una cámara Wi-Fi; vacío si no se anuncia.
    QVariantMap announced(const QString& source) const;
    bool isLive(const QString& source) const;

    CameraHub* hub_;
    KnownCameras known_;
    Primary primary_;
    QHash<QString, QString> models_;  ///< modelo que dio cada cámara al conectar
    QHash<QString, int> clockSkews_;  ///< segundos que se aleja su hora; sin entrada, nada
    QHash<QString, CameraPower> powers_;  ///< batería y disparos restantes que dio cada una
    QString chosenShooter_;
    QSet<QString> manual_;  ///< pedidas a mano y no soltadas
};

}  // namespace tetherstudio

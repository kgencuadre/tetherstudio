#pragma once

#include <QDateTime>
#include <QObject>
#include <QStringList>
#include <QVector>
#include <functional>
#include <memory>

#include "core/camera/CameraBackend.h"
#include "core/camera/CameraWorker.h"
#include "core/util/Result.h"

namespace tetherstudio {

/// Varias cámaras a la vez, todas guardando en la misma carpeta (la sesión abierta
/// en este equipo). Cada una tiene su CameraController, con su hilo. Una cámara se
/// nombra por su origen: «usb», «wifi:<ip>», «mock», «folder:<ruta>».
///
/// Límites del estudio: 1 por USB, 3 por Wi-Fi y 4 en total. Al soltar una cámara,
/// sus fotos en camino se siguen guardando hasta que queda libre (released). Si se
/// vuelve a conectar la misma antes de eso, la nueva conexión espera a la vieja.
class CameraHub : public QObject {
    Q_OBJECT

public:
    using Factory = std::function<std::unique_ptr<CameraBackend>(const QString& source)>;
    enum class Kind { Usb, Wifi, Other };

    static constexpr int kMaxUsb = 1;
    static constexpr int kMaxWifi = 3;
    static constexpr int kMaxCameras = 4;

    explicit CameraHub(Factory factory, QObject* parent = nullptr);
    /// Para todas y espera a que queden libres (stopAll).
    ~CameraHub() override;
    CameraHub(const CameraHub&) = delete;
    CameraHub& operator=(const CameraHub&) = delete;

    static Kind kindOf(const QString& source);

    /// Conecta una cámara más. Error (listo para mostrar) si ya está conectada o si
    /// no cabe por los límites.
    Status connectCamera(const QString& source);
    /// Suelta una cámara sin bloquear; emite released(source) cuando queda libre.
    void release(const QString& source);
    /// Suelta todas; emite allReleased() cuando no queda ninguna soltándose.
    void releaseAll();
    /// Para todas y espera (puede tardar lo que una transferencia USB). Para cerrar la app.
    void stopAll();

    /// Carpeta donde guardan todas, también las que se conecten después.
    void setDestination(const QString& folder);
    void capture(const QString& source);

    /// Cámaras conectadas o conectándose, en el orden en que se conectaron.
    QStringList sources() const;
    CameraState state(const QString& source) const;
    bool isReleasing() const { return !releasing_.isEmpty(); }
    /// Fotos que esperan en memoria para escribirse, sumando todas las cámaras.
    int pendingCount() const;

signals:
    void stateChanged(const QString& source, tetherstudio::CameraState state);
    void connected(const QString& source, const QString& model, const QString& port);
    void disconnected(const QString& source);
    /// También de las cámaras que se están soltando (fotos que no se pudieron guardar).
    void errorOccurred(const QString& source, const QString& message, const QString& hint,
                       int kind);
    void pendingChanged(int total);
    /// Ver CameraWorker::clockSkewChanged.
    void clockSkewChanged(const QString& source, int seconds);
    /// Ver CameraWorker::powerChanged.
    void powerChanged(const QString& source, int battery, int shotsLeft);
    /// También de las cámaras que se están soltando: ninguna foto se pierde.
    void photoSaved(const QString& source, const QString& path, const QDateTime& capturedAt);
    void released(const QString& source);
    void allReleased();

private:
    struct Camera {
        QString source;
        CameraController* controller = nullptr;  ///< hijo de este objeto
        int pending = 0;
        bool waiting = false;  ///< espera a que se suelte la conexión vieja del mismo origen
    };

    Status checkLimits(const QString& source) const;
    Camera* findActive(const QString& source);
    const Camera* findActive(const QString& source) const;
    bool isActive(const CameraController* controller) const;
    bool isReleasing(const QString& source) const;
    void wire(CameraController* controller, const QString& source);
    void onStopped(CameraController* controller, const QString& source);
    void emitPending();

    Factory factory_;
    QString destination_;
    QVector<Camera> active_;
    QVector<Camera> releasing_;
};

}  // namespace tetherstudio

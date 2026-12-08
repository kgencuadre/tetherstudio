#pragma once

#include <QElapsedTimer>
#include <QObject>
#include <QThread>
#include <QTimer>
#include <QVector>
#include <functional>
#include <memory>

#include "core/camera/CameraBackend.h"

namespace tetherstudio {

/// Unresponsive: la conexión sigue abierta, pero la cámara lleva un rato sin contestar.
enum class CameraState { Disconnected, Connecting, Connected, Reconnecting, Unresponsive };

/// Cuánto se aguantan los errores de sondeo antes de contarlo en pantalla.
struct HealthPolicy {
    int unresponsiveAfterMs = 4000;  ///< sin un sondeo bueno: «sin respuesta»
    int errorBackoffMs = 300;        ///< pausa tras un error, para que se le pase
};

/// Vive en el hilo de cámara. Es el único que llama al backend (bloqueante).
class CameraWorker : public QObject {
    Q_OBJECT

public:
    explicit CameraWorker(std::unique_ptr<CameraBackend> backend);
    ~CameraWorker() override;

public slots:
    void start();
    void stop();
    void capture();
    void setDestination(const QString& folder);
    void setPollInterval(int ms);
    void setPollTimeout(int ms);
    void setReconnectDelays(const QVector<int>& delaysMs);
    void setHealthPolicy(const tetherstudio::HealthPolicy& policy);
    /// Tope de memoria para fotos sin escribir (pruebas; por defecto kMaxPendingBytes).
    void setMaxPendingBytes(qint64 bytes);

public:
    /// Si abrir falla porque otro proceso tiene la cámara, se llama una vez y, si
    /// devuelve true, se reintenta en el acto (plug and play). Corre en este hilo.
    void setClaimReleaser(std::function<bool()> releaser);

signals:
    void stateChanged(tetherstudio::CameraState state);
    void connected(const QString& model, const QString& port);
    void disconnected();
    void photoSaved(const QString& path, const QString& cameraName, const QDateTime& capturedAt);
    void errorOccurred(const QString& message, const QString& hint, int kind);
    /// El backend quedó cerrado: la cámara está libre para otro proceso.
    void stopped();
    /// Fotos recibidas que esperan a poder escribirse (disco lleno, sin destino…).
    void pendingChanged(int count);
    /// Cuánto se aleja la hora de la cámara de la del equipo, en segundos (+ adelantada);
    /// 0 cuando está dentro del margen o la cámara no la da. Solo cuando cambia.
    void clockSkewChanged(int seconds);
    /// Batería (%) y disparos restantes de la tarjeta; -1 lo que no da. Solo cuando cambia.
    void powerChanged(int battery, int shotsLeft);

public:
    /// Margen antes de avisar de la hora de la cámara, y cada cuánto se vuelve a mirar.
    static constexpr int kClockToleranceSeconds = 10;
    static constexpr int kClockCheckMs = 60 * 60 * 1000;
    /// Cada cuánto se vuelven a leer batería y tarjeta.
    static constexpr int kPowerCheckMs = 60 * 1000;
    /// Tras una foto (o la última de una ráfaga), se vuelven a leer a los pocos segundos.
    static constexpr int kPowerAfterPhotoMs = 2000;
    /// Segundos que se aleja `camera` de `computer`; 0 si está dentro del margen.
    static int clockWarning(const QDateTime& camera, const QDateTime& computer);

    /// Tope de memoria para fotos sin escribir. 2M de la a7C ≈ 150 KB: unas 3.000.
    static constexpr qint64 kMaxPendingBytes = 512LL * 1024 * 1024;

    int pendingCount() const { return int(pending_.size()); }

    /// Aviso de una foto que no se pudo escribir. Con menos espacio libre que
    /// `bytesNeeded` dice «Disco lleno»; con `bytesAvailable` < 0 (desconocido), el error.
    static QString saveFailureText(const QString& photoName, const QString& error,
                                   qint64 bytesAvailable, qint64 bytesNeeded);

private:
    struct PendingSave {
        IncomingPhoto photo;
        QString fileName;     ///< nombre seguro, fijado al llegar (no cambia al reintentar)
        QString destination;  ///< la sesión donde llegó; vacía = la que haya al reintentar
    };
    PendingSave prepare(const IncomingPhoto& photo);
    enum class SaveResult { Saved, Retry };
    SaveResult trySave(PendingSave& item);
    QString effectiveDestination(PendingSave& item) const;
    // Por encima de la mitad del tope se deja de pedir fotos a la cámara: esperan en ella.
    bool overloaded() const { return pendingBytes_ >= maxPendingBytes_ / 2; }
    void enqueue(PendingSave item);
    void flushPending();

    void checkClock();
    void checkPower();
    void tryOpen();
    void pollOnce();
    /// Con la conexión abierta, conteste o no: se puede sondear y disparar.
    bool isLive() const {
        return state_ == CameraState::Connected || state_ == CameraState::Unresponsive;
    }
    void onPollError(const CameraError& error);
    void markHealthy();
    /// Suelta una conexión que ya no sirve, avisa una vez y vuelve a intentarlo.
    void dropConnection(const CameraError& cause);
    void scheduleReconnect();
    void save(const IncomingPhoto& photo);
    void setState(CameraState state);

    std::unique_ptr<CameraBackend> backend_;
    QTimer* pollTimer_ = nullptr;
    QTimer* reconnectTimer_ = nullptr;
    QTimer* clockTimer_ = nullptr;
    int clockSkew_ = 0;
    QTimer* powerTimer_ = nullptr;
    QTimer* powerSoonTimer_ = nullptr;  ///< relectura tras una foto; se reinicia en ráfaga
    CameraPower power_;
    QString destination_;
    CameraState state_ = CameraState::Disconnected;
    bool running_ = false;
    int pollIntervalMs_ = 50;
    int pollTimeoutMs_ = 250;
    // Tope de 3 s: tras enchufar el cable o encender la cámara, vuelve enseguida (F3).
    QVector<int> reconnectDelays_ = {1000, 2000, 3000};
    int reconnectAttempt_ = 0;
    bool recoverOnOpen_ = false;  ///< hubo un corte: lo disparado mientras tanto entra
    int consecutiveErrors_ = 0;
    HealthPolicy health_;
    QElapsedTimer sinceHealthy_;
    QString lastOpenError_;  ///< el mismo fallo al abrir se dice una sola vez
    std::function<bool()> claimReleaser_;
    // Una sola vez por ciclo de conexión: si no basta, se avisa y se espera.
    bool claimReleaseTried_ = false;
    bool linkResetTried_ = false;
    int unnamedCounter_ = 0;
    QVector<PendingSave> pending_;
    qint64 maxPendingBytes_ = kMaxPendingBytes;
    qint64 pendingBytes_ = 0;
    // Ya se avisó: no repetir el aviso en cada reintento. Uno por causa.
    bool noDestinationWarned_ = false;
    bool writeFailing_ = false;
    bool backpressureWarned_ = false;
};

/// Fachada en el hilo de la interfaz: crea el hilo de cámara, le pasa órdenes
/// con cola y reenvía sus señales.
class CameraController : public QObject {
    Q_OBJECT

public:
    explicit CameraController(std::unique_ptr<CameraBackend> backend, QObject* parent = nullptr);
    ~CameraController() override;

    void start();
    /// Para y espera a que la cámara se libere. Puede bloquear lo que dure una
    /// transferencia USB: en la interfaz usa requestStop().
    void stop();
    /// Para sin bloquear; emite stopped() cuando la cámara está libre.
    void requestStop();
    void capture();
    void setDestination(const QString& folder);
    void setPollInterval(int ms);
    void setPollTimeout(int ms);
    void setReconnectDelays(const QVector<int>& delaysMs);
    void setHealthPolicy(const HealthPolicy& policy);
    void setMaxPendingBytes(qint64 bytes);
    /// Ver CameraWorker::setClaimReleaser. La función corre en el hilo de cámara.
    void setClaimReleaser(std::function<bool()> releaser);

    CameraState state() const { return state_; }

signals:
    void stateChanged(tetherstudio::CameraState state);
    void connected(const QString& model, const QString& port);
    void disconnected();
    void photoSaved(const QString& path, const QString& cameraName, const QDateTime& capturedAt);
    void errorOccurred(const QString& message, const QString& hint, int kind);
    /// Respuesta a requestStop(): la cámara está libre y el controlador se puede destruir.
    void stopped();
    /// Fotos que esperan en memoria para escribirse (disco lleno, sin destino…).
    void pendingChanged(int count);
    void clockSkewChanged(int seconds);
    void powerChanged(int battery, int shotsLeft);

private:
    QThread thread_;
    CameraWorker* worker_ = nullptr;
    CameraState state_ = CameraState::Disconnected;
    bool started_ = false;
    bool stopRequested_ = false;
};

}  // namespace tetherstudio

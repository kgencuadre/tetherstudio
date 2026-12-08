#include "core/camera/CameraWorker.h"

#include <limits>

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QLoggingCategory>
#include <QMetaObject>
#include <QSet>
#include <QStorageInfo>
#include <algorithm>
#include <cerrno>
#include <cstring>

#include "core/session/SessionName.h"
#include "core/util/AtomicFile.h"
#include "core/util/Log.h"

namespace tetherstudio {

namespace {
constexpr int kBackpressureRetryMs = 1000;
// Errores seguidos en el sondeo antes de dar la cámara por perdida.
constexpr int kMaxConsecutiveErrors = 10;
// Por debajo de esto libre, el sistema ya no deja escribir una foto: «disco lleno».
constexpr qint64 kDiskFullMarginBytes = 1024 * 1024;
}  // namespace

// ---------------------------------------------------------------------------
// CameraWorker (hilo de cámara)

CameraWorker::CameraWorker(std::unique_ptr<CameraBackend> backend) : backend_(std::move(backend)) {
    pollTimer_ = new QTimer(this);
    pollTimer_->setSingleShot(true);
    connect(pollTimer_, &QTimer::timeout, this, &CameraWorker::pollOnce);
    reconnectTimer_ = new QTimer(this);
    reconnectTimer_->setSingleShot(true);
    connect(reconnectTimer_, &QTimer::timeout, this, &CameraWorker::tryOpen);
    clockTimer_ = new QTimer(this);
    clockTimer_->setInterval(kClockCheckMs);
    connect(clockTimer_, &QTimer::timeout, this, &CameraWorker::checkClock);
    powerTimer_ = new QTimer(this);
    powerTimer_->setInterval(kPowerCheckMs);
    connect(powerTimer_, &QTimer::timeout, this, &CameraWorker::checkPower);
    powerSoonTimer_ = new QTimer(this);
    powerSoonTimer_->setSingleShot(true);
    powerSoonTimer_->setInterval(kPowerAfterPhotoMs);
    connect(powerSoonTimer_, &QTimer::timeout, this, &CameraWorker::checkPower);
}

int CameraWorker::clockWarning(const QDateTime& camera, const QDateTime& computer) {
    const qint64 seconds = computer.secsTo(camera);
    if (qAbs(seconds) <= kClockToleranceSeconds) return 0;
    return int(std::clamp<qint64>(seconds, std::numeric_limits<int>::min(),
                                  std::numeric_limits<int>::max()));
}

void CameraWorker::checkClock() {
    if (!running_ || !isLive()) return;
    const std::optional<QDateTime> camera = backend_->clock();
    const int skew = camera && camera->isValid() ? clockWarning(*camera, QDateTime::currentDateTime()) : 0;
    if (skew == clockSkew_) return;
    clockSkew_ = skew;
    qCInfo(lcCamera) << "hora de la cámara alejada" << skew << "s";
    emit clockSkewChanged(skew);
}

void CameraWorker::checkPower() {
    if (!running_ || !isLive()) return;
    const CameraPower power = backend_->power();
    if (power == power_) return;
    power_ = power;
    emit powerChanged(power.battery, power.shotsLeft);
}

CameraWorker::~CameraWorker() {
    if (backend_ && backend_->isOpen()) backend_->close();
}

void CameraWorker::start() {
    if (running_) return;
    running_ = true;
    reconnectAttempt_ = 0;
    recoverOnOpen_ = false;
    lastOpenError_.clear();
    claimReleaseTried_ = false;
    linkResetTried_ = false;
    setState(CameraState::Connecting);
    tryOpen();
}

void CameraWorker::stop() {
    running_ = false;
    pollTimer_->stop();
    clockTimer_->stop();
    powerTimer_->stop();
    powerSoonTimer_->stop();
    reconnectTimer_->stop();
    // Lo ya descargado no está en la cámara: se guarda antes de cerrar.
    for (const IncomingPhoto& photo : backend_->takeBuffered()) save(photo);
    flushPending();  // último intento antes de soltar la memoria
    if (!pending_.isEmpty()) {
        qCCritical(lcCamera) << pending_.size() << "fotos sin guardar al parar";
        emit errorOccurred(QStringLiteral("%1 fotos no se pudieron guardar").arg(pending_.size()),
                           QStringLiteral("Siguen en la tarjeta de la cámara."),
                           int(CameraError::Kind::Io));
        // Ya avisadas: la memoria se suelta y la interfaz deja de contarlas.
        pending_.clear();
        pendingBytes_ = 0;
        emit pendingChanged(0);
    }
    if (backend_->isOpen()) backend_->close();
    setState(CameraState::Disconnected);
    emit stopped();
}

void CameraWorker::setDestination(const QString& folder) {
    destination_ = folder;
    flushPending();  // lo que esperaba destino se guarda ya
}
void CameraWorker::setMaxPendingBytes(qint64 bytes) {
    maxPendingBytes_ = std::max<qint64>(1, bytes);
}

void CameraWorker::setPollInterval(int ms) { pollIntervalMs_ = std::max(0, ms); }
void CameraWorker::setPollTimeout(int ms) { pollTimeoutMs_ = std::max(0, ms); }

void CameraWorker::setHealthPolicy(const HealthPolicy& policy) { health_ = policy; }

void CameraWorker::setReconnectDelays(const QVector<int>& delaysMs) {
    if (!delaysMs.isEmpty()) reconnectDelays_ = delaysMs;
}

void CameraWorker::setClaimReleaser(std::function<bool()> releaser) {
    claimReleaser_ = std::move(releaser);
}

namespace {
// La cámara está en el bus pero no contesta: un reinicio del enlace la despierta.
// Sin cámara, o con otro proceso dueño de ella, reiniciar no sirve.
bool cameraIsStuck(const CameraError& e) {
    using K = CameraError::Kind;
    return e.kind == K::Timeout || e.kind == K::Io || e.kind == K::Unknown;
}
}  // namespace

void CameraWorker::tryOpen() {
    if (!running_) return;
    const OpenMode mode = recoverOnOpen_ ? OpenMode::Recover : OpenMode::Fresh;
    auto info = backend_->open({}, mode);
    // Plug and play: si el sistema tomó la cámara al enchufarla, se suelta y se
    // vuelve a abrir enseguida, antes de que la recupere.
    if (!info && info.error().kind == CameraError::Kind::Claimed && claimReleaser_ &&
        !claimReleaseTried_) {
        claimReleaseTried_ = true;
        if (claimReleaser_()) info = backend_->open({}, mode);
    }
    const bool resetNow = !info && cameraIsStuck(info.error()) && !linkResetTried_;
    if (resetNow) linkResetTried_ = true;
    if (resetNow && backend_->resetLink()) {
        // Como desenchufar el cable: la cámara vuelve a aparecer en el bus en un
        // momento. No se avisa: se intenta de nuevo enseguida (P053).
        qCInfo(lcCamera).noquote()
            << QStringLiteral("la cámara no contestaba (%1): se reinició el enlace")
                   .arg(info.error().toString());
        reconnectAttempt_ = 0;
        scheduleReconnect();
        return;
    }
    if (!info) {
        const CameraError& e = info.error();
        flushPending();  // con la cámara apagada, lo que espera se sigue intentando
        // Se reintenta cada pocos segundos: solo se registra y se avisa cuando cambia.
        if (const QString text = e.toString(); text != lastOpenError_) {
            lastOpenError_ = text;
            qCInfo(lcCamera).noquote() << "sin conexión:" << text << "· código" << e.code;
            const auto kind =
                e.kind == CameraError::Kind::NoCamera ? e.kind : CameraError::Kind::Link;
            emit errorOccurred(e.message, e.hint, int(kind));
        }
        scheduleReconnect();
        return;
    }
    reconnectAttempt_ = 0;
    recoverOnOpen_ = false;
    lastOpenError_.clear();
    claimReleaseTried_ = false;
    linkResetTried_ = false;
    markHealthy();
    qCInfo(lcCamera) << "conectada" << info->model << info->port;
    emit connected(info->model, info->port);
    checkClock();
    clockTimer_->start();
    checkPower();
    powerTimer_->start();
    flushPending();
    pollTimer_->start(pollIntervalMs_);
}

void CameraWorker::pollOnce() {
    if (!running_ || !isLive()) return;
    flushPending();
    if (overloaded()) {
        // Contrapresión: con mucha memoria ocupada no se piden más fotos; se
        // quedan en la cámara hasta que el disco acepte las que esperan.
        if (!backpressureWarned_)
            emit errorOccurred(
                QStringLiteral("Demasiadas fotos esperando para guardarse"),
                QStringLiteral(
                    "Las nuevas esperan en la cámara hasta que haya espacio en el disco."),
                int(CameraError::Kind::Io));
        backpressureWarned_ = true;
        pollTimer_->start(kBackpressureRetryMs);
        return;
    }
    backpressureWarned_ = false;
    auto photos = backend_->poll(pollTimeoutMs_);
    if (!photos) {
        onPollError(photos.error());
        return;
    }
    markHealthy();
    for (const IncomingPhoto& photo : *photos) save(photo);
    if (running_) pollTimer_->start(pollIntervalMs_);
}

void CameraWorker::capture() {
    if (!running_ || !isLive()) {
        emit errorOccurred(QStringLiteral("No hay cámara conectada"),
                           QStringLiteral("Conecta la cámara antes de disparar."),
                           int(CameraError::Kind::NoCamera));
        return;
    }
    if (!backend_->supportsCapture()) {
        emit errorOccurred(QStringLiteral("Este origen no puede disparar"), {},
                           int(CameraError::Kind::NotSupported));
        return;
    }
    if (overloaded()) {
        emit errorOccurred(QStringLiteral("No se dispara: hay demasiadas fotos sin guardar"),
                           QStringLiteral("Libera espacio en el disco."),
                           int(CameraError::Kind::Io));
        return;
    }
    auto photo = backend_->capture();
    if (!photo) {
        const CameraError& e = photo.error();
        qCWarning(lcCamera).noquote() << "error al disparar:" << e.toString();
        if (e.needsReconnect()) {
            dropConnection(e);
            return;
        }
        emit errorOccurred(e.message, e.hint, int(CameraError::Kind::Link));
        return;
    }
    markHealthy();
    save(*photo);
}

void CameraWorker::markHealthy() {
    consecutiveErrors_ = 0;
    sinceHealthy_.start();
    setState(CameraState::Connected);
}

void CameraWorker::onPollError(const CameraError& error) {
    qCWarning(lcCamera).noquote() << "error:" << error.toString();
    // Una foto perdida no es un problema de conexión: se dice y se sigue.
    if (error.kind == CameraError::Kind::PhotoLost) {
        emit errorOccurred(error.message, error.hint, int(error.kind));
        pollTimer_->start(pollIntervalMs_);
        return;
    }
    ++consecutiveErrors_;
    if (error.needsReconnect() || consecutiveErrors_ >= kMaxConsecutiveErrors) {
        dropConnection(error);
        return;
    }
    // Un error suelto no se enseña; si la cámara sigue sin contestar, lo dice el estado.
    if (sinceHealthy_.elapsed() >= health_.unresponsiveAfterMs) setState(CameraState::Unresponsive);
    pollTimer_->start(std::max(pollIntervalMs_, health_.errorBackoffMs));
}

void CameraWorker::dropConnection(const CameraError& cause) {
    qCWarning(lcCamera).noquote() << "conexión perdida:" << cause.toString();
    const QString hint =
        cause.kind == CameraError::Kind::Claimed
            ? cause.hint
            : QStringLiteral("Reconectando sola. Revisa que siga encendida y el cable o la Wi-Fi.");
    emit errorOccurred(QStringLiteral("Se perdió la conexión con la cámara"), hint,
                       int(CameraError::Kind::Link));
    pollTimer_->stop();
    backend_->close();
    recoverOnOpen_ = true;
    emit disconnected();
    scheduleReconnect();
}

void CameraWorker::scheduleReconnect() {
    if (!running_) return;
    setState(CameraState::Reconnecting);
    const int index = std::min<int>(reconnectAttempt_, int(reconnectDelays_.size()) - 1);
    ++reconnectAttempt_;
    reconnectTimer_->start(reconnectDelays_.at(index));
}

void CameraWorker::save(const IncomingPhoto& photo) {
    // Primero lo que esperaba, para mantener el orden de llegada.
    flushPending();
    PendingSave item = prepare(photo);
    // Si otra foto del mismo destino espera, esta va detrás para no adelantarla.
    const QString dest = effectiveDestination(item);
    const bool queuedAhead =
        std::any_of(pending_.cbegin(), pending_.cend(), [&](const PendingSave& p) {
            return (p.destination.isEmpty() ? destination_ : p.destination) == dest;
        });
    if (queuedAhead || trySave(item) == SaveResult::Retry) enqueue(std::move(item));
}

CameraWorker::PendingSave CameraWorker::prepare(const IncomingPhoto& photo) {
    QString name = QFileInfo(photo.name).fileName();
    if (!SessionName::isSafeFileName(name))
        name = QStringLiteral("foto-%1.JPG").arg(++unnamedCounter_, 4, 10, QLatin1Char('0'));
    return {photo, name, destination_};
}

QString CameraWorker::effectiveDestination(PendingSave& item) const {
    // Una foto va a la sesión donde llegó. Si esa carpeta ya no es una sesión
    // (borrada, disco desmontado, o era la bandeja «Sin sesión»), va al destino
    // actual: nunca se recrea la carpeta de otra sesión.
    if (!item.destination.isEmpty() && item.destination != destination_ &&
        !destination_.isEmpty()) {
        const QString manifest =
            QFileInfo(item.destination).absolutePath() + QStringLiteral("/session.json");
        if (!QFileInfo::exists(manifest)) item.destination = destination_;
    }
    return item.destination.isEmpty() ? destination_ : item.destination;
}

CameraWorker::SaveResult CameraWorker::trySave(PendingSave& item) {
    const IncomingPhoto& photo = item.photo;
    const QString destination = effectiveDestination(item);
    if (destination.isEmpty()) {
        if (!noDestinationWarned_)
            emit errorOccurred(
                QStringLiteral("Llegó %1 pero no hay sesión abierta").arg(photo.name),
                QStringLiteral("Se guardará en cuanto abras una sesión."),
                int(CameraError::Kind::Unknown));
        noDestinationWarned_ = true;
        return SaveResult::Retry;
    }
    noDestinationWarned_ = false;
    const QString& name = item.fileName;

    // La misma foto entregada dos veces se reconoce por su contenido: no se duplica.
    if (const QString same = AtomicFile::findIdentical(destination, name, photo.data);
        !same.isEmpty()) {
        qCInfo(lcCamera) << "repetida, ya estaba:" << same;
        emit photoSaved(same, photo.name, photo.capturedAt);
        return SaveResult::Saved;
    }

    Status ready = QDir().mkpath(destination)
                       ? Status{}
                       : fail(QStringLiteral("No se pudo crear la carpeta %1").arg(destination));
    Result<QString> saved = ready ? AtomicFile::writeNew(destination, name, photo.data)
                                  : Result<QString>(fail(ready.error()));
    if (!saved) {
        // Una línea por fallo, no una por reintento: el registro no se llena con el disco lleno.
        if (!writeFailing_)
            qCWarning(lcCamera) << "no se pudo guardar" << photo.name << ":" << saved.error();
        if (!writeFailing_)
            emit errorOccurred(
                saveFailureText(photo.name, saved.error(),
                                QStorageInfo(destination).bytesAvailable(), photo.data.size()),
                QStringLiteral("La foto espera en memoria y se guardará sola. Libera espacio o "
                               "revisa el disco."),
                int(CameraError::Kind::Io));
        writeFailing_ = true;
        return SaveResult::Retry;
    }
    writeFailing_ = false;
    qCInfo(lcCamera) << "guardada" << *saved << photo.data.size() << "bytes";
    emit photoSaved(*saved, photo.name, photo.capturedAt);
    if (running_) powerSoonTimer_->start();  // la tarjeta tiene un disparo menos
    return SaveResult::Saved;
}

QString CameraWorker::saveFailureText(const QString& photoName, const QString& error,
                                      qint64 bytesAvailable, qint64 bytesNeeded) {
    // QFile explica el fallo con el texto de Qt (traducido) o con strerror(ENOSPC).
    const QString noSpace[] = {QCoreApplication::translate("QIODevice", "No space left on device"),
                               QStringLiteral("No space left on device"),
                               QString::fromLocal8Bit(std::strerror(ENOSPC))};
    const bool systemSaysFull = std::ranges::any_of(
        noSpace, [&](const QString& t) { return !t.isEmpty() && error.contains(t); });
    if (systemSaysFull ||
        (bytesAvailable >= 0 && bytesAvailable < bytesNeeded + kDiskFullMarginBytes))
        return QStringLiteral("Disco lleno: %1 no se pudo guardar").arg(photoName);
    return QStringLiteral("No se pudo guardar %1: %2").arg(photoName, error);
}

void CameraWorker::enqueue(PendingSave item) {
    const IncomingPhoto& photo = item.photo;
    if (pendingBytes_ + photo.data.size() > maxPendingBytes_) {
        // Último recurso: sin memoria para esperar. Se dice qué foto y dónde está.
        qCCritical(lcCamera) << "sin memoria para esperar, se descarta" << photo.name;
        emit errorOccurred(
            QStringLiteral("%1 no se pudo guardar ni esperar en memoria").arg(photo.name),
            QStringLiteral("Sigue en la tarjeta de la cámara. Libera espacio en el disco."),
            int(CameraError::Kind::Io));
        return;
    }
    pendingBytes_ += photo.data.size();
    pending_.push_back(std::move(item));
    emit pendingChanged(int(pending_.size()));
}

void CameraWorker::flushPending() {
    if (pending_.isEmpty()) return;
    // Cada foto se intenta por su cuenta: una que no puede escribirse (su disco
    // falta) no bloquea a las demás. El orden se mantiene dentro de cada destino.
    QSet<QString> blocked;
    const qsizetype before = pending_.size();
    for (qsizetype i = 0; i < pending_.size();) {
        PendingSave& item = pending_[i];
        const QString dest = effectiveDestination(item);
        if (blocked.contains(dest) || trySave(item) == SaveResult::Retry) {
            blocked.insert(dest);
            ++i;
            continue;
        }
        pendingBytes_ -= item.photo.data.size();
        pending_.remove(i);
    }
    if (pending_.size() != before) emit pendingChanged(int(pending_.size()));
}

void CameraWorker::setState(CameraState state) {
    if (state_ == state) return;
    state_ = state;
    emit stateChanged(state);
}

// ---------------------------------------------------------------------------
// CameraController (hilo de la interfaz)

CameraController::CameraController(std::unique_ptr<CameraBackend> backend, QObject* parent)
    : QObject(parent), worker_(new CameraWorker(std::move(backend))) {
    thread_.setObjectName(QStringLiteral("camara"));
    worker_->moveToThread(&thread_);
    connect(&thread_, &QThread::finished, worker_, &QObject::deleteLater);

    connect(worker_, &CameraWorker::stateChanged, this, [this](CameraState s) {
        state_ = s;
        emit stateChanged(s);
    });
    connect(worker_, &CameraWorker::connected, this, &CameraController::connected);
    connect(worker_, &CameraWorker::disconnected, this, &CameraController::disconnected);
    connect(worker_, &CameraWorker::photoSaved, this, &CameraController::photoSaved);
    connect(worker_, &CameraWorker::errorOccurred, this, &CameraController::errorOccurred);
    connect(worker_, &CameraWorker::pendingChanged, this, &CameraController::pendingChanged);
    connect(worker_, &CameraWorker::clockSkewChanged, this, &CameraController::clockSkewChanged);
    connect(worker_, &CameraWorker::powerChanged, this, &CameraController::powerChanged);
    connect(worker_, &CameraWorker::stopped, this, [this] {
        state_ = CameraState::Disconnected;
        if (stopRequested_) {
            stopRequested_ = false;
            emit stopped();
        }
    });
    thread_.start();
}

CameraController::~CameraController() {
    stop();
    thread_.quit();
    thread_.wait();
}

void CameraController::start() {
    started_ = true;
    QMetaObject::invokeMethod(worker_, &CameraWorker::start, Qt::QueuedConnection);
}

void CameraController::stop() {
    // Tras un requestStop() también espera: el contrato es «al volver, libre».
    if (!started_ && !stopRequested_) return;
    started_ = false;
    // Bloquea hasta que el hilo de cámara cierre el backend: al volver, la
    // cámara está libre para otro proceso.
    QMetaObject::invokeMethod(worker_, &CameraWorker::stop, Qt::BlockingQueuedConnection);
    state_ = CameraState::Disconnected;
}

void CameraController::requestStop() {
    if (!started_) {
        QTimer::singleShot(0, this, &CameraController::stopped);
        return;
    }
    started_ = false;
    stopRequested_ = true;
    QMetaObject::invokeMethod(worker_, &CameraWorker::stop, Qt::QueuedConnection);
}

void CameraController::capture() {
    QMetaObject::invokeMethod(worker_, &CameraWorker::capture, Qt::QueuedConnection);
}

void CameraController::setDestination(const QString& folder) {
    QMetaObject::invokeMethod(
        worker_, [w = worker_, folder] { w->setDestination(folder); }, Qt::QueuedConnection);
}

void CameraController::setPollInterval(int ms) {
    QMetaObject::invokeMethod(
        worker_, [w = worker_, ms] { w->setPollInterval(ms); }, Qt::QueuedConnection);
}

void CameraController::setMaxPendingBytes(qint64 bytes) {
    QMetaObject::invokeMethod(
        worker_, [w = worker_, bytes] { w->setMaxPendingBytes(bytes); }, Qt::QueuedConnection);
}

void CameraController::setPollTimeout(int ms) {
    QMetaObject::invokeMethod(
        worker_, [w = worker_, ms] { w->setPollTimeout(ms); }, Qt::QueuedConnection);
}

void CameraController::setClaimReleaser(std::function<bool()> releaser) {
    QMetaObject::invokeMethod(
        worker_,
        [w = worker_, r = std::move(releaser)]() mutable { w->setClaimReleaser(std::move(r)); },
        Qt::QueuedConnection);
}

void CameraController::setHealthPolicy(const HealthPolicy& policy) {
    QMetaObject::invokeMethod(
        worker_, [w = worker_, policy] { w->setHealthPolicy(policy); }, Qt::QueuedConnection);
}

void CameraController::setReconnectDelays(const QVector<int>& delaysMs) {
    QMetaObject::invokeMethod(
        worker_, [w = worker_, delaysMs] { w->setReconnectDelays(delaysMs); },
        Qt::QueuedConnection);
}

}  // namespace tetherstudio

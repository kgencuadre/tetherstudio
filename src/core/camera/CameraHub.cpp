#include "core/camera/CameraHub.h"

#include <QTimer>
#include <algorithm>

#include "core/camera/SystemCameraClaim.h"
#include "core/util/Log.h"

namespace tetherstudio {

CameraHub::CameraHub(Factory factory, QObject* parent)
    : QObject(parent), factory_(std::move(factory)) {}

CameraHub::~CameraHub() { stopAll(); }

CameraHub::Kind CameraHub::kindOf(const QString& source) {
    if (source == QLatin1String("usb")) return Kind::Usb;
    if (source.startsWith(QLatin1String("wifi:"))) return Kind::Wifi;
    return Kind::Other;
}

Status CameraHub::checkLimits(const QString& source) const {
    if (findActive(source)) return fail(tr("Esa cámara ya está conectada"));
    const Kind kind = kindOf(source);
    const auto count = std::count_if(active_.cbegin(), active_.cend(),
                                     [kind](const Camera& c) { return kindOf(c.source) == kind; });
    if (kind == Kind::Usb && count >= kMaxUsb)
        return fail(tr("Solo se puede conectar %1 cámara por USB").arg(kMaxUsb));
    if (kind == Kind::Wifi && count >= kMaxWifi)
        return fail(tr("Se pueden conectar hasta %1 cámaras por Wi-Fi").arg(kMaxWifi));
    // El tope de su tipo primero: dice mejor qué pasa.
    if (active_.size() >= kMaxCameras)
        return fail(tr("Ya hay %1 cámaras conectadas: suelta una antes").arg(kMaxCameras));
    return {};
}

Status CameraHub::connectCamera(const QString& source) {
    if (source.isEmpty()) return fail(tr("No se eligió ninguna cámara"));
    if (Status ok = checkLimits(source); !ok) return ok;

    auto* controller = new CameraController(factory_(source), this);
    wire(controller, source);
    controller->setDestination(destination_);
    // Por USB el sistema puede quedarse la cámara al enchufarla: se suelta sola.
    if (source.startsWith(QLatin1String("usb")))
        controller->setClaimReleaser(releaseSystemCameraClaim);
    const bool waiting = isReleasing(source);
    active_.push_back({source, controller, 0, waiting});
    if (waiting)
        qCInfo(lcCamera) << "cámara" << source << "espera a que se suelte su conexión anterior";
    else
        controller->start();
    return {};
}

void CameraHub::wire(CameraController* controller, const QString& source) {
    // Estado, conexión y cola: solo mientras la cámara sigue conectada. Fotos y
    // errores: también mientras se suelta.
    connect(controller, &CameraController::stateChanged, this,
            [this, controller, source](CameraState s) {
                if (isActive(controller)) emit stateChanged(source, s);
            });
    connect(controller, &CameraController::connected, this,
            [this, controller, source](const QString& model, const QString& port) {
                if (isActive(controller)) emit connected(source, model, port);
            });
    connect(controller, &CameraController::clockSkewChanged, this,
            [this, controller, source](int seconds) {
                if (isActive(controller)) emit clockSkewChanged(source, seconds);
            });
    connect(controller, &CameraController::powerChanged, this,
            [this, controller, source](int battery, int shotsLeft) {
                if (isActive(controller)) emit powerChanged(source, battery, shotsLeft);
            });
    connect(controller, &CameraController::disconnected, this, [this, controller, source] {
        if (isActive(controller)) emit disconnected(source);
    });
    connect(controller, &CameraController::pendingChanged, this, [this, controller](int count) {
        const auto it = std::find_if(active_.begin(), active_.end(), [controller](const Camera& c) {
            return c.controller == controller;
        });
        if (it == active_.end()) return;
        it->pending = count;
        emitPending();
    });
    connect(controller, &CameraController::errorOccurred, this,
            [this, source](const QString& message, const QString& hint, int kind) {
                emit errorOccurred(source, message, hint, kind);
            });
    connect(controller, &CameraController::photoSaved, this,
            [this, source](const QString& path, const QString&, const QDateTime& capturedAt) {
                emit photoSaved(source, path, capturedAt);
            });
    connect(controller, &CameraController::stopped, this,
            [this, controller, source] { onStopped(controller, source); });
}

void CameraHub::release(const QString& source) {
    const auto it = std::find_if(active_.begin(), active_.end(),
                                 [&source](const Camera& c) { return c.source == source; });
    if (it == active_.end()) return;
    const Camera camera = *it;
    active_.erase(it);
    releasing_.push_back(camera);
    emitPending();
    camera.controller->requestStop();
}

void CameraHub::releaseAll() {
    if (active_.isEmpty() && releasing_.isEmpty()) {
        QTimer::singleShot(0, this, &CameraHub::allReleased);
        return;
    }
    const QStringList all = sources();
    for (const QString& source : all) release(source);
}

void CameraHub::onStopped(CameraController* controller, const QString& source) {
    const auto it =
        std::find_if(releasing_.begin(), releasing_.end(),
                     [controller](const Camera& c) { return c.controller == controller; });
    if (it == releasing_.end()) return;
    releasing_.erase(it);
    controller->deleteLater();
    emit released(source);
    // La conexión nueva del mismo origen arranca ahora que la vieja está libre.
    if (Camera* next = findActive(source); next && next->waiting && !isReleasing(source)) {
        next->waiting = false;
        next->controller->start();
    }
    if (releasing_.isEmpty()) emit allReleased();
}

void CameraHub::stopAll() {
    // Primero las que ya se soltaban; luego el resto. Al volver, todas están libres.
    for (const Camera& c : std::as_const(releasing_)) c.controller->stop();
    for (const Camera& c : std::as_const(active_)) c.controller->stop();
}

void CameraHub::setDestination(const QString& folder) {
    destination_ = folder;
    for (const Camera& c : std::as_const(active_)) c.controller->setDestination(folder);
}

void CameraHub::capture(const QString& source) {
    if (Camera* c = findActive(source)) c->controller->capture();
}

QStringList CameraHub::sources() const {
    QStringList out;
    for (const Camera& c : active_) out << c.source;
    return out;
}

CameraState CameraHub::state(const QString& source) const {
    const Camera* c = findActive(source);
    if (!c) return CameraState::Disconnected;
    return c->waiting ? CameraState::Connecting : c->controller->state();
}

int CameraHub::pendingCount() const {
    int total = 0;
    for (const Camera& c : active_) total += c.pending;
    return total;
}

CameraHub::Camera* CameraHub::findActive(const QString& source) {
    const auto it = std::find_if(active_.begin(), active_.end(),
                                 [&source](const Camera& c) { return c.source == source; });
    return it == active_.end() ? nullptr : &*it;
}

const CameraHub::Camera* CameraHub::findActive(const QString& source) const {
    const auto it = std::find_if(active_.cbegin(), active_.cend(),
                                 [&source](const Camera& c) { return c.source == source; });
    return it == active_.cend() ? nullptr : &*it;
}

bool CameraHub::isActive(const CameraController* controller) const {
    return std::any_of(active_.cbegin(), active_.cend(),
                       [controller](const Camera& c) { return c.controller == controller; });
}

bool CameraHub::isReleasing(const QString& source) const {
    return std::any_of(releasing_.cbegin(), releasing_.cend(),
                       [&source](const Camera& c) { return c.source == source; });
}

void CameraHub::emitPending() { emit pendingChanged(pendingCount()); }

}  // namespace tetherstudio

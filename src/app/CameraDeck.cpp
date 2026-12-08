#include "app/CameraDeck.h"

#include <algorithm>

#include "core/camera/CameraHub.h"

namespace tetherstudio {

namespace {

QString kindName(const QString& source) {
    if (source == QLatin1String("usb")) return QStringLiteral("usb");
    if (source.startsWith(QLatin1String("wifi:"))) return QStringLiteral("wifi");
    if (source.startsWith(QLatin1String("folder:"))) return QStringLiteral("folder");
    return QStringLiteral("demo");
}

constexpr int kLowBattery = 15;    // por debajo, aviso de batería (%)
constexpr int kAlmostFullCard = 100;  // menos disparos restantes, aviso de tarjeta

QString wifiSource(const QVariantMap& networkCamera) {
    return QStringLiteral("wifi:") + networkCamera.value(QStringLiteral("ip")).toString();
}

}  // namespace

QString cameraStateName(CameraState state) {
    switch (state) {
        case CameraState::Connected: return QStringLiteral("connected");
        case CameraState::Connecting: return QStringLiteral("connecting");
        case CameraState::Reconnecting: return QStringLiteral("reconnecting");
        case CameraState::Unresponsive: return QStringLiteral("unresponsive");
        case CameraState::Disconnected: break;
    }
    return QStringLiteral("disconnected");
}

CameraDeck::CameraDeck(CameraHub* hub, QSettings* settings, Primary primary, QObject* parent)
    : QObject(parent), hub_(hub), known_(settings), primary_(std::move(primary)) {
    connect(hub_, &CameraHub::stateChanged, this, &CameraDeck::changed);
    connect(hub_, &CameraHub::disconnected, this, &CameraDeck::changed);
    connect(hub_, &CameraHub::released, this, [this](const QString& source) {
        clockSkews_.remove(source);
        powers_.remove(source);
        emit changed();
    });
    connect(hub_, &CameraHub::powerChanged, this,
            [this](const QString& source, int battery, int shotsLeft) {
                powers_.insert(source, CameraPower{battery, shotsLeft});
                emit changed();
            });
    connect(hub_, &CameraHub::clockSkewChanged, this, [this](const QString& source, int seconds) {
        if (seconds == 0) {
            clockSkews_.remove(source);
        } else {
            clockSkews_.insert(source, seconds);
        }
        emit changed();
    });
    connect(hub_, &CameraHub::connected, this,
            [this](const QString& source, const QString& model, const QString&) {
                models_.insert(source, model);
                // Una cámara real nueva queda en «Mis cámaras» como manual. Por Wi-Fi
                // el modelo es genérico: vale el nombre con que se anuncia.
                known_.remember(source,
                                source == QLatin1String("usb")
                                    ? model
                                    : announced(source).value(QStringLiteral("name")).toString());
                emit changed();
            });
}

QString CameraDeck::stateOf(const QString& source) const {
    return cameraStateName(hub_->state(source));
}

QString CameraDeck::displayName(const QString& source) const {
    if (const QString name = known_.nameOf(source); !name.isEmpty()) return name;
    if (source == QLatin1String("mock")) return tr("Demostración");
    if (source.startsWith(QLatin1String("folder:"))) return tr("Carpeta");
    if (const QString name = announced(source).value(QStringLiteral("name")).toString();
        !name.isEmpty())
        return name;
    if (const QString model = models_.value(source); !model.isEmpty()) return model;
    return source.startsWith(QLatin1String("wifi:")) ? tr("Cámara en %1").arg(source.mid(5))
                                                     : tr("Cámara USB");
}

QVariantMap CameraDeck::announced(const QString& source) const {
    if (!primary_.discovered || kindName(source) != QLatin1String("wifi")) return {};
    const QVariantList found = primary_.discovered();
    for (const QVariant& v : found)
        if (const QVariantMap cam = v.toMap(); wifiSource(cam) == source) return cam;
    return {};
}

bool CameraDeck::isLive(const QString& source) const {
    const CameraState state = hub_->state(source);
    return state == CameraState::Connected || state == CameraState::Unresponsive;
}

QVariantMap CameraDeck::describe(const QString& source) const {
    const QString primary = primary_.source();
    const CameraPower power = powers_.value(source);
    return {{QStringLiteral("source"), source},
            {QStringLiteral("name"), displayName(source)},
            {QStringLiteral("kind"), kindName(source)},
            {QStringLiteral("address"),
             source.startsWith(QLatin1String("wifi:")) && !CameraLocator::isWaiting(source)
                 ? source.mid(5)
                 : QString()},
            {QStringLiteral("state"), stateOf(source)},
            {QStringLiteral("model"), models_.value(source)},
            {QStringLiteral("primary"), !primary.isEmpty() && source == primary},
            {QStringLiteral("shooter"), source == shooter()},
            {QStringLiteral("auto"), source == known_.autoSource()},
            {QStringLiteral("known"), known_.contains(source)},
            {QStringLiteral("clockSkew"), clockSkews_.value(source, 0)},
            {QStringLiteral("battery"), power.battery},
            {QStringLiteral("shotsLeft"), power.shotsLeft},
            {QStringLiteral("lowBattery"), power.battery >= 0 && power.battery < kLowBattery},
            {QStringLiteral("cardFull"), power.shotsLeft >= 0 && power.shotsLeft < kAlmostFullCard}};
}

QVariantList CameraDeck::cameras() const {
    QVariantList out;
    const QString primary = primary_.source();
    if (!primary.isEmpty()) out << describe(primary);
    for (const QString& source : hub_->sources())
        if (source != primary) out << describe(source);
    return out;
}

QVariantList CameraDeck::known() const {
    QVariantList out;
    for (const KnownCameras::Camera& c : known_.all()) out << describe(c.source);
    return out;
}

QVariantList CameraDeck::addable() const {
    QVariantList out;
    const QStringList connected = hub_->sources();  // una sola copia: sus iteradores casan
    QSet<QString> listed(connected.cbegin(), connected.cend());
    // El USB no se anuncia: se ofrece siempre.
    if (!listed.contains(QStringLiteral("usb"))) out << describe(QStringLiteral("usb"));
    if (!primary_.discovered) return out;
    const QVariantList found = primary_.discovered();
    for (const QVariant& v : found) {
        const QString source = wifiSource(v.toMap());
        if (!listed.contains(source)) out << describe(source);
    }
    return out;
}

QVariantList CameraDeck::listed() const {
    const auto row = [this](QVariantMap camera, bool inUse) {
        const QString source = camera.value(QStringLiteral("source")).toString();
        camera.insert(QStringLiteral("inUse"), inUse);
        camera.insert(QStringLiteral("paired"), known_.contains(source));
        camera.insert(QStringLiteral("manufacturer"),
                      announced(source).value(QStringLiteral("manufacturer")));
        return camera;
    };
    QVariantList out;
    const QVariantList inUse = cameras();
    QSet<QString> used;
    for (const QVariant& v : inUse) {
        const QVariantMap camera = v.toMap();
        const QString source = camera.value(QStringLiteral("source")).toString();
        used.insert(source);
        const QString kind = camera.value(QStringLiteral("kind")).toString();
        const bool detectable = kind == QLatin1String("usb") || kind == QLatin1String("wifi");
        if (!detectable || isLive(source) || manual_.contains(source) ||
            !announced(source).isEmpty())
            out << row(camera, true);
    }
    // En demostración no se ofrecen cámaras reales.
    if (!primary_.discovered || primary_.source() == QLatin1String("mock")) return out;
    const QVariantList found = primary_.discovered();
    for (const QVariant& v : found) {
        const QString source = wifiSource(v.toMap());
        if (!used.contains(source)) out << row(describe(source), false);
    }
    return out;
}

bool CameraDeck::isListed(const QString& source) const {
    const QVariantList rows = listed();
    return std::any_of(rows.cbegin(), rows.cend(), [&source](const QVariant& row) {
        return row.toMap().value(QStringLiteral("source")).toString() == source;
    });
}

QString CameraDeck::shooter() const {
    const QStringList connected = hub_->sources();
    if (connected.contains(chosenShooter_)) return chosenShooter_;
    const QString primary = primary_.source();
    if (!primary.isEmpty() && isLive(primary)) return primary;
    // Una principal ausente (la automática apagada) no deja sin disparar a las demás.
    for (const QString& source : connected)
        if (isLive(source)) return source;
    if (!primary.isEmpty()) return primary;
    return connected.value(0);
}

bool CameraDeck::connectCamera(const QString& source) {
    // «wifi:@…» no es una dirección: esa cámara se conecta sola al aparecer.
    if (source.isEmpty() || CameraLocator::isWaiting(source)) return false;
    // Sin principal, la que se conecta pasa a serlo (la de Inicio y la automática).
    if (primary_.source().isEmpty()) {
        primary_.connect(source);
        emit changed();
        return true;
    }
    if (Status ok = hub_->connectCamera(source); !ok) {
        primary_.notify(ok.error(), tr("Suelta otra cámara antes de conectar esta."));
        return false;
    }
    emit changed();
    return true;
}

bool CameraDeck::connectManually(const QString& source) {
    if (source.isEmpty() || CameraLocator::isWaiting(source)) return false;
    const bool already = hub_->sources().contains(source);
    manual_.insert(source);
    if (!already && !connectCamera(source)) {
        manual_.remove(source);
        return false;
    }
    emit changed();
    return true;
}

void CameraDeck::release(const QString& source) {
    manual_.remove(source);
    if (source == primary_.source())
        primary_.release();
    else
        hub_->release(source);
    if (chosenShooter_ == source) chosenShooter_.clear();
    emit changed();
}

void CameraDeck::setShooter(const QString& source) {
    if (!hub_->sources().contains(source) || chosenShooter_ == source) return;
    chosenShooter_ = source;
    emit changed();
}

void CameraDeck::setAuto(const QString& source, bool on) {
    if (on)
        known_.setAutoSource(source);
    else if (known_.autoSource() == source)
        known_.setAutoSource({});
    emit changed();
}

bool CameraDeck::rename(const QString& source, const QString& name) {
    const bool done = known_.rename(source, name);
    if (done) emit changed();
    return done;
}

void CameraDeck::forget(const QString& source) {
    if (known_.forget(source)) emit changed();
}

}  // namespace tetherstudio

#include "core/camera/KnownCameras.h"

#include <QSet>
#include <QStringList>

namespace tetherstudio {

namespace {

const QString kKeyList = QStringLiteral("station/cameras");  // «origen|nombre»
const QString kKeyAuto = QStringLiteral("station/autoCamera");
const QString kKeyMigrated = QStringLiteral("station/camerasMigrated");
const QString kKeyOldWifi = QStringLiteral("camera/knownWifi");  // «ip|nombre»
const QString kKeyIds = QStringLiteral("station/cameraIds");     // «origen|mac|udn»
constexpr int kMaxCameras = 16;

QString defaultName(const QString& source) {
    if (source == QLatin1String("usb")) return QStringLiteral("Cámara USB");
    if (CameraLocator::isWaiting(source)) return QStringLiteral("Cámara Wi-Fi");
    return QStringLiteral("Cámara en %1").arg(source.mid(5));
}

}  // namespace

KnownCameras::KnownCameras(QSettings* settings) : settings_(settings) {}

bool KnownCameras::isRealCamera(const QString& source) {
    return source == QLatin1String("usb") ||
           (source.startsWith(QLatin1String("wifi:")) && source.size() > 5);
}

QVector<KnownCameras::Camera> KnownCameras::all() const {
    QVector<Camera> out;
    for (const QString& item : settings_->value(kKeyList).toStringList()) {
        const QString source = item.section(QLatin1Char('|'), 0, 0);
        if (!isRealCamera(source)) continue;
        const QString name = item.section(QLatin1Char('|'), 1);
        out.append({source, name.isEmpty() ? defaultName(source) : name});
    }
    return out;
}

QString KnownCameras::nameOf(const QString& source) const {
    for (const Camera& c : all())
        if (c.source == source) return c.name;
    return {};
}

bool KnownCameras::contains(const QString& source) const { return !nameOf(source).isEmpty(); }

void KnownCameras::store(const QVector<Camera>& cameras) {
    QStringList list;
    for (const Camera& c : cameras) list << c.source + QLatin1Char('|') + c.name;
    settings_->setValue(kKeyList, list.mid(0, kMaxCameras));
}

bool KnownCameras::remember(const QString& source, const QString& name) {
    if (!isRealCamera(source) || contains(source)) return false;
    QVector<Camera> cameras = all();
    const QString clean = name.trimmed().remove(QLatin1Char('|'));
    cameras.append({source, clean.isEmpty() ? defaultName(source) : clean});
    store(cameras);
    return true;
}

bool KnownCameras::rename(const QString& source, const QString& name) {
    const QString clean = name.trimmed().remove(QLatin1Char('|')).left(40);
    if (clean.isEmpty()) return false;
    QVector<Camera> renamed;
    bool found = false;
    for (const Camera& c : all()) {
        found = found || c.source == source;
        renamed.append({c.source, c.source == source ? clean : c.name});
    }
    if (!found) return false;
    store(renamed);
    return true;
}

bool KnownCameras::forget(const QString& source) {
    QVector<Camera> kept;
    for (const Camera& c : all())
        if (c.source != source) kept.append(c);
    if (kept.size() == all().size()) return false;
    store(kept);
    QHash<QString, CameraIdentity> ids = identities();
    if (ids.remove(source) > 0) storeIdentities(ids);
    if (autoSource() == source) setAutoSource({});
    return true;
}

QHash<QString, CameraIdentity> KnownCameras::identities() const {
    QHash<QString, CameraIdentity> out;
    for (const QString& item : settings_->value(kKeyIds).toStringList()) {
        const QString source = item.section(QLatin1Char('|'), 0, 0);
        const CameraIdentity id = CameraIdentity::fromText(item.section(QLatin1Char('|'), 1));
        if (isRealCamera(source) && !id.isEmpty()) out.insert(source, id);
    }
    return out;
}

void KnownCameras::storeIdentities(const QHash<QString, CameraIdentity>& ids) {
    QStringList list;
    for (auto it = ids.cbegin(); it != ids.cend(); ++it)
        list << it.key() + QLatin1Char('|') + it.value().toText();
    list.sort();  // el mismo orden siempre: los ajustes no cambian sin motivo
    settings_->setValue(kKeyIds, list.mid(0, kMaxCameras));
}

CameraIdentity KnownCameras::identityOf(const QString& source) const {
    return identities().value(source);
}

bool KnownCameras::setIdentity(const QString& source, const CameraIdentity& id) {
    if (id.isEmpty() || !contains(source)) return false;
    QHash<QString, CameraIdentity> ids = identities();
    const CameraIdentity old = ids.value(source);
    // Es otro aparato si algún dato que tienen los dos no coincide.
    const auto differs = [](const QString& a, const QString& b) {
        return !a.isEmpty() && !b.isEmpty() && a != b;
    };
    if (differs(old.mac, id.mac) || differs(old.udn, id.udn)) return false;
    // Completa lo que falte (la MAC llega después del UDN, o al revés).
    const CameraIdentity merged{id.mac.isEmpty() ? old.mac : id.mac,
                                id.udn.isEmpty() ? old.udn : id.udn};
    if (merged.mac == old.mac && merged.udn == old.udn) return false;
    ids.insert(source, merged);
    storeIdentities(ids);
    return true;
}

void KnownCameras::relocate(const QVector<CameraLocator::Move>& moves) {
    if (moves.isEmpty()) return;
    QHash<QString, QString> to;
    for (const CameraLocator::Move& m : moves) to.insert(m.from, m.to);
    // Un registro que no se mueve y está donde llega otra es de esa IP vieja: sobra.
    QSet<QString> targets;
    for (const Camera& c : all())
        if (to.contains(c.source)) targets.insert(to.value(c.source));
    const auto stale = [&](const QString& source) {
        return !to.contains(source) && targets.contains(source);
    };

    QVector<Camera> out;
    QSet<QString> listed;
    for (const Camera& c : all()) {
        if (stale(c.source)) continue;
        const QString source = to.value(c.source, c.source);
        if (listed.contains(source)) continue;
        listed.insert(source);
        // Un nombre automático («Cámara en 10.0.0.5») ya no diría la verdad.
        const bool generic = c.name == defaultName(c.source);
        out.append({source, generic ? defaultName(source) : c.name});
    }
    store(out);

    QHash<QString, CameraIdentity> ids;
    const QHash<QString, CameraIdentity> old = identities();
    for (auto it = old.cbegin(); it != old.cend(); ++it)
        if (!stale(it.key())) ids.insert(to.value(it.key(), it.key()), it.value());
    storeIdentities(ids);

    // La automática sigue a su cámara. Si era un registro viejo de una IP que ahora
    // ocupa otra cámara guardada, se queda en esa IP, como hasta ahora.
    const QString automatic = settings_->value(kKeyAuto).toString();
    if (to.contains(automatic)) settings_->setValue(kKeyAuto, to.value(automatic));
}

QString KnownCameras::autoSource() const {
    const QString source = settings_->value(kKeyAuto).toString();
    return isRealCamera(source) ? source : QString();
}

void KnownCameras::setAutoSource(const QString& source) {
    if (source.isEmpty() || !isRealCamera(source)) {
        settings_->remove(kKeyAuto);
        return;
    }
    remember(source, {});
    settings_->setValue(kKeyAuto, source);
}

void KnownCameras::migrate(const QString& currentSource, bool autoConnect) {
    if (settings_->value(kKeyMigrated, false).toBool()) return;
    settings_->setValue(kKeyMigrated, true);
    for (const QString& item : settings_->value(kKeyOldWifi).toStringList()) {
        const QString ip = item.section(QLatin1Char('|'), 0, 0);
        if (!ip.isEmpty())
            remember(QStringLiteral("wifi:") + ip, item.section(QLatin1Char('|'), 1));
    }
    if (!isRealCamera(currentSource)) return;
    remember(currentSource, {});
    if (autoConnect) setAutoSource(currentSource);
}

}  // namespace tetherstudio

#include "app/WifiCameraTracker.h"

#include "core/util/Log.h"

namespace tetherstudio {

WifiCameraTracker::WifiCameraTracker(NetworkDiscovery* discovery, KnownCameras* known, Moved moved,
                                     QObject* parent)
    : QObject(parent), discovery_(discovery), known_(known), moved_(std::move(moved)) {
    connect(discovery_, &NetworkDiscovery::camerasChanged, this, &WifiCameraTracker::update);
}

QVector<CameraLocator::Seen> WifiCameraTracker::seen() const {
    QVector<CameraLocator::Seen> out;
    for (const NetworkCamera& c : discovery_->cameras())
        out.push_back({c.ip, {c.mac, c.udn}, c.lastSeen});
    return out;
}

void WifiCameraTracker::update() {
    const QVector<CameraLocator::Seen> now = seen();
    // Las guardadas que se ven en su IP aprenden quién son (cámaras de antes de
    // esta versión, o la MAC que llega después del UDN). Nunca se cambia por otra.
    for (const CameraLocator::Seen& s : now)
        if (!s.id.isEmpty() && known_->setIdentity(CameraLocator::wifiSource(s.ip), s.id))
            qCInfo(lcCamera).noquote() << "identidad de" << s.ip << ":" << s.id.mac << s.id.udn;

    QVector<CameraLocator::Known> stored;
    for (const KnownCameras::Camera& c : known_->all())
        stored.push_back({c.source, known_->identityOf(c.source)});
    const QVector<CameraLocator::Move> moves = CameraLocator::moves(stored, now);
    if (moves.isEmpty()) return;
    for (const CameraLocator::Move& m : moves)
        qCInfo(lcCamera).noquote() << "cámara" << m.from << "ahora en" << m.to;
    known_->relocate(moves);
    for (const CameraLocator::Move& m : moves) moved_(m.from, m.to);
}

}  // namespace tetherstudio

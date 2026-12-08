#include "core/network/PeerProtocol.h"

#include <QUuid>
#include <QVersionNumber>

namespace tetherstudio {

namespace {

const QHostAddress kTailnetNetwork(QStringLiteral("100.64.0.0"));
constexpr int kTailnetPrefixLength = 10;

}  // namespace

PeerMatch matchPeer(const QString& myVersion, const PeerStation& theirs) {
    if (theirs.protocol < kOldestPeerProtocol || theirs.protocol > kNewestPeerProtocol)
        return PeerMatch::Incompatible;
    const QVersionNumber mine = QVersionNumber::fromString(myVersion);
    const QVersionNumber other = QVersionNumber::fromString(theirs.version);
    if (!mine.isNull() && !other.isNull() && other > mine) return PeerMatch::TheirsNewer;
    return PeerMatch::Compatible;
}

bool PeerProtocol::isTailnetAddress(const QHostAddress& address) {
    return address.protocol() == QAbstractSocket::IPv4Protocol &&
           address.isInSubnet(kTailnetNetwork, kTailnetPrefixLength);
}

bool PeerProtocol::isAllowedAddress(const QHostAddress& address) {
    return address.isLoopback() || isTailnetAddress(address);
}

bool PeerProtocol::isSessionId(const QString& id) {
    const QUuid uuid(id);
    return !uuid.isNull() && uuid.toString(QUuid::WithoutBraces) == id;
}

}  // namespace tetherstudio

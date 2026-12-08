// Reglas del protocolo de puesto que comparten el servidor y el cliente (y Selección).

#include <QTest>

#include "core/network/PeerProtocol.h"

using namespace tetherstudio;

class TstPeerProtocol : public QObject {
    Q_OBJECT

private slots:
    void allowedAddresses() {
        QVERIFY(PeerProtocol::isAllowedAddress(QHostAddress(QStringLiteral("100.64.0.1"))));
        QVERIFY(PeerProtocol::isAllowedAddress(QHostAddress(QStringLiteral("100.127.255.254"))));
        QVERIFY(PeerProtocol::isAllowedAddress(QHostAddress::LocalHost));
        QVERIFY(PeerProtocol::isAllowedAddress(QHostAddress::LocalHostIPv6));
        QVERIFY(!PeerProtocol::isAllowedAddress(QHostAddress(QStringLiteral("100.128.0.1"))));
        QVERIFY(!PeerProtocol::isAllowedAddress(QHostAddress(QStringLiteral("192.168.1.5"))));
        QVERIFY(!PeerProtocol::isAllowedAddress(QHostAddress::Any));
        QVERIFY(!PeerProtocol::isAllowedAddress(QHostAddress()));
    }

    void tailnetOnly() {
        QVERIFY(PeerProtocol::isTailnetAddress(QHostAddress(QStringLiteral("100.100.1.2"))));
        QVERIFY(!PeerProtocol::isTailnetAddress(QHostAddress::LocalHost));
    }

    void sessionIds() {
        QVERIFY(PeerProtocol::isSessionId(QStringLiteral("0b1c2d3e-4f50-4a6b-8c7d-9e0f1a2b3c4d")));
        QVERIFY(!PeerProtocol::isSessionId(QStringLiteral("{0b1c2d3e-4f50-4a6b-8c7d-9e0f1a2b3c4d}")));
        QVERIFY(!PeerProtocol::isSessionId(QStringLiteral("0B1C2D3E-4F50-4A6B-8C7D-9E0F1A2B3C4D")));
        QVERIFY(!PeerProtocol::isSessionId(QStringLiteral("../etc")));
    }

    void portAndLimits() {
        QCOMPARE(PeerProtocol::kPort, quint16(8481));
        QCOMPARE(PeerProtocol::kMaxBodyBytes, qint64(1024 * 1024));
    }

    void matchByProtocol() {
        PeerStation theirs{QStringLiteral("id"), QStringLiteral("A"), {}, QStringLiteral("1.0.0"), 1};
        QCOMPARE(matchPeer(QStringLiteral("1.0.0"), theirs), PeerMatch::Compatible);
        theirs.version = QStringLiteral("1.2.0");
        QCOMPARE(matchPeer(QStringLiteral("1.0.0"), theirs), PeerMatch::TheirsNewer);
        theirs.protocol = kNewestPeerProtocol + 1;
        QCOMPARE(matchPeer(QStringLiteral("1.0.0"), theirs), PeerMatch::Incompatible);
    }
};

QTEST_GUILESS_MAIN(TstPeerProtocol)
#include "tst_peer_protocol.moc"

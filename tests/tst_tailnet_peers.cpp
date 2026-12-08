#include <QtTest>

#include "PlatformSkips.h"
#include "core/network/TailnetPeers.h"

using namespace tetherstudio;

// Dirección Tailscale propia y vecinos, leídos de «tailscale status --json».
class TstTailnetPeers : public QObject {
    Q_OBJECT
    QTemporaryDir dir_;

    static QByteArray statusJson() {
        return R"({"BackendState":"Running",
"Self":{"HostName":"estudio","DNSName":"estudio.tail1.ts.net.","OS":"macOS","Online":true,
        "TailscaleIPs":["fd7a:115c:a1e0::1","100.101.1.2"]},
"Peer":{
 "nodekey:a":{"HostName":"pc-oficina","DNSName":"pc-oficina.tail1.ts.net.","OS":"windows","Online":true,
              "TailscaleIPs":["100.64.0.7","fd7a:115c:a1e0::7"]},
 "nodekey:b":{"HostName":"portatil","DNSName":"portatil.tail1.ts.net.","OS":"macOS","Online":false,
              "TailscaleIPs":["100.70.3.4"]},
 "nodekey:c":{"HostName":"sin-ip","DNSName":"sin-ip.tail1.ts.net.","OS":"linux","Online":true,
              "TailscaleIPs":["192.168.1.9"]},
 "nodekey:d":{"HostName":"raro","DNSName":"mal;rm -rf.tail1.ts.net.","OS":"linux","Online":true,
              "TailscaleIPs":["100.80.0.1"]},
 "nodekey:e":{"HostName":"ajeno","DNSName":"ajeno.otra.ts.net.","OS":"macOS","Online":true,
              "ShareeNode":true,"TailscaleIPs":["100.90.0.2"]}
}})";
    }

    QString fakeCli(const QByteArray& answer, int code = 0) {
        const QString path = dir_.filePath(QStringLiteral("tailscale-%1").arg(qHash(answer)));
        QFile f(path);
        if (!f.open(QIODevice::WriteOnly)) return {};
        f.write("#!/bin/sh\n[ \"$1\" = status ] || exit 2\ncat <<'JSON'\n" + answer +
                "\nJSON\nexit " + QByteArray::number(code) + "\n");
        f.close();
        f.setPermissions(f.permissions() | QFileDevice::ExeOwner);
        return path;
    }

private slots:
    void initTestCase() { QVERIFY(dir_.isValid()); }

    void tailscaleRangeIsRecognised() {
        QVERIFY(TailnetPeers::isTailnetAddress(QHostAddress("100.64.0.0")));
        QVERIFY(TailnetPeers::isTailnetAddress(QHostAddress("100.127.255.255")));
        QVERIFY(!TailnetPeers::isTailnetAddress(QHostAddress("100.128.0.1")));
        QVERIFY(!TailnetPeers::isTailnetAddress(QHostAddress("100.63.255.255")));
        QVERIFY(!TailnetPeers::isTailnetAddress(QHostAddress("192.168.1.9")));
        QVERIFY(!TailnetPeers::isTailnetAddress(QHostAddress("fd7a:115c:a1e0::1")));
    }

    void parsesOwnAddressAndOnlinePeers() {
        const auto net = TailnetPeers::parse(statusJson());
        QVERIFY2(net, qPrintable(net ? QString() : net.error()));
        QCOMPARE(net->selfAddress, QHostAddress("100.101.1.2"));
        QCOMPARE(net->selfName, QString("estudio"));
        // Solo los conectados, con IP del rango y nombre válido; nunca uno compartido
        // desde otra red (ShareeNode): a ese no se le manda la clave del estudio.
        QCOMPARE(net->peers.size(), 1);
        QCOMPARE(net->peers.first().name, QString("pc-oficina"));
        QCOMPARE(net->peers.first().address, QHostAddress("100.64.0.7"));
        QCOMPARE(net->peers.first().os, QString("windows"));
    }

    void stoppedOrUnreadableIsAnError() {
        QVERIFY(!TailnetPeers::parse("no es json"));
        QVERIFY(!TailnetPeers::parse(R"({"BackendState":"Stopped","Self":{}})"));
        // Conectado pero sin IP propia del rango: no hay dónde escuchar.
        QVERIFY(!TailnetPeers::parse(R"({"BackendState":"Running","Self":{"TailscaleIPs":[]}})"));
    }

    void refreshesWithTheCli() {
        TETHERSTUDIO_SKIP_WITHOUT_SHELL();
        TailnetPeers peers(fakeCli(statusJson()));
        QSignalSpy done(&peers, &TailnetPeers::updated);
        peers.refresh();
        QTRY_COMPARE_WITH_TIMEOUT(done.count(), 1, 5000);
        QVERIFY(done.first().at(0).toString().isEmpty());
        QCOMPARE(peers.tailnet().selfAddress, QHostAddress("100.101.1.2"));
        QCOMPARE(peers.tailnet().peers.size(), 1);
    }

    void cliFailuresAreReported() {
        TETHERSTUDIO_SKIP_WITHOUT_SHELL();
        TailnetPeers broken(fakeCli("fallo", 1));
        QSignalSpy done(&broken, &TailnetPeers::updated);
        broken.refresh();
        QTRY_COMPARE_WITH_TIMEOUT(done.count(), 1, 5000);
        QVERIFY(!done.first().at(0).toString().isEmpty());
        QVERIFY(broken.tailnet().selfAddress.isNull());

        TailnetPeers missing(dir_.filePath("no-existe"));
        QSignalSpy none(&missing, &TailnetPeers::updated);
        missing.refresh();
        QTRY_COMPARE_WITH_TIMEOUT(none.count(), 1, 3000);
        QVERIFY(!none.first().at(0).toString().isEmpty());
    }
};

QTEST_GUILESS_MAIN(TstTailnetPeers)
#include "tst_tailnet_peers.moc"

#include <QtTest>

#include "core/network/CameraLocator.h"

using namespace tetherstudio;

namespace {

CameraIdentity mac(const char* m) { return {QString::fromLatin1(m), {}}; }

}  // namespace

// Identidad fija de una cámara Wi-Fi (MAC o UDN de UPnP) y en qué IP está ahora.
// Es la pieza que decide la conexión: si se rompe, fallan estas pruebas, no el estudio.
class TstCameraLocator : public QObject {
    Q_OBJECT

private slots:
    void macIsNormalized_data() {
        QTest::addColumn<QString>("raw");
        QTest::addColumn<QString>("expected");
        QTest::newRow("macOS sin ceros") << "a:b:c:d:e:f" << "0a:0b:0c:0d:0e:0f";
        QTest::newRow("Windows con guiones") << "10-A5-D0-12-34-56" << "10:a5:d0:12:34:56";
        QTest::newRow("Linux") << "10:a5:d0:12:34:56" << "10:a5:d0:12:34:56";
        QTest::newRow("ceros no valen") << "00:00:00:00:00:00" << "";
        QTest::newRow("difusión no vale") << "ff:ff:ff:ff:ff:ff" << "";
        QTest::newRow("incompleta") << "10:a5:d0:12" << "";
        QTest::newRow("basura") << "(incomplete)" << "";
    }
    void macIsNormalized() {
        QFETCH(QString, raw);
        QFETCH(QString, expected);
        QCOMPARE(camera_identity::normalizeMac(raw), expected);
    }

    // La tabla de vecinos de cada sistema, tal como la escriben arp e ip.
    void macComesFromTheNeighbourTable_data() {
        QTest::addColumn<QString>("output");
        QTest::addColumn<QString>("ip");
        QTest::addColumn<QString>("expected");
        QTest::newRow("macOS") << "? (192.168.1.128) at 10:a5:d0:1:2:3 on en0 ifscope [ethernet]\n"
                               << "192.168.1.128" << "10:a5:d0:01:02:03";
        QTest::newRow("Windows") << "\nInterfaz: 192.168.1.18 --- 0x5\n  Dirección de Internet     "
                                    "     Dirección física      Tipo\n"
                                    "  192.168.1.128         10-a5-d0-01-02-03     dinámico\n"
                                 << "192.168.1.128" << "10:a5:d0:01:02:03";
        QTest::newRow("Linux") << "192.168.1.128 dev wlan0 lladdr 10:a5:d0:01:02:03 REACHABLE\n"
                               << "192.168.1.128" << "10:a5:d0:01:02:03";
        QTest::newRow("otra IP que empieza igual") << "? (192.168.1.12) at 10:a5:d0:9:9:9 on en0\n"
                                                   << "192.168.1.128" << "";
        QTest::newRow("sin entrada") << "? (192.168.1.128) at (incomplete) on en0\n"
                                     << "192.168.1.128" << "";
    }
    void macComesFromTheNeighbourTable() {
        QFETCH(QString, output);
        QFETCH(QString, ip);
        QFETCH(QString, expected);
        QCOMPARE(camera_identity::macFromNeighbourTable(output, ip), expected);
    }

    void udnComesFromTheUsn() {
        QCOMPARE(camera_identity::udnFromUsn(
                     "uuid:00000000-0005-0010-8000-10a5d0010203::urn:schemas-upnp-org:service:"
                     "DigitalImaging:1"),
                 QString("uuid:00000000-0005-0010-8000-10a5d0010203"));
        QCOMPARE(camera_identity::udnFromUsn("uuid:abc"), QString("uuid:abc"));
        QCOMPARE(camera_identity::udnFromUsn("basura"), QString());
    }

    void sameDeviceByMacOrUdn() {
        const CameraIdentity a{"10:a5:d0:01:02:03", "uuid:a"};
        QVERIFY(a.sameDevice({"10:a5:d0:01:02:03", {}}));
        QVERIFY(a.sameDevice({{}, "uuid:a"}));
        QVERIFY(!a.sameDevice({"10:a5:d0:01:02:04", "uuid:a"}));  // la MAC manda
        QVERIFY(!a.sameDevice({}));
        QVERIFY(!CameraIdentity{}.sameDevice({}));
        QCOMPARE(CameraIdentity::fromText(a.toText()).mac, a.mac);
        QCOMPARE(CameraIdentity::fromText(a.toText()).udn, a.udn);
    }

    // El caso del estudio: el router le da otra IP a la misma cámara.
    void aCameraThatChangedIpIsFollowed() {
        const QVector<CameraLocator::Known> known{{"wifi:192.168.2.31", mac("10:a5:d0:01:02:03")}};
        const QVector<CameraLocator::Seen> seen{{"192.168.1.128", mac("10:a5:d0:01:02:03"), {}}};
        const auto moves = CameraLocator::moves(known, seen);
        QCOMPARE(moves.size(), 1);
        QCOMPARE(moves.first().from, QString("wifi:192.168.2.31"));
        QCOMPARE(moves.first().to, QString("wifi:192.168.1.128"));
    }

    void nothingMovesWhileTheIpIsTheSameOrTheCameraIsOff() {
        const QVector<CameraLocator::Known> known{{"wifi:10.0.0.5", mac("10:a5:d0:01:02:03")},
                                                  {"wifi:10.0.0.6", mac("10:a5:d0:01:02:04")}};
        const QVector<CameraLocator::Seen> seen{{"10.0.0.5", mac("10:a5:d0:01:02:03"), {}}};
        QVERIFY(CameraLocator::moves(known, seen).isEmpty());
    }

    // Dos cámaras que se intercambian las IP se mueven a la vez, sin pisarse.
    void twoCamerasSwapIps() {
        const QVector<CameraLocator::Known> known{{"wifi:10.0.0.5", mac("10:a5:d0:00:00:0a")},
                                                  {"wifi:10.0.0.6", mac("10:a5:d0:00:00:0b")}};
        const QVector<CameraLocator::Seen> seen{{"10.0.0.6", mac("10:a5:d0:00:00:0a"), {}},
                                                {"10.0.0.5", mac("10:a5:d0:00:00:0b"), {}}};
        const auto moves = CameraLocator::moves(known, seen);
        QCOMPARE(moves.size(), 2);
        QSet<QString> pairs;
        for (const auto& m : moves) pairs << m.from + ">" + m.to;
        QVERIFY(pairs.contains("wifi:10.0.0.5>wifi:10.0.0.6"));
        QVERIFY(pairs.contains("wifi:10.0.0.6>wifi:10.0.0.5"));
    }

    // Otra cámara ocupa la IP guardada de una apagada: la apagada queda «buscándose»
    // con su nombre, y vuelve a su sitio cuando aparezca.
    void anotherCameraOnMyIpLeavesMeWaiting() {
        const QVector<CameraLocator::Known> known{{"wifi:10.0.0.5", mac("10:a5:d0:00:00:0a")}};
        const QVector<CameraLocator::Seen> seen{{"10.0.0.5", mac("10:a5:d0:00:00:0b"), {}}};
        const auto moves = CameraLocator::moves(known, seen);
        QCOMPARE(moves.size(), 1);
        QVERIFY(CameraLocator::isWaiting(moves.first().to));
        QCOMPARE(moves.first().to, CameraLocator::waitingSource(mac("10:a5:d0:00:00:0a")));

        const QVector<CameraLocator::Known> later{{moves.first().to, mac("10:a5:d0:00:00:0a")}};
        const QVector<CameraLocator::Seen> back{{"10.0.0.9", mac("10:a5:d0:00:00:0a"), {}}};
        const auto again = CameraLocator::moves(later, back);
        QCOMPARE(again.size(), 1);
        QCOMPARE(again.first().to, QString("wifi:10.0.0.9"));
    }

    // Una cámara guardada sin identidad (de antes de esta versión) no se mueve: no
    // se sabe quién es. Tampoco se toca USB.
    void camerasWithoutIdentityStayPut() {
        const QVector<CameraLocator::Known> known{{"wifi:10.0.0.5", {}}, {"usb", {}}};
        const QVector<CameraLocator::Seen> seen{{"10.0.0.7", mac("10:a5:d0:00:00:0a"), {}}};
        QVERIFY(CameraLocator::moves(known, seen).isEmpty());
    }

    // Si la misma cámara sale en dos IP (la vieja aún no caducó), vale la más reciente.
    void theNewestSightingWins() {
        const QDateTime now = QDateTime::currentDateTimeUtc();
        const QVector<CameraLocator::Known> known{{"wifi:10.0.0.5", mac("10:a5:d0:00:00:0a")}};
        const QVector<CameraLocator::Seen> seen{
            {"10.0.0.5", mac("10:a5:d0:00:00:0a"), now.addSecs(-15)},
            {"10.0.0.8", mac("10:a5:d0:00:00:0a"), now}};
        const auto moves = CameraLocator::moves(known, seen);
        QCOMPARE(moves.size(), 1);
        QCOMPARE(moves.first().to, QString("wifi:10.0.0.8"));
    }

    void waitingSourcesAreNeverAnAddress() {
        QVERIFY(CameraLocator::isWaiting(CameraLocator::waitingSource({{}, "uuid:x"})));
        QVERIFY(!CameraLocator::isWaiting("wifi:10.0.0.5"));
        QVERIFY(!CameraLocator::isWaiting("usb"));
        QVERIFY(CameraLocator::waitingSource({}).isEmpty());
    }
};

QTEST_GUILESS_MAIN(TstCameraLocator)
#include "tst_camera_locator.moc"

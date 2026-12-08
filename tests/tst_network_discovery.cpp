#include <QtTest>

#include "core/network/NetworkDiscovery.h"

using namespace tetherstudio;

// Respuestas grabadas de la red del estudio (F5): la a7C y una tele.
static const QByteArray kA7c =
    "HTTP/1.1 200 OK\r\nCACHE-CONTROL: max-age=1800\r\nEXT:\r\n"
    "LOCATION: http://192.168.2.31:64321/DmsRmtDesc.xml\r\n"
    "SERVER: UPnP/1.0 SonyImagingDevice/1.0\r\n"
    "ST: urn:schemas-sony-com:service:DigitalImaging:1\r\n"
    "USN: "
    "uuid:00000000-0000-0010-8000-dcfe23108e9::urn:schemas-sony-com:service:DigitalImaging:"
    "1\r\n\r\n";
static const QByteArray kTv =
    "NOTIFY * HTTP/1.1\r\nHOST: 239.255.255.250:1900\r\nNT: "
    "urn:schemas-upnp-org:device:MediaRenderer:1\r\n"
    "SERVER: Platform 1.0 His/1.0 UPnP/1.0 DLNADOC/1.50\r\nLOCATION: "
    "http://192.168.2.122:8080/d.xml\r\n\r\n";
static const QByteArray kDescription =
    "<?xml "
    "version=\"1.0\"?><root><device><deviceType>urn:schemas-upnp-org:device:Basic:1</deviceType>"
    "<friendlyName>ILCE-7C</friendlyName><manufacturer>Sony Corporation</manufacturer>"
    "<modelName>SonyImagingDevice</modelName></device></root>";

class TstNetworkDiscovery : public QObject {
    Q_OBJECT

private slots:
    void parsesSsdpHeaders() {
        const auto a = NetworkDiscovery::parseSsdp(kA7c);
        QCOMPARE(a.server, QString("UPnP/1.0 SonyImagingDevice/1.0"));
        QCOMPARE(a.location, QString("http://192.168.2.31:64321/DmsRmtDesc.xml"));
        QVERIFY(a.searchTarget.contains("DigitalImaging"));
        QCOMPARE(NetworkDiscovery::parseSsdp(kTv).searchTarget,
                 QString("urn:schemas-upnp-org:device:MediaRenderer:1"));
        QVERIFY(NetworkDiscovery::parseSsdp("basura sin cabeceras").server.isEmpty());
    }

    void onlyCamerasAreListed() {
        QVERIFY(NetworkDiscovery::looksLikeCamera(NetworkDiscovery::parseSsdp(kA7c)));
        QVERIFY(!NetworkDiscovery::looksLikeCamera(NetworkDiscovery::parseSsdp(kTv)));
        // Otro anuncio de la misma cámara (rootdevice) también la delata por su SERVER.
        QVERIFY(NetworkDiscovery::looksLikeCamera({QStringLiteral("UPnP/1.0 SonyImagingDevice/1.0"),
                                                   QStringLiteral("upnp:rootdevice"),
                                                   {},
                                                   {}}));
    }

    void parsesTheUpnpDescription() {
        const auto d = NetworkDiscovery::parseDescription(kDescription);
        QCOMPARE(d.friendlyName, QString("ILCE-7C"));
        QCOMPARE(d.manufacturer, QString("Sony Corporation"));
        QCOMPARE(d.modelName, QString("SonyImagingDevice"));
        const auto odd = NetworkDiscovery::parseDescription(
            "<friendlyName>D&#39;carlos &amp; co</friendlyName>");
        QCOMPARE(odd.friendlyName, QString("D'carlos & co"));
        QVERIFY(
            NetworkDiscovery::parseDescription("<friendlyName>sin cerrar").friendlyName.isEmpty());
    }

    // La identidad fija de la cámara: el UDN del anuncio o de la descripción, y la
    // MAC que da el sistema. Con ella se la reconoce aunque el router cambie su IP.
    void keepsTheCameraIdentity() {
        const QString udn = "uuid:00000000-0000-0010-8000-dcfe23108e9";
        QCOMPARE(NetworkDiscovery::parseSsdp(kA7c).usn.section("::", 0, 0), udn);
        QCOMPARE(NetworkDiscovery::parseDescription(
                     QByteArray(kDescription).replace("</device>", "<UDN>uuid:x-1</UDN></device>"))
                     .udn,
                 QString("uuid:x-1"));
        NetworkDiscovery d;
        QSignalSpy changed(&d, &NetworkDiscovery::camerasChanged);
        d.ingest("192.168.2.31", NetworkDiscovery::parseSsdp(kA7c),
                 QDateTime::currentDateTimeUtc());
        QCOMPARE(d.cameras().first().udn, udn);
        d.setMac("192.168.2.31", "DC-FE-23-10-8E-09");
        QCOMPARE(d.cameras().first().mac, QString("dc:fe:23:10:8e:09"));
        d.setMac("192.168.2.31", "basura");         // no borra la buena
        d.setMac("10.0.0.1", "dc:fe:23:10:8e:09");  // ni inventa cámaras
        QCOMPARE(d.cameras().size(), 1);
        QCOMPARE(d.cameras().first().mac, QString("dc:fe:23:10:8e:09"));
        QCOMPARE(changed.count(), 2);  // aparece y sabe su MAC
    }

    void listUpdatesNamesAndForgetsSilentCameras() {
        NetworkDiscovery d;
        QSignalSpy changed(&d, &NetworkDiscovery::camerasChanged);
        const QDateTime t0 = QDateTime::currentDateTimeUtc();
        // Sin LOCATION para no salir a la red en la prueba.
        NetworkDiscovery::Announcement cam = NetworkDiscovery::parseSsdp(kA7c);
        cam.location.clear();
        d.ingest("192.168.2.31", cam, t0);
        d.ingest("192.168.2.122", NetworkDiscovery::parseSsdp(kTv), t0);
        QCOMPARE(d.cameras().size(), 1);
        QCOMPARE(d.cameras().first().name, QString("Cámara en 192.168.2.31"));
        QCOMPARE(changed.count(), 1);

        d.describe("192.168.2.31", NetworkDiscovery::parseDescription(kDescription));
        QCOMPARE(d.cameras().first().name, QString("ILCE-7C"));
        QCOMPARE(d.cameras().first().manufacturer, QString("Sony Corporation"));
        d.describe("10.0.0.1", NetworkDiscovery::parseDescription(kDescription));  // desconocida
        QCOMPARE(changed.count(), 2);

        d.ingest("192.168.2.31", cam, t0.addSecs(10));  // sigue viva
        d.expire(t0.addSecs(25));
        QCOMPARE(d.cameras().size(), 1);
        d.expire(t0.addSecs(31));
        QVERIFY(d.cameras().isEmpty());
        QCOMPARE(changed.count(), 3);
    }

    void startAndStopAreSafe() {
        NetworkDiscovery d;
        d.start();
        QVERIFY(d.running());
        d.start();
        d.stop();
        d.stop();
        QVERIFY(!d.running());
    }
};

QTEST_GUILESS_MAIN(TstNetworkDiscovery)
#include "tst_network_discovery.moc"

#include <QtTest>

#include "core/camera/CameraHub.h"
#include "core/camera/MockBackend.h"

using namespace tetherstudio;

Q_DECLARE_METATYPE(tetherstudio::CameraState)

// Varias cámaras a la vez (PLAN-MULTICAMARA, M1): todas guardan en la misma sesión,
// con 1 por USB y 3 por Wi-Fi como mucho. Cada cámara simulada usa su propio prefijo,
// como se configura en el menú de cada Sony (AAA, BBB…).
class TstCameraHub : public QObject {
    Q_OBJECT

    /// «mock:AAA:3» → cámara simulada que entrega AAA0001.JPG…AAA0003.JPG. Cualquier
    /// otro origen (usb, wifi:…) es una cámara simulada sin fotos.
    static CameraHub::Factory factory() {
        return [](const QString& source) {
            auto mock = std::make_unique<MockBackend>();
            const QStringList parts = source.split(QLatin1Char(':'));
            QVector<MockBackend::Step> steps;
            if (parts.size() == 3 && parts.at(0) == QLatin1String("mock"))
                for (int i = 1; i <= parts.at(2).toInt(); ++i)
                    steps << MockBackend::Step::photo(QStringLiteral("%1%2.JPG")
                                                          .arg(parts.at(1))
                                                          .arg(i, 4, 10, QLatin1Char('0')));
            mock->script(steps);
            return mock;
        };
    }

private slots:
    void initTestCase() { qRegisterMetaType<CameraState>(); }

    void kindsComeFromTheSource() {
        QCOMPARE(CameraHub::kindOf("usb"), CameraHub::Kind::Usb);
        QCOMPARE(CameraHub::kindOf("wifi:192.168.2.31"), CameraHub::Kind::Wifi);
        QCOMPARE(CameraHub::kindOf("mock"), CameraHub::Kind::Other);
        QCOMPARE(CameraHub::kindOf("folder:/fotos"), CameraHub::Kind::Other);
    }

    void threeCamerasSaveIntoTheSameSession() {
        QTemporaryDir dir;
        CameraHub hub(factory());
        hub.setDestination(dir.path());
        QSignalSpy saved(&hub, &CameraHub::photoSaved);
        QVERIFY(hub.connectCamera("mock:AAA:3"));
        QVERIFY(hub.connectCamera("mock:BBB:2"));
        QVERIFY(hub.connectCamera("mock:CCC:4"));
        QCOMPARE(hub.sources().size(), 3);
        QTRY_COMPARE_WITH_TIMEOUT(saved.count(), 9, 5000);
        // Cada foto llega con la cámara que la sacó.
        QSet<QString> fromB;
        for (const auto& args : std::as_const(saved))
            if (args.at(0).toString() == QLatin1String("mock:BBB:2"))
                fromB << QFileInfo(args.at(1).toString()).fileName();
        QCOMPARE(fromB, (QSet<QString>{"BBB0001.JPG", "BBB0002.JPG"}));
        QCOMPARE(QDir(dir.path()).entryList({"*.JPG"}, QDir::Files).size(), 9);
        hub.stopAll();
    }

    void changingTheSessionMovesEveryCamera() {
        QTemporaryDir first;
        QTemporaryDir second;
        CameraHub hub(factory());
        hub.setDestination(first.path());
        QVERIFY(hub.connectCamera("wifi:10.0.0.1"));
        QVERIFY(hub.connectCamera("wifi:10.0.0.2"));
        hub.setDestination(second.path());
        // Una cámara nueva también recibe el destino actual.
        QSignalSpy saved(&hub, &CameraHub::photoSaved);
        QVERIFY(hub.connectCamera("mock:AAA:1"));
        QTRY_COMPARE_WITH_TIMEOUT(saved.count(), 1, 5000);
        QVERIFY(QFileInfo::exists(second.filePath("AAA0001.JPG")));
        hub.stopAll();
    }

    void limitsAreOneUsbAndThreeWifi() {
        CameraHub hub(factory());
        QVERIFY(hub.connectCamera("usb"));
        const Status secondUsb = hub.connectCamera("usb");
        QVERIFY(!secondUsb);
        QVERIFY(hub.connectCamera("wifi:10.0.0.1"));
        QVERIFY(!hub.connectCamera("wifi:10.0.0.1"));  // la misma cámara, dos veces no
        QVERIFY(hub.connectCamera("wifi:10.0.0.2"));
        QVERIFY(hub.connectCamera("wifi:10.0.0.3"));
        const Status fourthWifi = hub.connectCamera("wifi:10.0.0.4");
        QVERIFY(!fourthWifi);
        QVERIFY(fourthWifi.error().contains("3"));  // el mensaje dice el límite
        QCOMPARE(hub.sources().size(), CameraHub::kMaxCameras);
        QVERIFY(!hub.connectCamera("mock:AAA:1"));  // ya hay 4: no caben más
        hub.stopAll();
    }

    void releasingKeepsItsPhotosAndFreesTheSlot() {
        QTemporaryDir dir;
        CameraHub hub(factory());
        hub.setDestination(dir.path());
        QSignalSpy saved(&hub, &CameraHub::photoSaved);
        QSignalSpy released(&hub, &CameraHub::released);
        QVERIFY(hub.connectCamera("mock:AAA:2"));
        QTRY_COMPARE_WITH_TIMEOUT(saved.count(), 2, 5000);
        QVERIFY(hub.connectCamera("usb"));
        hub.release("usb");
        QVERIFY(!hub.sources().contains("usb"));
        QVERIFY(hub.isReleasing());
        QTRY_COMPARE_WITH_TIMEOUT(released.count(), 1, 5000);
        QCOMPARE(released.at(0).at(0).toString(), QString("usb"));
        QVERIFY(!hub.isReleasing());
        // El hueco de USB queda libre.
        QVERIFY(hub.connectCamera("usb"));
        QCOMPARE(hub.state("mock:AAA:2"), CameraState::Connected);
        QCOMPARE(hub.state("no-existe"), CameraState::Disconnected);
        hub.stopAll();
    }

    void sameSourceWaitsUntilItsOldConnectionIsFree() {
        // Al soltar y volver a conectar la misma cámara, la nueva espera a la vieja:
        // por USB, dos conexiones a la vez se pisan.
        CameraHub hub(factory());
        QSignalSpy released(&hub, &CameraHub::released);
        QVERIFY(hub.connectCamera("usb"));
        hub.release("usb");
        QVERIFY(hub.connectCamera("usb"));
        QCOMPARE(hub.sources(), QStringList{"usb"});
        QTRY_COMPARE_WITH_TIMEOUT(released.count(), 1, 5000);
        QTRY_COMPARE_WITH_TIMEOUT(hub.state("usb"), CameraState::Connected, 5000);
        hub.stopAll();
    }

    void releaseAllReportsWhenEverythingIsFree() {
        CameraHub hub(factory());
        QSignalSpy allReleased(&hub, &CameraHub::allReleased);
        QVERIFY(hub.connectCamera("usb"));
        QVERIFY(hub.connectCamera("wifi:10.0.0.1"));
        hub.releaseAll();
        QVERIFY(hub.sources().isEmpty());
        QTRY_COMPARE_WITH_TIMEOUT(allReleased.count(), 1, 5000);
        hub.releaseAll();  // sin cámaras: avisa igual, en diferido
        QTRY_COMPARE_WITH_TIMEOUT(allReleased.count(), 2, 5000);
    }
};

QTEST_GUILESS_MAIN(TstCameraHub)
#include "tst_camera_hub.moc"

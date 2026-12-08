#include <QtTest>

#include "core/camera/GphotoBackend.h"

using namespace tetherstudio;

// Pruebas sin cámara: nombres, errores sin abrir y modelos inexistentes. Lo que
// necesita hardware se valida con tetherstudio-demo --source usb (ver docs/f1).
class TstGphotoBackend : public QObject {
    Q_OBJECT

private slots:
    void normalizeName_data() {
        QTest::addColumn<QString>("in");
        QTest::addColumn<QString>("out");
        QTest::newRow("sony capture") << "capt_DSC09110.JPG" << "DSC09110.JPG";
        QTest::newRow("plain") << "DSC09110.JPG" << "DSC09110.JPG";
        QTest::newRow("only prefix") << "capt_" << "capt_";
        QTest::newRow("prefix inside") << "a_capt_b.JPG" << "a_capt_b.JPG";
    }
    void normalizeName() {
        QFETCH(QString, in);
        QFETCH(QString, out);
        QCOMPARE(GphotoBackend::normalizeName(in), out);
    }

    // Como la app al arrancar: en el ZIP de pruebas de Windows los controladores
    // van en libgphoto2\ junto al .exe; en la Mac se usan los del sistema.
    void initTestCase() {
        GphotoBackend::useBundledDrivers(QCoreApplication::applicationDirPath());
    }

    void detectDoesNotFailWithoutCamera() {
        GphotoBackend backend;
        QVERIFY(backend.detect().has_value());
        QVERIFY(!backend.isOpen());
        QVERIFY(backend.supportsCapture());
        QCOMPARE(backend.name(), QString("USB"));
    }

    void driversAreFoundAndBundledLookupIsHarmless() {
        // Con los controladores del sistema, libgphoto2 conoce miles de modelos.
        QVERIFY(GphotoBackend::driverSummary().contains(" modelos"));
        QVERIFY(!GphotoBackend::driverSummary().startsWith("0 modelos"));
        // Sin carpeta de controladores junto al ejecutable no cambia nada.
        const QByteArray camlibs = qgetenv("CAMLIBS");
        QTemporaryDir dir;
        QVERIFY(GphotoBackend::useBundledDrivers(dir.path()).isEmpty());
        QCOMPARE(qgetenv("CAMLIBS"), camlibs);
    }

    void wifiTargetUsesPtpIp() {
        const CameraInfo t = GphotoBackend::wifiTarget("192.168.2.31");
        QCOMPARE(t.model, QString("PTP/IP Camera"));
        QCOMPARE(t.port, QString("ptpip:192.168.2.31"));
        GphotoBackend wifi(t);
        QCOMPARE(wifi.name(), QString("Wi-Fi"));
        // Una IP de documentación (RFC 5737) que no existe: falla sin colgarse.
        GphotoBackend nowhere(GphotoBackend::wifiTarget("192.0.2.1"));
        QVERIFY(!nowhere.open().has_value());
        QVERIFY(!nowhere.isOpen());
    }

    void operationsBeforeOpenFail() {
        GphotoBackend backend;
        const auto polled = backend.poll(0);
        QVERIFY(!polled.has_value());
        QCOMPARE(int(polled.error().kind), int(CameraError::Kind::NoCamera));
        const auto shot = backend.capture();
        QVERIFY(!shot.has_value());
        backend.close();  // cerrar sin abrir no hace nada
        QVERIFY(!backend.isOpen());
    }

    void openUnknownModelFails() {
        GphotoBackend backend;
        const auto r = backend.open({"Cámara que no existe 9000", "usb:999,999"});
        QVERIFY(!r.has_value());
        QVERIFY(!backend.isOpen());
    }

    void openKnownModelOnMissingPortFails() {
        GphotoBackend backend;
        const auto r = backend.open({"Sony ILCE-7C (Control)", "usb:999,999"});
        QVERIFY(!r.has_value());
        QVERIFY(!backend.isOpen());
    }

    void bundledDriversNextToTheWindowsExecutableAreUsed() {
        // Windows: libgphoto2/camlibs y libgphoto2/iolibs junto al .exe.
        QTemporaryDir exeDir;
        QVERIFY(QDir(exeDir.path()).mkpath("libgphoto2/camlibs"));
        QVERIFY(QDir(exeDir.path()).mkpath("libgphoto2/iolibs"));
        // En Windows initTestCase ya fijó los controladores junto al .exe: se guardan
        // y se quitan para probar desde cero, y al final se dejan como estaban.
        const QByteArray previousCamlibs = qgetenv("CAMLIBS");
        const QByteArray previousIolibs = qgetenv("IOLIBS");
        const auto restore = [&] {
            qunsetenv("CAMLIBS");
            qunsetenv("IOLIBS");
            if (!previousCamlibs.isEmpty()) qputenv("CAMLIBS", previousCamlibs);
            if (!previousIolibs.isEmpty()) qputenv("IOLIBS", previousIolibs);
        };
        qunsetenv("CAMLIBS");
        qunsetenv("IOLIBS");
        const QString root = GphotoBackend::useBundledDrivers(exeDir.path());
        const QString expected = QDir(exeDir.filePath("libgphoto2")).canonicalPath();
        const QString camlibs = qEnvironmentVariable("CAMLIBS");
        const QString iolibs = qEnvironmentVariable("IOLIBS");
        // Se restaura antes de comprobar: las demás pruebas usan los controladores de antes.
        restore();
        QCOMPARE(root, expected);
        QCOMPARE(camlibs, expected + "/camlibs");
        QCOMPARE(iolibs, expected + "/iolibs");
    }

    void bundledTranslationsInsideTheMacAppAreUsed() {
        // macOS: Contents/MacOS/TetherStudio y Contents/Resources/locale/<idioma>/LC_MESSAGES.
        QTemporaryDir contents;
        QVERIFY(QDir(contents.path()).mkpath("MacOS"));
        QVERIFY(QDir(contents.path()).mkpath("Resources/locale/es/LC_MESSAGES"));
        QFile mo(contents.filePath("Resources/locale/es/LC_MESSAGES/libgphoto2-6.mo"));
        QVERIFY(mo.open(QIODevice::WriteOnly));
        mo.close();

        const QString used = GphotoBackend::useBundledTranslations(contents.filePath("MacOS"));

        QCOMPARE(used, QDir(contents.filePath("Resources/locale")).canonicalPath());
    }

    void withoutBundledTranslationsTheSystemOnesStay() {
        QTemporaryDir exeDir;
        QVERIFY(QDir(exeDir.path()).mkpath("locale/es/LC_MESSAGES"));  // sin libgphoto2-6.mo

        QVERIFY(GphotoBackend::useBundledTranslations(exeDir.path()).isEmpty());
    }
};

QTEST_GUILESS_MAIN(TstGphotoBackend)
#include "tst_gphoto_backend.moc"

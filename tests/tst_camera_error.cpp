#include <QtTest>

#include "core/camera/CameraError.h"

using namespace tetherstudio;

// Códigos públicos de gphoto2-result.h / gphoto2-port-result.h.
constexpr int kGpOk = 0;
constexpr int kGpError = -1;
constexpr int kGpNotSupported = -6;
constexpr int kGpIo = -7;
constexpr int kGpTimeout = -10;
constexpr int kGpUsbFind = -52;
constexpr int kGpUsbClaim = -53;
constexpr int kGpIoLock = -60;
constexpr int kGpModelNotFound = -105;
constexpr int kGpCameraBusy = -110;

class TstCameraError : public QObject {
    Q_OBJECT

private slots:
    void classify_data() {
        QTest::addColumn<int>("code");
        QTest::addColumn<int>("kind");
        QTest::newRow("generic") << kGpError << int(CameraError::Kind::Unknown);
        QTest::newRow("not supported") << kGpNotSupported << int(CameraError::Kind::NotSupported);
        QTest::newRow("io") << kGpIo << int(CameraError::Kind::Io);
        QTest::newRow("timeout") << kGpTimeout << int(CameraError::Kind::Timeout);
        QTest::newRow("usb find") << kGpUsbFind << int(CameraError::Kind::Disconnected);
        QTest::newRow("usb claim") << kGpUsbClaim << int(CameraError::Kind::Claimed);
        QTest::newRow("lock") << kGpIoLock << int(CameraError::Kind::Claimed);
        QTest::newRow("no model") << kGpModelNotFound << int(CameraError::Kind::NoCamera);
        QTest::newRow("busy") << kGpCameraBusy << int(CameraError::Kind::Busy);
    }
    void classify() {
        QFETCH(int, code);
        QFETCH(int, kind);
        const CameraError e = CameraError::fromGphoto(code, "init");
        QCOMPARE(int(e.kind), kind);
        QCOMPARE(e.code, code);
        QVERIFY(e.message.contains("init"));
        QVERIFY(!e.hint.isEmpty() || e.kind == CameraError::Kind::Unknown);
    }

    void successIsNotAnError() { QVERIFY(!CameraError::isError(kGpOk)); }

    void fatalKindsRequireReconnect() {
        QVERIFY(CameraError::fromGphoto(kGpUsbFind, "x").needsReconnect());
        QVERIFY(CameraError::fromGphoto(kGpModelNotFound, "x").needsReconnect());
        QVERIFY(!CameraError::fromGphoto(kGpCameraBusy, "x").needsReconnect());
        QVERIFY(!CameraError::fromGphoto(kGpIo, "x").needsReconnect());
    }

    void wifiConnectFailureIsExplainedWithoutJargon() {
        const CameraError e = CameraError::forConnect(kGpIo, true);
        QCOMPARE(e.code, kGpIo);
        QVERIFY(e.message.contains("Wi-Fi"));
        QVERIFY(!e.message.contains("-7"));
        QVERIFY(!e.hint.contains("enfocar"));
    }

    void usbConnectFailureKeepsTheUsefulHints() {
        const CameraError claimed = CameraError::forConnect(kGpUsbClaim, false);
        QCOMPARE(int(claimed.kind), int(CameraError::Kind::Claimed));
        QCOMPARE(claimed.hint, CameraError::fromGphoto(kGpUsbClaim, "x").hint);
        QCOMPARE(int(CameraError::forConnect(kGpModelNotFound, false).kind),
                 int(CameraError::Kind::NoCamera));
        QVERIFY(!CameraError::forConnect(kGpIo, false).hint.contains("enfocar"));
    }

    void textMentionsGphotoDescription() {
        const CameraError e = CameraError::fromGphoto(kGpTimeout, "capturar");
        QVERIFY(e.toString().contains("capturar"));
        QVERIFY(e.toString().contains("-10"));
    }
};

QTEST_GUILESS_MAIN(TstCameraError)
#include "tst_camera_error.moc"

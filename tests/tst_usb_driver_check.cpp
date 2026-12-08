#include <QtTest>

#include "core/camera/UsbDriverCheck.h"

using namespace tetherstudio;

// Guía de USB en Windows: una Sony conectada sin WinUSB necesita Zadig.
class TstUsbDriverCheck : public QObject {
    Q_OBJECT

private slots:
    void emptyListNeedsNothing() { QVERIFY(!needsWinUsb({})); }

    void sonyWithMtpDriverNeedsWinUsb() {
        const QVector<UsbDevice> devices{{"054C", "0D9F", "ILCE-7C", "WUDFWpdMtp"}};
        QVERIFY(needsWinUsb(devices));
    }

    void sonyAlreadyOnWinUsbIsFine() {
        const QVector<UsbDevice> devices{{"054C", "0D9F", "ILCE-7C", "WinUSB"}};
        QVERIFY(!needsWinUsb(devices));
    }

    // Windows escribe el nombre del servicio y el VID con mayúsculas variables.
    void comparisonIgnoresCase() {
        QVERIFY(!needsWinUsb({{"054c", "0d9f", "ILCE-7C", "winusb"}}));
        QVERIFY(needsWinUsb({{"054c", "0d9f", "ILCE-7C", "usbccgp"}}));
    }

    // Una Sony sin controlador instalado (servicio vacío) también lo necesita.
    void sonyWithoutDriverNeedsWinUsb() { QVERIFY(needsWinUsb({{"054C", "0D9F", "ILCE-7C", {}}})); }

    void otherVendorsAreIgnored() {
        const QVector<UsbDevice> devices{{"046D", "C52B", "Receptor", "HidUsb"},
                                         {"04A9", "32D2", "Canon", "WUDFWpdMtp"}};
        QVERIFY(!needsWinUsb(devices));
    }

    // Con dos Sony, basta con que una no tenga WinUSB.
    void anySonyWithoutWinUsbCounts() {
        const QVector<UsbDevice> devices{{"054C", "0D9F", "Cámara A", "WinUSB"},
                                         {"054C", "0D9F", "Cámara B", "WUDFWpdMtp"}};
        QVERIFY(needsWinUsb(devices));
    }

#ifndef Q_OS_WIN
    void listIsEmptyOutsideWindows() { QVERIFY(listUsbDevices().isEmpty()); }
#endif
};

QTEST_GUILESS_MAIN(TstUsbDriverCheck)
#include "tst_usb_driver_check.moc"

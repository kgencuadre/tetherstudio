#pragma once

#include <QString>
#include <QVector>

namespace tetherstudio {

/// Un aparato USB conectado, tal como lo ve Windows.
struct UsbDevice {
    QString vendorId;   ///< VID en hexadecimal, p. ej. «054C» (Sony)
    QString productId;  ///< PID en hexadecimal
    QString name;       ///< nombre para mostrar
    QString service;    ///< controlador en uso, p. ej. «WinUSB»; vacío si ninguno
};

/// true si hay alguna Sony conectada que no usa WinUSB: libgphoto2 no la verá en
/// Windows hasta cambiar su controlador con Zadig (ver COMO-INSTALAR-USB.txt).
bool needsWinUsb(const QVector<UsbDevice>& devices);

/// Aparatos USB presentes (SetupAPI). Solo en Windows; en otros sistemas, vacío.
QVector<UsbDevice> listUsbDevices();

}  // namespace tetherstudio

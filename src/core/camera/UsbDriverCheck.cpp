#include "core/camera/UsbDriverCheck.h"

#include <algorithm>
#include <optional>

#if defined(Q_OS_WIN)
#include <QRegularExpression>

// clang-format off
#include <windows.h>
#include <setupapi.h>
// clang-format on
#endif

namespace tetherstudio {

namespace {

const QString kSonyVendorId = QStringLiteral("054C");
const QString kWinUsbService = QStringLiteral("WinUSB");

bool isSonyWithoutWinUsb(const UsbDevice& device) {
    return device.vendorId.compare(kSonyVendorId, Qt::CaseInsensitive) == 0 &&
           device.service.compare(kWinUsbService, Qt::CaseInsensitive) != 0;
}

#if defined(Q_OS_WIN)
// Una propiedad de texto del aparato; vacío si no la tiene. En REG_MULTI_SZ, la primera.
QString deviceProperty(HDEVINFO set, SP_DEVINFO_DATA* info, DWORD property) {
    wchar_t buffer[512] = {};
    if (!SetupDiGetDeviceRegistryPropertyW(set, info, property, nullptr,
                                           reinterpret_cast<BYTE*>(buffer),
                                           sizeof(buffer) - sizeof(wchar_t), nullptr)) {
        return {};
    }
    return QString::fromWCharArray(buffer);
}

// «USB\VID_054C&PID_0D9F&REV_0100» → VID y PID; nullopt si no tiene esa forma.
std::optional<UsbDevice> parseHardwareId(const QString& hardwareId) {
    static const QRegularExpression pattern(QStringLiteral("VID_([0-9A-F]{4})&PID_([0-9A-F]{4})"),
                                            QRegularExpression::CaseInsensitiveOption);
    const auto match = pattern.match(hardwareId);
    if (!match.hasMatch()) {
        return std::nullopt;
    }
    return UsbDevice{match.captured(1).toUpper(), match.captured(2).toUpper(), {}, {}};
}
#endif

}  // namespace

bool needsWinUsb(const QVector<UsbDevice>& devices) {
    return std::any_of(devices.cbegin(), devices.cend(), isSonyWithoutWinUsb);
}

QVector<UsbDevice> listUsbDevices() {
    QVector<UsbDevice> devices;
#if defined(Q_OS_WIN)
    HDEVINFO set = SetupDiGetClassDevsW(nullptr, L"USB", nullptr, DIGCF_PRESENT | DIGCF_ALLCLASSES);
    if (set == INVALID_HANDLE_VALUE) {
        return devices;
    }
    SP_DEVINFO_DATA info{};
    info.cbSize = sizeof(info);
    for (DWORD index = 0; SetupDiEnumDeviceInfo(set, index, &info); ++index) {
        const auto parsed = parseHardwareId(deviceProperty(set, &info, SPDRP_HARDWAREID));
        if (!parsed) {
            continue;
        }
        QString name = deviceProperty(set, &info, SPDRP_FRIENDLYNAME);
        if (name.isEmpty()) {
            name = deviceProperty(set, &info, SPDRP_DEVICEDESC);
        }
        devices.append(
            {parsed->vendorId, parsed->productId, name, deviceProperty(set, &info, SPDRP_SERVICE)});
    }
    SetupDiDestroyDeviceInfoList(set);
#endif
    return devices;
}

}  // namespace tetherstudio

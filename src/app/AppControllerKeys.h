#pragma once

#include <QString>

// Claves de QSettings y tiempos que usa AppController. Header interno: solo para src/app.
namespace tetherstudio::appkeys {

inline constexpr int kSaveDelayMs = 300;      // agrupa ráfagas de estrellas y selecciones
inline constexpr int kMockIntervalMs = 4000;  // fuente de demostración: una foto cada 4 s
inline constexpr int kSaveRetryMs = 2000;     // reintento si el disco falla al guardar

inline const QString kKeySource = QStringLiteral("camera/source");
inline const QString kKeyDemo = QStringLiteral("camera/demo");
inline const QString kKeyWifiName = QStringLiteral("camera/wifiName");
inline const QString kKeyTitle = QStringLiteral("studio/title");
inline const QString kKeyRoot = QStringLiteral("sessions/root");
inline const QString kKeyPinned = QStringLiteral("sessions/pinned");
inline const QString kKeyReduceMotion = QStringLiteral("ui/reduceMotion");
inline const QString kKeyFollow = QStringLiteral("gallery/followLatest");
inline const QString kKeyShowAllProfiles = QStringLiteral("sessions/showAllProfiles");
inline const QString kKeyAutoConnect = QStringLiteral("camera/autoConnect");
inline const QString kKeyConnecting = QStringLiteral("camera/connectingAtExit");
inline const QString kKeyExportDir = QStringLiteral("export/lastDir");
inline const QString kKeyRotateMosaic = QStringLiteral("studio/rotateMosaic");

}  // namespace tetherstudio::appkeys

#include "app/Migration.h"

#include <QDir>
#include <QFileInfo>
#include <QStringList>

namespace tetherstudio::Migration {

namespace {
const QString kKeyRoot = QStringLiteral("sessions/root");
const QString kKeyPinned = QStringLiteral("sessions/pinned");
const QString kKeyDone = QStringLiteral("migration/fromTetherOpen");
}  // namespace

QString fromTetherOpen(QSettings& legacy, QSettings& current, const QString& picturesDir) {
    if (current.value(kKeyDone).toBool()) return {};
    QStringList notes;

    // En macOS, allKeys() incluye claves globales del sistema: solo cuentan las propias.
    legacy.setFallbacksEnabled(false);
    current.setFallbacksEnabled(false);
    if (current.allKeys().isEmpty() && !legacy.allKeys().isEmpty()) {
        for (const QString& key : legacy.allKeys()) current.setValue(key, legacy.value(key));
        notes << QStringLiteral("ajustes copiados de TetherOpen");
    }

    const QString oldRoot = QDir(picturesDir).filePath(QStringLiteral("TetherOpen"));
    const QString newRoot = QDir(picturesDir).filePath(QStringLiteral("TetherStudio"));
    const QString configured = current.value(kKeyRoot).toString();
    const bool usesDefault = configured.isEmpty() || QDir::cleanPath(configured) == oldRoot;
    if (usesDefault && QFileInfo(oldRoot).isDir() && !QFileInfo::exists(newRoot)) {
        if (QDir().rename(oldRoot, newRoot)) {
            notes << QStringLiteral("sesiones movidas a %1").arg(newRoot);
            if (!configured.isEmpty()) current.setValue(kKeyRoot, newRoot);
            QStringList pinned;
            for (const QString& p : current.value(kKeyPinned).toStringList())
                pinned << (p.startsWith(oldRoot + QLatin1Char('/'))
                               ? newRoot + p.mid(oldRoot.size())
                               : p);
            if (!pinned.isEmpty()) current.setValue(kKeyPinned, pinned);
        } else {
            // No se puede renombrar (otro disco, permisos): se sigue usando la vieja.
            current.setValue(kKeyRoot, oldRoot);
            notes << QStringLiteral("las sesiones siguen en %1").arg(oldRoot);
        }
    }

    current.setValue(kKeyDone, true);
    return notes.join(QStringLiteral("; "));
}

QStringList olderSessionRoots(const QString& picturesDir) {
    const QDir pictures(picturesDir);
    return {pictures.filePath(QStringLiteral("TetherSession")),
            pictures.filePath(QStringLiteral("TetherOpen"))};
}

}  // namespace tetherstudio::Migration

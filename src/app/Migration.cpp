#include "app/Migration.h"

#include <QDir>
#include <QFileInfo>
#include <QStringList>

namespace tetherstudio::Migration {

namespace {
const QString kKeyRoot = QStringLiteral("sessions/root");
const QString kKeyPinned = QStringLiteral("sessions/pinned");
const QString kKeyDone = QStringLiteral("migration/fromTetherOpen");
const QString kKeyDoneReveluz = QStringLiteral("migration/toReveluzCapture");

/// Si las sesiones estaban en la carpeta por defecto anterior (`oldRoot`) y la nueva
/// no existe, renombra la carpeta (mismo disco, nada se copia ni se borra) y corrige
/// las rutas fijadas. Una carpeta elegida por el usuario nunca se toca.
QString moveDefaultRoot(QSettings& current, const QString& oldRoot, const QString& newRoot) {
    const QString configured = current.value(kKeyRoot).toString();
    const bool usesDefault = configured.isEmpty() || QDir::cleanPath(configured) == oldRoot;
    if (!usesDefault || !QFileInfo(oldRoot).isDir() || QFileInfo::exists(newRoot)) return {};
    if (!QDir().rename(oldRoot, newRoot)) {
        // No se puede renombrar (otro disco, permisos): se sigue usando la vieja.
        current.setValue(kKeyRoot, oldRoot);
        return QStringLiteral("las sesiones siguen en %1").arg(oldRoot);
    }
    if (!configured.isEmpty()) current.setValue(kKeyRoot, newRoot);
    QStringList pinned;
    for (const QString& p : current.value(kKeyPinned).toStringList())
        pinned << (p.startsWith(oldRoot + QLatin1Char('/')) ? newRoot + p.mid(oldRoot.size()) : p);
    if (!pinned.isEmpty()) current.setValue(kKeyPinned, pinned);
    return QStringLiteral("sesiones movidas a %1").arg(newRoot);
}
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

    const QString note = moveDefaultRoot(current, QDir(picturesDir).filePath(QStringLiteral("TetherOpen")),
                                         QDir(picturesDir).filePath(QStringLiteral("TetherStudio")));
    if (!note.isEmpty()) notes << note;

    current.setValue(kKeyDone, true);
    return notes.join(QStringLiteral("; "));
}

QString toReveluzCapture(QSettings& current, const QString& picturesDir) {
    if (current.value(kKeyDoneReveluz).toBool()) return {};
    current.setFallbacksEnabled(false);
    const QDir pictures(picturesDir);
    const QString note = moveDefaultRoot(current, pictures.filePath(QStringLiteral("TetherStudio")),
                                         pictures.filePath(QStringLiteral("Reveluz Capture")));
    current.setValue(kKeyDoneReveluz, true);
    return note;
}

QStringList olderSessionRoots(const QString& picturesDir) {
    const QDir pictures(picturesDir);
    return {pictures.filePath(QStringLiteral("TetherSession")),
            pictures.filePath(QStringLiteral("TetherOpen"))};
}

}  // namespace tetherstudio::Migration

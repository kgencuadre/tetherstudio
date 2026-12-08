#include "core/util/FolderAccess.h"

#include <QDir>
#include <QFile>
#include <QUuid>

namespace tetherstudio::FolderAccess {

Status checkWritable(const QString& folder) {
    const QString shown = QDir::toNativeSeparators(folder);
    if (!QDir().mkpath(folder))
        return fail(QStringLiteral("No se pudo crear la carpeta %1").arg(shown));
    const QString probe = QDir(folder).filePath(
        QStringLiteral(".tetherstudio-prueba-%1").arg(QUuid::createUuid().toString(QUuid::Id128)));
    QFile file(probe);
    if (!file.open(QIODevice::WriteOnly) || file.write("ok", 2) != 2) {
        const QString reason = file.errorString();
        file.close();
        QFile::remove(probe);
        return fail(QStringLiteral("No se puede escribir en %1 (%2)").arg(shown, reason));
    }
    file.close();
    if (!QFile::remove(probe)) return fail(QStringLiteral("No se puede borrar en %1").arg(shown));
    return {};
}

QString blockedHint() {
#if defined(Q_OS_WIN)
    return QStringLiteral(
        "Si Windows mostró un aviso de «cambios no autorizados», es el «Acceso controlado a "
        "carpetas»: en Seguridad de Windows → Protección antivirus → Administrar la protección "
        "contra ransomware → Permitir una aplicación, agrega TetherStudio.exe. O elige otra "
        "carpeta en Ajustes → Avanzado → Carpeta de sesiones.");
#else
    return QStringLiteral(
        "Revisa los permisos de la carpeta o elige otra en Ajustes → Avanzado → Carpeta de "
        "sesiones.");
#endif
}

}  // namespace tetherstudio::FolderAccess

#pragma once

#include <QDateTime>
#include <QString>

namespace tetherstudio::SessionName {

inline constexpr int kMaxLength = 80;
inline constexpr qsizetype kMaxFileNameBytes = 200;

/// Convierte el nombre que escribe el usuario en un nombre de carpeta seguro en
/// macOS, Linux y Windows: sin separadores, sin `..`, sin caracteres reservados.
QString sanitize(const QString& input);

/// «2026-11-27 Nombre» con la fecha local de creación.
QString folderName(const QString& name, const QDateTime& createdAt);

/// Un nombre de archivo que no puede salir de su carpeta y que se puede crear
/// en macOS, Linux y Windows (sin «:», control, punto final ni más de 200 bytes).
bool isSafeFileName(const QString& name);

}  // namespace tetherstudio::SessionName

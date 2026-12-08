#pragma once

#include <QSettings>
#include <QString>
#include <QStringList>

namespace tetherstudio::Migration {

/// La app se llamó TetherOpen hasta el 28-nov-2026. La primera vez que arranca
/// como TetherStudio:
///  - copia los ajustes viejos a los nuevos (si los nuevos están vacíos);
///  - si las sesiones estaban en la carpeta por defecto `<imágenes>/TetherOpen`
///    y `<imágenes>/TetherStudio` no existe, renombra la carpeta (mismo disco,
///    nada se copia ni se borra) y corrige las rutas fijadas.
/// Devuelve un resumen para el registro, o vacío si no había nada que hacer.
QString fromTetherOpen(QSettings& legacy, QSettings& current, const QString& picturesDir);

/// Carpetas donde las versiones anteriores guardaban las sesiones (MIG-04):
/// `TetherSession` (la app anterior de Windows) y `TetherOpen`. Solo se leen donde
/// están; las que no existen no estorban.
QStringList olderSessionRoots(const QString& picturesDir);

}  // namespace tetherstudio::Migration

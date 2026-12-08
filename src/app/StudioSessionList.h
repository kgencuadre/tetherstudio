#pragma once

#include <QString>
#include <QVariantList>

namespace tetherstudio {

/// «Sesiones del estudio»: las sesiones de los equipos en línea de `peers` (el
/// formato de StationController::peers) en una sola lista, la más nueva primero.
/// Cada fila lleva además `host`, `stationName` y `stationColor`.
/// `query`: palabras que deben estar en el nombre, sin distinguir mayúsculas ni
/// acentos; vacía, todas. `host`: solo ese equipo; vacío, todos.
QVariantList studioSessionList(const QVariantList& peers, const QString& query, const QString& host);

}  // namespace tetherstudio

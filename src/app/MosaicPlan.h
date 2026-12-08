#pragma once

#include <QVariantList>
#include <QVector>

#include "core/session/SessionStore.h"

namespace tetherstudio::mosaic {

/// Fotos por turno (2 × 3).
constexpr qsizetype kTiles = 6;
/// Fotos por turno a pantalla completa, como mucho: la pantalla decide cuántas caben.
constexpr qsizetype kWallTiles = 36;
/// Sin ninguna foto marcada se enseñan las sesiones más recientes.
constexpr qsizetype kRecentSessions = 8;

/// Turnos del mosaico de Inicio, en orden: [{name, photoCount, kind, sources}].
/// Primero todas las fotos con estrellas (`kind` «stars»), después las elegidas sin
/// estrellas («picked»). Dentro de cada grupo las sesiones se alternan, así que cada
/// turno cambia de sesión mientras quede otra. Sin ninguna marca, una muestra de las
/// sesiones recientes («recent»). `sessions` llega de la más nueva a la más antigua.
/// `tiles`: fotos por turno (kTiles en Inicio, kWallTiles a pantalla completa).
QVariantList plan(const QVector<SessionSummary>& sessions, qsizetype tiles = kTiles);

}  // namespace tetherstudio::mosaic

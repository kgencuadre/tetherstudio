#pragma once

#include <QLoggingCategory>
#include <QString>
#include <QStringList>

// Categorías de registro. Todo lo que pasa con la cámara y las sesiones queda en
// el archivo de diagnóstico que el usuario puede exportar.
Q_DECLARE_LOGGING_CATEGORY(lcCamera)
Q_DECLARE_LOGGING_CATEGORY(lcSession)
Q_DECLARE_LOGGING_CATEGORY(lcApp)

namespace tetherstudio::Log {

/// Instala el manejador de mensajes: escribe en `dir/tetherstudio.log` (rota a
/// `.1`, `.2` al pasar de `maxBytes`) y sigue mostrando en la consola.
/// Seguro entre hilos. Devuelve la ruta del registro.
QString install(const QString& dir, qint64 maxBytes = 1024 * 1024, int keep = 3);

/// Quita el manejador (pruebas).
void uninstall();

/// Últimas `maxLines` líneas del registro actual y sus rotaciones, de la más
/// vieja a la más nueva.
QStringList tail(int maxLines);

/// Ruta del registro actual (vacía si no está instalado).
QString path();

}  // namespace tetherstudio::Log

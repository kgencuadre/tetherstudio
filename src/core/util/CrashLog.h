#pragma once

#include <QString>

namespace tetherstudio::CrashLog {

/// Registro de fallos (CAP-91): si la app se cae (SIGSEGV, SIGABRT, SIGBUS,
/// SIGILL, SIGFPE), escribe `dir/crash-<instante>.log` con la señal y la pila
/// y deja que el sistema termine el proceso como siempre. Lo que se escribe
/// dentro del manejador es seguro en una señal (sin memoria dinámica ni Qt).
/// En Windows atiende las excepciones no controladas (acceso inválido, pila
/// desbordada…) y abort(); anota las direcciones de la pila y la base del
/// ejecutable. Devuelve la carpeta usada.
QString install(const QString& dir);

}  // namespace tetherstudio::CrashLog

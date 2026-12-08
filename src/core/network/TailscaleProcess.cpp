#include "core/network/TailscaleProcess.h"

#include <QProcess>
#include <QProcessEnvironment>
#include <QTimer>
#include <QVariant>

#if defined(Q_OS_WIN)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace tetherstudio {

QProcess* prepareTailscaleProcess(const QString& cli, const QStringList& args, int timeoutMs,
                                  QObject* parent) {
    auto* proc = new QProcess(parent);
    auto* guard = new QTimer(proc);
    guard->setSingleShot(true);
    QObject::connect(guard, &QTimer::timeout, proc, [proc] {
        proc->setProperty("timedOut", true);
        proc->kill();
    });
    guard->start(timeoutMs);  // desde ya: aunque no llegue a arrancar, nunca se queda colgado
    // El programa de la app de macOS es a la vez la ventana y la herramienta: sin
    // terminal intenta mostrar la ventana (y sale con 0). Así se le pide la segunda;
    // en los demás sistemas la variable no tiene efecto.
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert(QStringLiteral("TAILSCALE_BE_CLI"), QStringLiteral("1"));
    proc->setProcessEnvironment(env);
#if defined(Q_OS_WIN)
    // Sin ventana de consola que aparezca y desaparezca en cada orden.
    proc->setCreateProcessArgumentsModifier(
        [](QProcess::CreateProcessArguments* a) { a->flags |= CREATE_NO_WINDOW; });
#endif
    proc->setProgram(cli);
    proc->setArguments(args);
    return proc;
}

}  // namespace tetherstudio

#pragma once

#include <QString>
#include <QStringList>

class QObject;
class QProcess;

namespace tetherstudio {

/// Prepara (sin arrancar) una orden de la herramienta de Tailscale con su tiempo
/// máximo: al pasarlo se mata y queda la propiedad «timedOut». Se arranca después
/// de conectar sus señales: en Windows el aviso de «no se pudo arrancar» llega
/// dentro de start().
QProcess* prepareTailscaleProcess(const QString& cli, const QStringList& args, int timeoutMs,
                                  QObject* parent);

}  // namespace tetherstudio

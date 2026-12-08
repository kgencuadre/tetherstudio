#include "core/camera/SystemCameraClaim.h"

#include <QProcess>
#include <QStringList>
#include <QThread>

#include "core/util/Log.h"

namespace tetherstudio {

namespace {
constexpr int kKillTimeoutMs = 2000;
// Lo que tarda macOS en devolver el USB tras cerrar el proceso que lo tenía.
constexpr int kSettleMs = 300;
}  // namespace

bool releaseSystemCameraClaim() {
#ifdef Q_OS_MACOS
    // ptpcamerad no atiende a SIGTERM; con SIGKILL launchd lo relanza sin la cámara.
    QProcess killer;
    killer.start(QStringLiteral("/usr/bin/killall"),
                 {QStringLiteral("-KILL"), QStringLiteral("ptpcamerad")});
    if (!killer.waitForFinished(kKillTimeoutMs)) {
        killer.kill();
        killer.waitForFinished(kKillTimeoutMs);
        qCWarning(lcCamera) << "no se pudo soltar la cámara de ptpcamerad: killall no terminó";
        return false;
    }
    if (killer.exitStatus() != QProcess::NormalExit || killer.exitCode() != 0) {
        qCInfo(lcCamera) << "ptpcamerad no estaba en marcha: nada que soltar";
        return false;
    }
    qCInfo(lcCamera) << "ptpcamerad tenía la cámara: se detuvo para conectar";
    QThread::msleep(kSettleMs);
    return true;
#else
    return false;
#endif
}

}  // namespace tetherstudio

// AppController: informe de diagnóstico.
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>
#include <QSysInfo>

#include "app/AppController.h"
#include "core/camera/GphotoBackend.h"
#include "core/session/SessionCheck.h"
#include "core/util/AtomicFile.h"
#include "core/util/Log.h"

namespace tetherstudio {

QString AppController::exportDiagnostics(const QString& folder) {
    QString dir = folder.isEmpty()
                      ? QStandardPaths::writableLocation(QStandardPaths::DesktopLocation)
                      : folder;
    // En Linux sin escritorio puede no existir: la carpeta personal siempre está.
    if (dir.isEmpty() || !QDir().mkpath(dir))
        dir = QStandardPaths::writableLocation(QStandardPaths::HomeLocation);
    QStringList lines;
    lines << QStringLiteral("Reveluz Capture %1 · diagnóstico %2")
                 .arg(QCoreApplication::applicationVersion(),
                      QDateTime::currentDateTime().toString(Qt::ISODate))
          << QStringLiteral("Sistema: %1 (%2)")
                 .arg(QSysInfo::prettyProductName(), QSysInfo::currentCpuArchitecture())
          << QStringLiteral("Qt: %1 · libgphoto2: %2 (%3)")
                 .arg(QString::fromLatin1(qVersion()), GphotoBackend::libraryVersion(),
                      GphotoBackend::driverSummary())
          << QStringLiteral("Origen: %1 · estado: %2 · modelo: %3")
                 .arg(effectiveSource(), cameraState(),
                      cameraModel().isEmpty() ? "-" : cameraModel())
          << QStringLiteral("Carpeta de sesiones: %1").arg(sessionsRoot())
          << QStringLiteral("Sesión abierta: %1 (%2 fotos)")
                 .arg(opened_ ? opened_->folder : QStringLiteral("ninguna"))
                 .arg(opened_ ? opened_->session.photos().size() : 0)
          << QStringLiteral("Fotos esperando en memoria: %1 · en «Sin sesión»: %2")
                 .arg(pendingPhotos_)
                 .arg(inboxCount_);
    if (opened_) lines << QStringLiteral("Revisión: %1").arg(SessionCheck::run(*opened_).summary());
    lines << QString() << QStringLiteral("--- Registro ---") << Log::tail(5000);

    // Sin nombres de clientes (CAP-91): el informe sale del equipo. Las sesiones
    // pasan a «sesión-1», «sesión-2»…; la carpeta personal, a «~».
    QVector<QPair<QString, QString>> hide;
    int n = 0;
    const auto addSession = [&](const QString& folder, const QString& name) {
        const QString alias = QStringLiteral("sesión-%1").arg(++n);
        if (!folder.isEmpty()) hide.append({QFileInfo(folder).fileName(), alias});
        if (!name.trimmed().isEmpty()) hide.append({name.trimmed(), alias});
    };
    if (opened_) addSession(opened_->folder, opened_->session.name);
    for (const SessionSummary& s : std::as_const(allSessions_)) addSession(s.folder, s.name);
    // Los más largos primero: «Boda Ana y Luis» antes que «Ana».
    std::sort(hide.begin(), hide.end(),
              [](const auto& a, const auto& b) { return a.first.size() > b.first.size(); });
    const QString home = QDir::homePath();
    for (QString& line : lines) {
        for (const auto& [from, to] : std::as_const(hide))
            if (from.size() >= 2) line.replace(from, to);
        line.replace(home, QStringLiteral("~"));
    }

    const QString path = AtomicFile::uniquePath(
        dir, QStringLiteral("ReveluzCapture-diagnostico-%1.txt")
                 .arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmm"))));
    if (auto written = AtomicFile::write(path, lines.join(QLatin1Char('\n')).toUtf8()); !written) {
        setMessage(QStringLiteral("No se pudo guardar el diagnóstico"), written.error());
        return {};
    }
    qCInfo(lcApp) << "diagnóstico exportado:" << path;
    return path;
}

}  // namespace tetherstudio

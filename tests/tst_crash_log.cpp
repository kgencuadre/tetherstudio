#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QtTest>
#include <csignal>

#include "core/util/CrashLog.h"

#if defined(Q_OS_UNIX)
#include <sys/wait.h>
#include <unistd.h>
#endif

using namespace tetherstudio;

namespace {

/// Lee el único `crash-*.log` de la carpeta; vacío si no hay exactamente uno.
QByteArray readOnlyReport(const QString& dir) {
    const QStringList logs = QDir(dir).entryList({QStringLiteral("crash-*.log")}, QDir::Files);
    if (logs.size() != 1) return {};
    QFile file(QDir(dir).filePath(logs.first()));
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

}  // namespace

class TestCrashLog : public QObject {
    Q_OBJECT

private slots:
    void createsTheFolderAndReturnsItsAbsolutePath() {
        QTemporaryDir root;
        QVERIFY(root.isValid());
        const QString dir = root.filePath(QStringLiteral("logs/fallos"));

        const QString used = CrashLog::install(dir);

        QCOMPARE(used, QDir(dir).absolutePath());
        QVERIFY(QDir(used).exists());
    }

    void rejectsAFolderTooLongForTheFixedBuffer() {
        const QString tooLong =
            QDir::tempPath() + QLatin1Char('/') + QString(1100, QLatin1Char('x'));

        const QString used = CrashLog::install(tooLong);

        QVERIFY(used.isEmpty());
        QDir().rmpath(tooLong);
    }

    void writesAReportWhenTheProcessAborts() {
#if defined(Q_OS_UNIX)
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        const pid_t child = ::fork();
        QVERIFY(child >= 0);
        if (child == 0) {
            CrashLog::install(dir.path());
            std::abort();
        }
        int status = 0;
        QCOMPARE(::waitpid(child, &status, 0), child);

        // El registro no impide la caída: el sistema termina el proceso con la misma señal.
        QVERIFY(WIFSIGNALED(status));
        QCOMPARE(WTERMSIG(status), SIGABRT);
        const QByteArray report = readOnlyReport(dir.path());
        QVERIFY2(report.startsWith("Reveluz Capture se cerró por un fallo.\n"), report.constData());
        QVERIFY(report.contains("Señal: SIGABRT (abort) (6)"));
        QVERIFY(report.contains("Pila:\n"));
#else
        QSKIP("El informe de Windows se prueba a mano: fork() no existe allí");
#endif
    }
};

QTEST_GUILESS_MAIN(TestCrashLog)
#include "tst_crash_log.moc"

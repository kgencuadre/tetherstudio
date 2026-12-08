#include <QtConcurrent>
#include <QtTest>
#include <csignal>
#include <cstdlib>

#if defined(Q_OS_WIN)
#include <windows.h>
#endif

#include "core/util/CrashLog.h"
#include "core/util/Log.h"

using namespace tetherstudio;

class TstLog : public QObject {
    Q_OBJECT

private slots:
    void cleanup() { Log::uninstall(); }

    void writesCategoriesAndTails() {
        QTemporaryDir dir;
        const QString path = Log::install(dir.path());
        QCOMPARE(Log::path(), path);
        qCInfo(lcCamera) << "conectada";
        qCWarning(lcSession) << "no se pudo guardar";
        const QStringList lines = Log::tail(10);
        QCOMPARE(lines.size(), 2);
        QVERIFY(lines.at(0).contains("INFO  tetherstudio.camera: conectada"));
        QVERIFY(lines.at(1).contains("AVISO tetherstudio.session"));
        Log::uninstall();
        QVERIFY(Log::path().isEmpty());
        qCInfo(lcCamera) << "ya no se escribe";
        QFile f(path);
        QVERIFY(f.open(QIODevice::ReadOnly));
        QVERIFY(!f.readAll().contains("ya no se escribe"));
    }

    void rotatesAndKeepsTheNewest() {
        QTemporaryDir dir;
        Log::install(dir.path(), 4096, 3);
        for (int i = 0; i < 400; ++i) qCInfo(lcApp) << "línea" << i << QString(40, 'x');
        QVERIFY(QFileInfo::exists(dir.filePath("tetherstudio.log.1")));
        QVERIFY(QFileInfo::exists(dir.filePath("tetherstudio.log.2")));
        QVERIFY(!QFileInfo::exists(dir.filePath("tetherstudio.log.3")));
        const QStringList last = Log::tail(1);
        QCOMPARE(last.size(), 1);
        QVERIFY(last.first().contains("línea 399"));
    }

    void safeFromManyThreads() {
        QTemporaryDir dir;
        Log::install(dir.path(), 1 << 20, 2);
        QList<int> work(8);
        std::iota(work.begin(), work.end(), 0);
        QtConcurrent::blockingMap(work, [](int t) {
            for (int i = 0; i < 200; ++i) qCInfo(lcCamera) << "hilo" << t << i;
        });
        QCOMPARE(Log::tail(100000).size(), 1600);
    }

    void crashLeavesAReport_data() {
        QTest::addColumn<QString>("kind");
        QTest::addColumn<QString>("expected");
        QTest::newRow("abort") << "abort" << "SIGABRT";
#if defined(Q_OS_WIN)
        QTest::newRow("acceso inválido") << "access" << "EXCEPTION_ACCESS_VIOLATION";
#else
        QTest::newRow("acceso inválido") << "segv" << "SIGSEGV";
#endif
    }

    void crashLeavesAReport() {
        QFETCH(QString, kind);
        QFETCH(QString, expected);
        QTemporaryDir dir;
        // Esta misma prueba, en otro proceso, instala el registro y se cae (ver main).
        QProcess child;
        QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
        env.insert(kCrashDirVar, dir.path());
        env.insert(kCrashKindVar, kind);
        child.setProcessEnvironment(env);
        child.start(QCoreApplication::applicationFilePath(), {});
        QVERIFY(child.waitForFinished(30000));
        // El sistema terminó el proceso como siempre: no salió bien.
        QVERIFY(child.exitStatus() == QProcess::CrashExit || child.exitCode() != 0);
        const QStringList logs = QDir(dir.path()).entryList({"crash-*.log"}, QDir::Files);
        QCOMPARE(logs.size(), 1);
        QFile f(dir.filePath(logs.first()));
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QByteArray text = f.readAll();
        QVERIFY2(text.contains(expected.toUtf8()), text.constData());
        QVERIFY(text.contains("Pila:"));
    }

public:
    static constexpr auto kCrashDirVar = "TETHERSTUDIO_CRASH_DIR";
    static constexpr auto kCrashKindVar = "TETHERSTUDIO_CRASH_KIND";
};

namespace {

/// Proceso hijo de crashLeavesAReport: instala el registro y se cae a propósito.
[[noreturn]] void crashOnPurpose(const QString& dir, const QString& kind) {
    CrashLog::install(dir);
#if defined(Q_OS_WIN)
    // Sin la ventana de «el programa dejó de funcionar»: la CI no la puede cerrar.
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
    if (kind == QLatin1String("access")) RaiseException(EXCEPTION_ACCESS_VIOLATION, 0, 0, nullptr);
#else
    if (kind == QLatin1String("segv")) std::raise(SIGSEGV);
#endif
    std::raise(SIGABRT);
    std::_Exit(0);
}

}  // namespace

int main(int argc, char** argv) {
    const QString crashDir = qEnvironmentVariable(TstLog::kCrashDirVar);
    if (!crashDir.isEmpty()) crashOnPurpose(crashDir, qEnvironmentVariable(TstLog::kCrashKindVar));
    QCoreApplication app(argc, argv);
    TstLog test;
    return QTest::qExec(&test, argc, argv);
}
#include "tst_log.moc"

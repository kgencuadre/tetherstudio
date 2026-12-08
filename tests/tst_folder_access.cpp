#include <QtTest>

#include "PlatformSkips.h"
#include "core/util/FolderAccess.h"

using namespace tetherstudio;

// Comprobar al arrancar que se puede escribir en la carpeta de sesiones. En Windows,
// «Acceso controlado a carpetas» bloquea Imágenes y Documentos sin decírselo a la app.
class TstFolderAccess : public QObject {
    Q_OBJECT

private slots:
    void writableFolderPassesAndLeavesNothing() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const Status ok = FolderAccess::checkWritable(dir.path());
        QVERIFY2(ok, qPrintable(ok ? QString() : ok.error()));
        QCOMPARE(QDir(dir.path())
                     .entryList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden)
                     .size(),
                 0);
    }

    void missingFolderIsCreated() {
        QTemporaryDir dir;
        const QString nested = dir.filePath(QStringLiteral("a/b/Sesiones"));
        QVERIFY(FolderAccess::checkWritable(nested));
        QVERIFY(QFileInfo(nested).isDir());
    }

    void readOnlyFolderFailsWithTheFolderInTheMessage() {
        TETHERSTUDIO_SKIP_WITHOUT_UNIX_PERMISSIONS();
        QTemporaryDir dir;
        const QString locked = dir.filePath(QStringLiteral("bloqueada"));
        QVERIFY(QDir().mkpath(locked));
        QFile::setPermissions(locked, QFileDevice::ReadOwner | QFileDevice::ExeOwner);
        const Status ok = FolderAccess::checkWritable(locked);
        QFile::setPermissions(
            locked, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
        QVERIFY(!ok);
        QVERIFY(ok.error().contains(QDir::toNativeSeparators(locked)));
    }

    void hintExplainsWhatToDo() {
        const QString hint = FolderAccess::blockedHint();
        QVERIFY(!hint.isEmpty());
        QVERIFY(hint.contains(QStringLiteral("Ajustes")));
#if defined(Q_OS_WIN)
        QVERIFY(hint.contains(QStringLiteral("Acceso controlado a carpetas")));
#endif
    }
};

QTEST_GUILESS_MAIN(TstFolderAccess)
#include "tst_folder_access.moc"

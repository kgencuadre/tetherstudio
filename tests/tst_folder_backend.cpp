#include <QtTest>

#include "PlatformSkips.h"
#include "core/camera/FolderBackend.h"

using namespace tetherstudio;

namespace {

void writeFile(const QString& path, const QByteArray& data) {
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(data);
}

}  // namespace

class TstFolderBackend : public QObject {
    Q_OBJECT

private slots:
    void openFailsForMissingFolder() {
        FolderBackend backend("/no/existe/de/verdad");
        const auto r = backend.open();
        QVERIFY(!r.has_value());
    }

    void ignoresFilesPresentBeforeOpen() {
        QTemporaryDir dir;
        writeFile(dir.filePath("OLD.JPG"), "old");
        FolderBackend backend(dir.path());
        QVERIFY(backend.open());
        const auto r = backend.poll(0);
        QVERIFY(r && r->isEmpty());
    }

    void deliversNewFileOnceItIsStable() {
        QTemporaryDir dir;
        FolderBackend backend(dir.path());
        backend.setStablePolls(2);
        QVERIFY(backend.open());

        writeFile(dir.filePath("NEW.JPG"), "jpegdata");
        auto r = backend.poll(0);  // primera vez visto: aún no estable
        QVERIFY(r && r->isEmpty());
        r = backend.poll(0);  // mismo tamaño: se entrega
        QVERIFY(r && r->size() == 1);
        QCOMPARE(r->first().name, QString("NEW.JPG"));
        QCOMPARE(r->first().data, QByteArray("jpegdata"));

        r = backend.poll(0);  // no se repite
        QVERIFY(r && r->isEmpty());
    }

    void growingFileWaitsUntilSizeSettles() {
        QTemporaryDir dir;
        FolderBackend backend(dir.path());
        backend.setStablePolls(2);
        QVERIFY(backend.open());

        writeFile(dir.filePath("BIG.JPG"), "a");
        QVERIFY(backend.poll(0)->isEmpty());
        writeFile(dir.filePath("BIG.JPG"), "abcdef");  // sigue creciendo
        QVERIFY(backend.poll(0)->isEmpty());
        const auto r = backend.poll(0);
        QVERIFY(r && r->size() == 1);
        QCOMPARE(r->first().data, QByteArray("abcdef"));
    }

    void ignoresNonImagesHiddenAndPartials() {
        QTemporaryDir dir;
        FolderBackend backend(dir.path());
        backend.setStablePolls(1);
        QVERIFY(backend.open());
        writeFile(dir.filePath("notes.txt"), "x");
        writeFile(dir.filePath(".hidden.JPG"), "x");
        writeFile(dir.filePath("DSC.JPG.part"), "x");
        writeFile(dir.filePath("DSC.ARW"), "raw");
        const auto r = backend.poll(0);
        QVERIFY(r.has_value());
        QCOMPARE(r->size(), 1);
        QCOMPARE(r->first().name, QString("DSC.ARW"));
    }

    void emptyFilesAreNotDelivered() {
        QTemporaryDir dir;
        FolderBackend backend(dir.path());
        backend.setStablePolls(1);
        QVERIFY(backend.open());
        writeFile(dir.filePath("EMPTY.JPG"), "");
        QVERIFY(backend.poll(0)->isEmpty());
    }

    void folderRemovedReportsDisconnect() {
        auto dir = std::make_unique<QTemporaryDir>();
        FolderBackend backend(dir->path());
        QVERIFY(backend.open());
        dir.reset();
        const auto r = backend.poll(0);
        QVERIFY(!r.has_value());
        QCOMPARE(int(r.error().kind), int(CameraError::Kind::Disconnected));
    }

    void unreadableFileIsReportedWithoutLosingOthers() {
        TETHERSTUDIO_SKIP_WITHOUT_UNIX_PERMISSIONS();
        QTemporaryDir dir;
        FolderBackend backend(dir.path());
        backend.setStablePolls(1);
        QVERIFY(backend.open());
        writeFile(dir.filePath("LOCKED.JPG"), "secreto");
        QVERIFY(QFile::setPermissions(dir.filePath("LOCKED.JPG"), QFileDevice::Permissions{}));
        writeFile(dir.filePath("OK.JPG"), "foto");

        int delivered = 0;
        bool reported = false;
        for (int i = 0; i < FolderBackend::kMaxReadFailures + 2; ++i) {
            const auto r = backend.poll(0);
            if (r) {
                delivered += int(r->size());
            } else {
                reported = r.error().message.contains("LOCKED.JPG");
            }
        }
        QFile::setPermissions(dir.filePath("LOCKED.JPG"),
                              QFileDevice::ReadOwner | QFileDevice::WriteOwner);
        QCOMPARE(delivered, 1);
        QVERIFY(reported);
    }

    void captureIsNotSupported() {
        QTemporaryDir dir;
        FolderBackend backend(dir.path());
        QVERIFY(!backend.supportsCapture());
        QVERIFY(backend.open());
        const auto r = backend.capture();
        QVERIFY(!r.has_value());
        QCOMPARE(int(r.error().kind), int(CameraError::Kind::NotSupported));
    }
};

QTEST_GUILESS_MAIN(TstFolderBackend)
#include "tst_folder_backend.moc"

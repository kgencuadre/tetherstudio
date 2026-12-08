#include <QtTest>

#include "core/util/AtomicFile.h"

using namespace tetherstudio;

class TstAtomicFile : public QObject {
    Q_OBJECT

private slots:
    void writeCreatesFileWithContent() {
        QTemporaryDir dir;
        const QString path = dir.filePath("a.json");
        QVERIFY(AtomicFile::write(path, "hola").has_value());
        QFile f(path);
        QVERIFY(f.open(QIODevice::ReadOnly));
        QCOMPARE(f.readAll(), QByteArray("hola"));
    }

    void writeReplacesExisting() {
        QTemporaryDir dir;
        const QString path = dir.filePath("a.json");
        QVERIFY(AtomicFile::write(path, "uno").has_value());
        QVERIFY(AtomicFile::write(path, "dos").has_value());
        QFile f(path);
        QVERIFY(f.open(QIODevice::ReadOnly));
        QCOMPARE(f.readAll(), QByteArray("dos"));
    }

    void writeFailsInMissingDirectory() {
        QTemporaryDir dir;
        const auto r = AtomicFile::write(dir.filePath("no/existe/a.json"), "x");
        QVERIFY(!r.has_value());
        QVERIFY(!r.error().isEmpty());
    }

    void uniquePathAvoidsCollisions() {
        QTemporaryDir dir;
        QCOMPARE(AtomicFile::uniquePath(dir.path(), "DSC.JPG"), dir.filePath("DSC.JPG"));
        QVERIFY(QFile(dir.filePath("DSC.JPG")).open(QIODevice::WriteOnly));
        QCOMPARE(AtomicFile::uniquePath(dir.path(), "DSC.JPG"), dir.filePath("DSC-2.JPG"));
        QVERIFY(QFile(dir.filePath("DSC-2.JPG")).open(QIODevice::WriteOnly));
        QCOMPARE(AtomicFile::uniquePath(dir.path(), "DSC.JPG"), dir.filePath("DSC-3.JPG"));
    }

    void uniquePathWithoutExtension() {
        QTemporaryDir dir;
        QVERIFY(QFile(dir.filePath("README")).open(QIODevice::WriteOnly));
        QCOMPARE(AtomicFile::uniquePath(dir.path(), "README"), dir.filePath("README-2"));
    }

    void writeNewNeverOverwrites() {
        QTemporaryDir dir;
        const auto first = AtomicFile::writeNew(dir.path(), "DSC.JPG", "a");
        const auto second = AtomicFile::writeNew(dir.path(), "DSC.JPG", "b");
        QVERIFY(first.has_value());
        QVERIFY(second.has_value());
        QCOMPARE(QFileInfo(*first).fileName(), QString("DSC.JPG"));
        QCOMPARE(QFileInfo(*second).fileName(), QString("DSC-2.JPG"));
        QVERIFY(QDir(dir.path()).entryList({"*.part"}, QDir::Files).isEmpty());
    }

    void writeNewDoesNotFollowPlantedPartSymlink() {
        QTemporaryDir dir;
        QTemporaryDir elsewhere;
        const QString victim = elsewhere.filePath("victima.txt");
        QVERIFY(AtomicFile::write(victim, "intacto").has_value());
        QVERIFY(QFile::link(victim, dir.filePath("DSC.JPG.part")));

        const auto r = AtomicFile::writeNew(dir.path(), "DSC.JPG", "foto");
        QVERIFY2(r, qPrintable(r ? QString() : r.error()));
        QFile v(victim);
        QVERIFY(v.open(QIODevice::ReadOnly));
        QCOMPARE(v.readAll(), QByteArray("intacto"));
        QFile out(*r);
        QVERIFY(out.open(QIODevice::ReadOnly));
        QCOMPARE(out.readAll(), QByteArray("foto"));
    }

    void writeNewReplacesStalePart() {
        QTemporaryDir dir;
        QVERIFY(AtomicFile::write(dir.filePath("DSC.JPG.part"), "viejo").has_value());
        const auto r = AtomicFile::writeNew(dir.path(), "DSC.JPG", "nuevo");
        QVERIFY2(r, qPrintable(r ? QString() : r.error()));
        QCOMPARE(QFileInfo(*r).fileName(), QString("DSC.JPG"));
        QVERIFY(!QFileInfo::exists(dir.filePath("DSC.JPG.part")));
    }

    void findIdenticalWalksTheNumberedNames() {
        QTemporaryDir dir;
        QVERIFY(AtomicFile::writeNew(dir.path(), "DSC.JPG", "uno"));
        QVERIFY(AtomicFile::writeNew(dir.path(), "DSC.JPG", "dos"));  // DSC-2.JPG
        QCOMPARE(QFileInfo(AtomicFile::findIdentical(dir.path(), "DSC.JPG", "dos")).fileName(),
                 QString("DSC-2.JPG"));
        QCOMPARE(QFileInfo(AtomicFile::findIdentical(dir.path(), "DSC.JPG", "uno")).fileName(),
                 QString("DSC.JPG"));
        QVERIFY(AtomicFile::findIdentical(dir.path(), "DSC.JPG", "tres").isEmpty());
        QVERIFY(AtomicFile::findIdentical(dir.path(), "OTRA.JPG", "uno").isEmpty());
    }
};

QTEST_GUILESS_MAIN(TstAtomicFile)
#include "tst_atomic_file.moc"

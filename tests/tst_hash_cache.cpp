#include <QCryptographicHash>
#include <QDateTime>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QTest>

#include "core/media/HashCache.h"

using namespace tetherstudio;

namespace {

QString hexOf(const QByteArray& bytes) {
    return QString::fromLatin1(QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex());
}

bool writeFile(const QString& path, const QByteArray& bytes) {
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size();
}

/// Cambia la fecha de modificación del archivo.
bool setModified(const QString& path, const QDateTime& when) {
    QFile file(path);
    return file.open(QIODevice::ReadWrite) && file.setFileTime(when, QFileDevice::FileModificationTime);
}

}  // namespace

class TestHashCache : public QObject {
    Q_OBJECT

private slots:
    void computesSha256() {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("A.JPG"));
        QVERIFY(writeFile(path, "foto"));
        QCOMPARE(HashCache().sha256(path), hexOf("foto"));
    }

    void missingFileIsEmpty() {
        QTemporaryDir dir;
        QVERIFY(HashCache().sha256(dir.filePath(QStringLiteral("NO.JPG"))).isEmpty());
    }

    void sameSizeAndDateUsesTheCache() {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("A.JPG"));
        const QDateTime when = QDateTime::currentDateTimeUtc().addSecs(-60);
        QVERIFY(writeFile(path, "uno1"));
        QVERIFY(setModified(path, when));
        HashCache cache;
        QCOMPARE(cache.sha256(path), hexOf("uno1"));
        // Mismo tamaño y misma fecha: se toma por el mismo archivo y no se relee.
        QVERIFY(writeFile(path, "dos2"));
        QVERIFY(setModified(path, when));
        QCOMPARE(cache.sha256(path), hexOf("uno1"));
    }

    void newDateInvalidates() {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("A.JPG"));
        const QDateTime when = QDateTime::currentDateTimeUtc().addSecs(-60);
        QVERIFY(writeFile(path, "uno1"));
        QVERIFY(setModified(path, when));
        HashCache cache;
        QCOMPARE(cache.sha256(path), hexOf("uno1"));
        QVERIFY(writeFile(path, "dos2"));
        QVERIFY(setModified(path, when.addSecs(5)));
        QCOMPARE(cache.sha256(path), hexOf("dos2"));
    }

    void newSizeInvalidates() {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("A.JPG"));
        const QDateTime when = QDateTime::currentDateTimeUtc().addSecs(-60);
        QVERIFY(writeFile(path, "uno"));
        QVERIFY(setModified(path, when));
        HashCache cache;
        QCOMPARE(cache.sha256(path), hexOf("uno"));
        QVERIFY(writeFile(path, "dos más largo"));
        QVERIFY(setModified(path, when));
        QCOMPARE(cache.sha256(path), hexOf("dos más largo"));
    }

    void copiesShareTheCache() {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("A.JPG"));
        const QDateTime when = QDateTime::currentDateTimeUtc().addSecs(-60);
        QVERIFY(writeFile(path, "uno1"));
        QVERIFY(setModified(path, when));
        HashCache cache;
        QCOMPARE(cache.sha256(path), hexOf("uno1"));
        const HashCache copy = cache;
        QVERIFY(writeFile(path, "dos2"));
        QVERIFY(setModified(path, when));
        QCOMPARE(copy.sha256(path), hexOf("uno1"));
    }

    void asyncRunsOffTheCallingThread() {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("A.JPG"));
        QVERIFY(writeFile(path, "foto"));
        HashCache cache;
        QFuture<QString> future = cache.sha256Async(path);
        future.waitForFinished();
        QCOMPARE(future.result(), hexOf("foto"));
    }
};

QTEST_GUILESS_MAIN(TestHashCache)
#include "tst_hash_cache.moc"

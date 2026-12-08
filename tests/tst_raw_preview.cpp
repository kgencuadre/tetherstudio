#include <QtTest>

#include "TiffBuilder.h"
#include "core/media/RawPreview.h"

using namespace tetherstudio;
using namespace tifftest;

class TstRawPreview : public QObject {
    Q_OBJECT

    static QSize sizeOf(const QByteArray& jpegData) {
        QImage img;
        return img.loadFromData(jpegData, "JPG") ? img.size() : QSize();
    }

private slots:
    void picksLargestPreviewLittleEndian() {
        const auto r = RawPreview::extractJpeg(fakeRaw(false));
        QVERIFY2(r.has_value(), qPrintable(r ? QString() : r.error()));
        QCOMPARE(sizeOf(*r), QSize(1616, 1080));
    }

    void picksLargestPreviewBigEndian() {
        const auto r = RawPreview::extractJpeg(fakeRaw(true));
        QVERIFY2(r.has_value(), qPrintable(r ? QString() : r.error()));
        QCOMPARE(sizeOf(*r), QSize(1616, 1080));
    }

    void followsSubIfds() {
        Builder t;
        const QByteArray big = jpeg(800, 600);
        const quint32 bigAt = t.blob(big);
        const quint32 sub = t.ifd({{0x0201, 4, 1, bigAt}, {0x0202, 4, 1, quint32(big.size())}});
        const quint32 ifd0 = t.ifd({{0x014A, 4, 1, sub}});
        t.setFirstIfd(ifd0);
        const auto r = RawPreview::extractJpeg(t.bytes());
        QVERIFY(r.has_value());
        QCOMPARE(sizeOf(*r), QSize(800, 600));
    }

    void rejectsGarbage_data() {
        QTest::addColumn<QByteArray>("data");
        QTest::newRow("empty") << QByteArray();
        QTest::newRow("short") << QByteArray("II*");
        QTest::newRow("not tiff") << QByteArray("hello world, not a tiff file at all");
        QTest::newRow("truncated") << fakeRaw().left(40);
    }
    void rejectsGarbage() {
        QFETCH(QByteArray, data);
        const auto r = RawPreview::extractJpeg(data);
        QVERIFY(!r.has_value());
        QVERIFY(!r.error().isEmpty());
    }

    void rejectsOutOfBoundsPreview() {
        Builder t;
        const quint32 ifd0 = t.ifd({{0x0201, 4, 1, 999999}, {0x0202, 4, 1, 5000}});
        t.setFirstIfd(ifd0);
        QVERIFY(!RawPreview::extractJpeg(t.bytes()).has_value());
    }

    void rejectsPreviewWithoutJpegMarker() {
        Builder t;
        const quint32 at = t.blob(QByteArray(64, 'x'));
        const quint32 ifd0 = t.ifd({{0x0201, 4, 1, at}, {0x0202, 4, 1, 64}});
        t.setFirstIfd(ifd0);
        QVERIFY(!RawPreview::extractJpeg(t.bytes()).has_value());
    }

    void survivesIfdLoops() {
        Builder t;
        const QByteArray small = jpeg(64, 48);
        const quint32 at = t.blob(small);
        const quint32 ifd0 = t.ifd({{0x0201, 4, 1, at}, {0x0202, 4, 1, quint32(small.size())}});
        t.patchNext(ifd0, 2, ifd0);  // el IFD se apunta a sí mismo
        t.setFirstIfd(ifd0);
        const auto r = RawPreview::extractJpeg(t.bytes());
        QVERIFY(r.has_value());
        QCOMPARE(sizeOf(*r), QSize(64, 48));
    }

    void hugeEntryCountIsRejected() {
        Builder t;
        QByteArray bogus;
        bogus.append(char(0xFF));
        bogus.append(char(0xFF));  // 65535 entradas que no existen
        const quint32 at = t.blob(bogus);
        t.setFirstIfd(at);
        QVERIFY(!RawPreview::extractJpeg(t.bytes()).has_value());
    }

    void extractFromFile() {
        QTemporaryDir dir;
        const QString path = dir.filePath("DSC0001.ARW");
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(fakeRaw());
        f.close();
        const auto r = RawPreview::extractFromFile(path);
        QVERIFY(r.has_value());
        QCOMPARE(*r, *RawPreview::extractJpeg(fakeRaw()));
        QVERIFY(!RawPreview::extractFromFile(dir.filePath("nada.ARW")).has_value());
    }

    void extractFromFileOwnsItsBytes() {
        // El archivo se proyecta en memoria: lo devuelto no puede depender de él.
        QTemporaryDir dir;
        const QString path = dir.filePath("DSC0002.ARW");
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(fakeRaw());
        f.write(QByteArray(8 * 1024 * 1024, '\0'));  // los datos del sensor, que no se leen
        f.close();
        const auto r = RawPreview::extractFromFile(path);
        QVERIFY(r.has_value());
        QVERIFY(QFile::remove(path));
        QCOMPARE(*r, *RawPreview::extractJpeg(fakeRaw()));
    }

    void extractFromFileRejectsEmptyAndFolders() {
        QTemporaryDir dir;
        const QString empty = dir.filePath("vacio.ARW");
        QFile f(empty);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.close();
        QVERIFY(!RawPreview::extractFromFile(empty).has_value());
        QVERIFY(!RawPreview::extractFromFile(dir.path()).has_value());
    }

    void isRawFile() {
        QVERIFY(RawPreview::isRawFile("a.ARW"));
        QVERIFY(RawPreview::isRawFile("a.arw"));
        QVERIFY(RawPreview::isRawFile("a.dng"));
        QVERIFY(!RawPreview::isRawFile("a.JPG"));
    }
};

QTEST_GUILESS_MAIN(TstRawPreview)
#include "tst_raw_preview.moc"

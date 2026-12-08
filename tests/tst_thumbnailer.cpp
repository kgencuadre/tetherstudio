#include <QtTest>

#include "TiffBuilder.h"
#include "core/media/Thumbnailer.h"

using namespace tetherstudio;

namespace {

QString writeFile(const QTemporaryDir& dir, const QString& name, const QByteArray& data) {
    const QString path = dir.filePath(name);
    QFile f(path);
    if (f.open(QIODevice::WriteOnly)) f.write(data);
    return path;
}

/// JPEG con la etiqueta EXIF de orientación (6 = girar 90° al mostrar).
QByteArray orientedJpeg(int w, int h, quint32 orientation) {
    tifftest::Builder exif;
    exif.setFirstIfd(exif.ifd({{0x0112, 3, 1, orientation}}));
    const QByteArray body = QByteArray("Exif\0\0", 6) + exif.bytes();
    const auto length = static_cast<quint16>(body.size() + 2);
    QByteArray app1("\xFF\xE1", 2);
    app1.append(static_cast<char>(length >> 8)).append(static_cast<char>(length & 0xFF));
    QByteArray out = tifftest::jpeg(w, h);
    return out.insert(2, app1 + body);  // justo después del inicio de imagen
}

}  // namespace

class TstThumbnailer : public QObject {
    Q_OBJECT

private slots:
    void rendersGridAndStripKeepingAspect() {
        QTemporaryDir dir;
        const QString path = writeFile(dir, "A.JPG", tifftest::jpeg(3000, 2000));
        const auto r = Thumbnailer::render(path, 600, 96);
        QVERIFY2(r.has_value(), qPrintable(r ? QString() : r.error()));
        QCOMPARE(r->grid.size(), QSize(600, 400));
        QCOMPARE(r->strip.size(), QSize(96, 64));
        QCOMPARE(r->original, QSize(3000, 2000));
    }

    void decodeScalesOnceAndZeroMeansOriginal() {
        QTemporaryDir dir;
        const QString path = writeFile(dir, "D.JPG", tifftest::jpeg(1616, 1080));
        const auto small = Thumbnailer::decode(path, 404);
        QVERIFY2(small, qPrintable(small ? QString() : small.error()));
        QCOMPARE(small->image.size(), QSize(404, 270));
        QCOMPARE(small->original, QSize(1616, 1080));
        const auto full = Thumbnailer::decode(path, 0);
        QVERIFY(full);
        QCOMPARE(full->image.size(), QSize(1616, 1080));
        QVERIFY(!Thumbnailer::decode(dir.filePath("nada.JPG"), 100));
    }

    // Las teselas del mosaico recortan: la foto tiene que cubrirlas en los dos lados.
    void coveringFillsTheBoxOnBothSides_data() {
        QTest::addColumn<QSize>("photo");
        QTest::addColumn<QSize>("box");
        QTest::addColumn<QSize>("expected");
        QTest::newRow("vertical en hueco apaisado")
            << QSize(1000, 1500) << QSize(600, 400) << QSize(600, 900);
        QTest::newRow("apaisada en hueco vertical")
            << QSize(3000, 2000) << QSize(400, 600) << QSize(900, 600);
        QTest::newRow("original menor que el hueco")
            << QSize(1616, 1080) << QSize(2000, 1200) << QSize(1616, 1080);
        QTest::newRow("sin hueco") << QSize(1616, 1080) << QSize() << QSize(1616, 1080);
    }
    void coveringFillsTheBoxOnBothSides() {
        QFETCH(QSize, photo);
        QFETCH(QSize, box);
        QFETCH(QSize, expected);
        QTemporaryDir dir;
        const QString path = writeFile(dir, "C.JPG", tifftest::jpeg(photo.width(), photo.height()));
        const auto r = Thumbnailer::decodeCovering(path, box);
        QVERIFY2(r, qPrintable(r ? QString() : r.error()));
        QCOMPARE(r->image.size(), expected);
        QCOMPARE(r->original, photo);
    }

    // La cámara guarda las verticales tumbadas y anota el giro en EXIF.
    void coveringMeasuresRotatedPhotosAsShown() {
        QTemporaryDir dir;
        const QString path = writeFile(dir, "G.JPG", orientedJpeg(1500, 1000, 6));
        const auto r = Thumbnailer::decodeCovering(path, QSize(600, 400));
        QVERIFY2(r, qPrintable(r ? QString() : r.error()));
        QCOMPARE(r->image.size(), QSize(600, 900));
    }

    void portraitUsesLongEdge() {
        QTemporaryDir dir;
        const QString path = writeFile(dir, "P.JPG", tifftest::jpeg(1000, 1500));
        const auto r = Thumbnailer::render(path, 600, 96);
        QVERIFY(r.has_value());
        QCOMPARE(r->grid.size(), QSize(400, 600));
    }

    void smallImagesAreNotUpscaled() {
        QTemporaryDir dir;
        const QString path = writeFile(dir, "S.JPG", tifftest::jpeg(300, 200));
        const auto r = Thumbnailer::render(path, 600, 96);
        QVERIFY(r.has_value());
        QCOMPARE(r->grid.size(), QSize(300, 200));
    }

    void rawUsesEmbeddedPreview() {
        QTemporaryDir dir;
        const QString path = writeFile(dir, "R.ARW", tifftest::fakeRaw());
        const auto r = Thumbnailer::render(path, 600, 96);
        QVERIFY2(r.has_value(), qPrintable(r ? QString() : r.error()));
        QCOMPARE(r->grid.width(), 600);
        QCOMPARE(r->original, QSize(1616, 1080));
    }

    void displaySizeReadsOnlyTheHeader() {
        QTemporaryDir dir;
        const QString plain = writeFile(dir, "A.JPG", tifftest::jpeg(3000, 2000));
        const QString turned = writeFile(dir, "B.JPG", orientedJpeg(3000, 2000, 6));
        const QString raw = writeFile(dir, "C.ARW", tifftest::fakeRaw(false, {1616, 1080}));
        QCOMPARE(Thumbnailer::displaySize(plain).value_or(QSize()), QSize(3000, 2000));
        QCOMPARE(Thumbnailer::displaySize(turned).value_or(QSize()), QSize(2000, 3000));
        QCOMPARE(Thumbnailer::displaySize(raw).value_or(QSize()), QSize(1616, 1080));
        QVERIFY(!Thumbnailer::displaySize(dir.filePath("NO.JPG")));
    }

    void unreadableFileIsAnError() {
        QTemporaryDir dir;
        const QString path = writeFile(dir, "X.JPG", "esto no es una imagen");
        QVERIFY(!Thumbnailer::render(path, 600, 96).has_value());
        QVERIFY(!Thumbnailer::render(dir.filePath("nada.JPG"), 600, 96).has_value());
    }

    void cacheDeliversAsyncAndThenFromMemory() {
        QTemporaryDir dir;
        const QString path = writeFile(dir, "A.JPG", tifftest::jpeg(1200, 800));
        ThumbnailCache cache(600, 96);
        QSignalSpy ready(&cache, &ThumbnailCache::ready);
        QVERIFY(!cache.cached(path));
        cache.request(path);
        cache.request(path);  // pedido repetido mientras se calcula: una sola entrega
        QTRY_COMPARE(ready.count(), 1);
        QCOMPARE(ready.at(0).at(0).toString(), path);
        QVERIFY(cache.cached(path));
        QCOMPARE(cache.cached(path)->grid.width(), 600);

        cache.request(path);  // ya está: se entrega sin recalcular
        QTRY_COMPARE(ready.count(), 2);
    }

    void cacheReportsFailures() {
        QTemporaryDir dir;
        const QString path = writeFile(dir, "X.JPG", "no");
        ThumbnailCache cache(600, 96);
        QSignalSpy failed(&cache, &ThumbnailCache::failed);
        cache.request(path);
        QTRY_COMPARE(failed.count(), 1);
        QVERIFY(!cache.cached(path));
    }

    void cacheInvalidatesWhenFileChanges() {
        QTemporaryDir dir;
        const QString path = writeFile(dir, "A.JPG", tifftest::jpeg(1200, 800));
        ThumbnailCache cache(600, 96);
        QSignalSpy ready(&cache, &ThumbnailCache::ready);
        cache.request(path);
        QTRY_COMPARE(ready.count(), 1);
        QTest::qWait(1100);  // mtime con resolución de segundos en algunos sistemas
        writeFile(dir, "A.JPG", tifftest::jpeg(800, 1200));
        QVERIFY(!cache.cached(path));
        cache.request(path);
        QTRY_COMPARE(ready.count(), 2);
        QCOMPARE(cache.cached(path)->grid.size(), QSize(400, 600));
    }
};

QTEST_GUILESS_MAIN(TstThumbnailer)
#include "tst_thumbnailer.moc"

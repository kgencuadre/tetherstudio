#include <QtTest>

#include "TiffBuilder.h"
#include "core/media/PreviewStore.h"

using namespace tetherstudio;

namespace {

constexpr auto kPhotoId = "0b9a6c1e-3f52-4d0a-9d55-2f7e1c4a8b10";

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
    return out.insert(2, app1 + body);
}

QSize sizeOf(const QByteArray& jpeg) {
    QImage image;
    return image.loadFromData(jpeg, "JPG") ? image.size() : QSize();
}

}  // namespace

class TstPreviewStore : public QObject {
    Q_OBJECT

private slots:
    void onlyTwoSizes() {
        QVERIFY(PreviewStore::isAllowedSize(1024));
        QVERIFY(PreviewStore::isAllowedSize(2048));
        QVERIFY(!PreviewStore::isAllowedSize(0));
        QVERIFY(!PreviewStore::isAllowedSize(512));
        QVERIFY(!PreviewStore::isAllowedSize(4096));
    }

    void cacheLivesInsideTheSession() {
        QCOMPARE(PreviewStore::pathFor(QStringLiteral("/s"), kPhotoId, 1024),
                 QStringLiteral("/s/.tetherstudio/previews/%1-1024.jpg").arg(kPhotoId));
    }

    void jpegGivesTheRequestedLongEdge_data() {
        QTest::addColumn<int>("size");
        QTest::addColumn<QSize>("expected");
        QTest::newRow("1024") << 1024 << QSize(1024, 682);
        QTest::newRow("2048") << 2048 << QSize(2048, 1365);
    }
    void jpegGivesTheRequestedLongEdge() {
        QFETCH(int, size);
        QFETCH(QSize, expected);
        QTemporaryDir dir;
        const QString photo = writeFile(dir, "A.JPG", tifftest::jpeg(3000, 2000));
        const auto preview = PreviewStore::get(dir.path(), photo, kPhotoId, size);
        QVERIFY2(preview, qPrintable(preview ? QString() : preview.error()));
        QCOMPARE(sizeOf(preview->jpeg), expected);
        QVERIFY(!preview->fromCache);
        QVERIFY(QFileInfo::exists(PreviewStore::pathFor(dir.path(), kPhotoId, size)));
    }

    void rawUsesItsEmbeddedJpeg() {
        QTemporaryDir dir;
        const QString raw = writeFile(dir, "A.ARW", tifftest::fakeRaw(false, {2400, 1600}));
        const auto preview = PreviewStore::get(dir.path(), raw, kPhotoId, 2048);
        QVERIFY2(preview, qPrintable(preview ? QString() : preview.error()));
        QCOMPARE(sizeOf(preview->jpeg), QSize(2048, 1365));
    }

    void followsTheExifOrientation() {
        QTemporaryDir dir;
        const QString photo = writeFile(dir, "A.JPG", orientedJpeg(1500, 1000, 6));
        const auto preview = PreviewStore::get(dir.path(), photo, kPhotoId, 1024);
        QVERIFY2(preview, qPrintable(preview ? QString() : preview.error()));
        QCOMPARE(sizeOf(preview->jpeg), QSize(682, 1024));
    }

    void secondTimeComesFromTheCache() {
        QTemporaryDir dir;
        const QString photo = writeFile(dir, "A.JPG", tifftest::jpeg(3000, 2000));
        const auto first = PreviewStore::get(dir.path(), photo, kPhotoId, 1024);
        QVERIFY(first);
        const auto second = PreviewStore::get(dir.path(), photo, kPhotoId, 1024);
        QVERIFY(second);
        QVERIFY(second->fromCache);
        QCOMPARE(second->jpeg, first->jpeg);
    }

    void changedPhotoIsRedone() {
        QTemporaryDir dir;
        const QString photo = writeFile(dir, "A.JPG", tifftest::jpeg(3000, 2000));
        QVERIFY(PreviewStore::get(dir.path(), photo, kPhotoId, 1024));
        writeFile(dir, "A.JPG", tifftest::jpeg(2000, 3000));
        QFile file(photo);
        QVERIFY(file.open(QIODevice::ReadWrite));
        QVERIFY(file.setFileTime(QDateTime::currentDateTime().addSecs(60),
                                 QFileDevice::FileModificationTime));
        file.close();
        const auto again = PreviewStore::get(dir.path(), photo, kPhotoId, 1024);
        QVERIFY(again);
        QVERIFY(!again->fromCache);
        QCOMPARE(sizeOf(again->jpeg), QSize(682, 1024));
    }

    void refusesOtherSizesAndHostileIds_data() {
        QTest::addColumn<QString>("photoId");
        QTest::addColumn<int>("size");
        QTest::newRow("tamaño") << QString(kPhotoId) << 512;
        QTest::newRow("subir carpeta") << QStringLiteral("../x") << 1024;
        QTest::newRow("barra") << QStringLiteral("a/b") << 1024;
        QTest::newRow("vacío") << QString() << 1024;
    }
    void refusesOtherSizesAndHostileIds() {
        QFETCH(QString, photoId);
        QFETCH(int, size);
        QTemporaryDir dir;
        const QString photo = writeFile(dir, "A.JPG", tifftest::jpeg(3000, 2000));
        QVERIFY(!PreviewStore::get(dir.path(), photo, photoId, size));
        QVERIFY(!QDir(dir.filePath(".tetherstudio/previews")).exists()
                || QDir(dir.filePath(".tetherstudio/previews")).isEmpty());
    }

    void brokenPhotoIsAnError() {
        QTemporaryDir dir;
        const QString photo = writeFile(dir, "A.JPG", QByteArray("no es una foto"));
        QVERIFY(!PreviewStore::get(dir.path(), photo, kPhotoId, 1024));
    }
};

QTEST_GUILESS_MAIN(TstPreviewStore)
#include "tst_preview_store.moc"

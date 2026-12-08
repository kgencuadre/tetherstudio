#include <libexif/exif-data.h>
#include <libexif/exif-utils.h>

#include <QtTest>
#include <cstring>

#include "TiffBuilder.h"
#include "core/media/ExifReader.h"

using namespace tetherstudio;

namespace {

// Construye un bloque EXIF con libexif (las pruebas no dependen de fotos reales).
class ExifFixture {
public:
    ExifFixture() : data_(exif_data_new()), mem_(exif_mem_new_default()) {
        exif_data_set_byte_order(data_, EXIF_BYTE_ORDER_INTEL);
    }
    ~ExifFixture() {
        exif_mem_unref(mem_);
        exif_data_unref(data_);
    }

    void ascii(ExifIfd ifd, ExifTag tag, const char* text) {
        ExifEntry* e = add(ifd, tag);
        const auto len = static_cast<unsigned int>(std::strlen(text) + 1);
        e->format = EXIF_FORMAT_ASCII;
        e->components = len;
        e->size = len;
        e->data = static_cast<unsigned char*>(exif_mem_alloc(mem_, len));
        std::memcpy(e->data, text, len);
        exif_entry_unref(e);
    }
    void rational(ExifIfd ifd, ExifTag tag, unsigned num, unsigned den) {
        ExifEntry* e = add(ifd, tag);
        e->format = EXIF_FORMAT_RATIONAL;
        e->components = 1;
        e->size = 8;
        e->data = static_cast<unsigned char*>(exif_mem_alloc(mem_, 8));
        exif_set_rational(e->data, EXIF_BYTE_ORDER_INTEL, ExifRational{num, den});
        exif_entry_unref(e);
    }
    void shortValue(ExifIfd ifd, ExifTag tag, ExifShort v) {
        ExifEntry* e = add(ifd, tag);
        e->format = EXIF_FORMAT_SHORT;
        e->components = 1;
        e->size = 2;
        e->data = static_cast<unsigned char*>(exif_mem_alloc(mem_, 2));
        exif_set_short(e->data, EXIF_BYTE_ORDER_INTEL, v);
        exif_entry_unref(e);
    }

    /// «Exif\0\0» + TIFF.
    QByteArray block() const {
        unsigned char* out = nullptr;
        unsigned int size = 0;
        exif_data_save_data(data_, &out, &size);
        QByteArray b(reinterpret_cast<const char*>(out), static_cast<qsizetype>(size));
        free(out);
        return b;
    }

    /// JPEG con el bloque EXIF en un segmento APP1 detrás del SOI.
    QByteArray jpeg() const {
        const QByteArray plain = tifftest::jpeg(640, 480);
        const QByteArray exif = block();
        QByteArray app1("\xFF\xE1", 2);
        const auto len = static_cast<quint16>(exif.size() + 2);
        app1.append(char(len >> 8));
        app1.append(char(len & 0xFF));
        app1 += exif;
        return plain.left(2) + app1 + plain.mid(2);
    }

private:
    ExifEntry* add(ExifIfd ifd, ExifTag tag) {
        ExifEntry* e = exif_entry_new_mem(mem_);
        e->tag = tag;
        exif_content_add_entry(data_->ifd[ifd], e);
        return e;
    }

    ExifData* data_;
    ExifMem* mem_;
};

ExifFixture sampleFixture() {
    ExifFixture f;
    f.ascii(EXIF_IFD_0, EXIF_TAG_MODEL, "ILCE-7C");
    f.shortValue(EXIF_IFD_0, EXIF_TAG_ORIENTATION, 6);
    f.rational(EXIF_IFD_EXIF, EXIF_TAG_EXPOSURE_TIME, 1, 250);
    f.rational(EXIF_IFD_EXIF, EXIF_TAG_FNUMBER, 28, 10);
    f.shortValue(EXIF_IFD_EXIF, EXIF_TAG_ISO_SPEED_RATINGS, 400);
    f.rational(EXIF_IFD_EXIF, EXIF_TAG_FOCAL_LENGTH, 85, 1);
    f.ascii(EXIF_IFD_EXIF, static_cast<ExifTag>(0xA434), "FE 85mm F1.8");
    f.ascii(EXIF_IFD_EXIF, EXIF_TAG_DATE_TIME_ORIGINAL, "2026:11:27 10:15:30");
    return f;
}

QString writeFile(const QTemporaryDir& dir, const QString& name, const QByteArray& data) {
    const QString path = dir.filePath(name);
    QFile f(path);
    if (f.open(QIODevice::WriteOnly)) f.write(data);
    return path;
}

}  // namespace

class TstExifReader : public QObject {
    Q_OBJECT

private slots:
    void readsJpegExif() {
        QTemporaryDir dir;
        const QString path = writeFile(dir, "A.JPG", sampleFixture().jpeg());
        const auto r = ExifReader::read(path);
        QVERIFY2(r.has_value(), qPrintable(r ? QString() : r.error()));
        QCOMPARE(r->model, QString("ILCE-7C"));
        QCOMPARE(r->lens, QString("FE 85mm F1.8"));
        QCOMPARE(r->iso, 400);
        QCOMPARE(r->orientation, 6);
        QVERIFY(qFuzzyCompare(r->exposureSeconds, 1.0 / 250));
        QVERIFY(qFuzzyCompare(r->fNumber, 2.8));
        QVERIFY(qFuzzyCompare(r->focalLength, 85.0));
        QCOMPARE(r->takenAt, QDateTime(QDate(2026, 11, 27), QTime(10, 15, 30)));
    }

    void readsTiffBasedRaw() {
        QTemporaryDir dir;
        const QByteArray tiff = sampleFixture().block().mid(6);  // sin «Exif\0\0»
        const QString path = writeFile(dir, "A.ARW", tiff);
        const auto r = ExifReader::read(path);
        QVERIFY2(r.has_value(), qPrintable(r ? QString() : r.error()));
        QCOMPARE(r->model, QString("ILCE-7C"));
        QCOMPARE(r->iso, 400);
    }

    void formatsForDisplay_data() {
        QTest::addColumn<double>("exposure");
        QTest::addColumn<QString>("text");
        QTest::newRow("fraction") << 1.0 / 250 << "1/250 s";
        QTest::newRow("slow fraction") << 1.0 / 3 << "1/3 s";
        QTest::newRow("one second") << 1.0 << "1 s";
        QTest::newRow("long") << 2.5 << "2.5 s";
        QTest::newRow("none") << 0.0 << "";
    }
    void formatsForDisplay() {
        QFETCH(double, exposure);
        QFETCH(QString, text);
        ExifInfo info;
        info.exposureSeconds = exposure;
        QCOMPARE(info.exposureText(), text);
    }

    void otherFormatting() {
        ExifInfo info;
        info.fNumber = 2.8;
        info.iso = 400;
        info.focalLength = 85;
        QCOMPARE(info.apertureText(), QString("f/2.8"));
        QCOMPARE(info.isoText(), QString("ISO 400"));
        QCOMPARE(info.focalText(), QString("85 mm"));
        info.fNumber = 8;
        QCOMPARE(info.apertureText(), QString("f/8"));
        ExifInfo empty;
        QVERIFY(empty.apertureText().isEmpty());
        QVERIFY(empty.isoText().isEmpty());
        QVERIFY(empty.focalText().isEmpty());
    }

    void absurdValuesDoNotOverflow() {
        ExifInfo info;
        info.exposureSeconds = 1.0 / 4294967295.0;
        QCOMPARE(info.exposureText(), QString("1/4294967295 s"));
        info.focalLength = 4.0e9;
        QCOMPARE(info.focalText(), QString("4000000000 mm"));
    }

    void fileWithoutExifIsAnErrorButNotACrash() {
        QTemporaryDir dir;
        const QString plain = writeFile(dir, "P.JPG", tifftest::jpeg(10, 10));
        QVERIFY(!ExifReader::read(plain).has_value());
        QVERIFY(!ExifReader::read(dir.filePath("nada.JPG")).has_value());
        const QString junk = writeFile(dir, "J.ARW", "basura");
        QVERIFY(!ExifReader::read(junk).has_value());
        // Solo «MM» sin la marca TIFF completa no pasa a libexif.
        const QString mm = writeFile(dir, "M.ARW", "MMxxxxxxxxxxxxxx");
        QVERIFY(!ExifReader::read(mm).has_value());
        QVERIFY(!ExifReader::read(dir.path()).has_value());  // una carpeta no es un archivo
    }
};

QTEST_GUILESS_MAIN(TstExifReader)
#include "tst_exif_reader.moc"

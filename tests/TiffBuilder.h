#pragma once

// Construye archivos TIFF mínimos para las pruebas (TIFF 6.0, especificación
// pública). Sirve para simular un RAW con JPEG de vista previa incrustado.

#include <QBuffer>
#include <QByteArray>
#include <QImage>
#include <QVector>
#include <QtEndian>

namespace tifftest {

inline QByteArray jpeg(int w, int h, QColor color = QColor(180, 140, 90)) {
    QImage img(w, h, QImage::Format_RGB32);
    img.fill(color);
    QByteArray out;
    QBuffer b(&out);
    b.open(QIODevice::WriteOnly);
    img.save(&b, "JPG", 80);
    return out;
}

struct Entry {
    quint16 tag;
    quint16 type;  // 3 = SHORT, 4 = LONG, 13 = IFD
    quint32 count;
    quint32 value;
};

class Builder {
public:
    explicit Builder(bool bigEndian = false) : big_(bigEndian) {
        data_ += big_ ? "MM" : "II";
        put16(42);
        put32(0);  // offset del primer IFD, se rellena después
    }

    /// Añade un bloque de datos al final y devuelve su offset.
    quint32 blob(const QByteArray& bytes) {
        const auto offset = static_cast<quint32>(data_.size());
        data_ += bytes;
        if (data_.size() % 2) data_ += '\0';
        return offset;
    }

    /// Escribe un IFD y devuelve su offset. `next` = offset del siguiente (0 = fin).
    quint32 ifd(const QVector<Entry>& entries, quint32 next = 0) {
        const auto offset = static_cast<quint32>(data_.size());
        put16(static_cast<quint16>(entries.size()));
        for (const Entry& e : entries) {
            put16(e.tag);
            put16(e.type);
            put32(e.count);
            if (e.type == 3 && e.count == 1) {
                put16(static_cast<quint16>(e.value));
                put16(0);
            } else {
                put32(e.value);
            }
        }
        put32(next);
        return offset;
    }

    void setFirstIfd(quint32 offset) { patch32(4, offset); }
    void patchNext(quint32 ifdOffset, int entryCount, quint32 next) {
        patch32(ifdOffset + 2 + static_cast<quint32>(entryCount) * 12, next);
    }

    QByteArray bytes() const { return data_; }

private:
    void put16(quint16 v) {
        char b[2];
        if (big_)
            qToBigEndian(v, b);
        else
            qToLittleEndian(v, b);
        data_.append(b, 2);
    }
    void put32(quint32 v) {
        char b[4];
        if (big_)
            qToBigEndian(v, b);
        else
            qToLittleEndian(v, b);
        data_.append(b, 4);
    }
    void patch32(quint32 at, quint32 v) {
        char b[4];
        if (big_)
            qToBigEndian(v, b);
        else
            qToLittleEndian(v, b);
        data_.replace(static_cast<qsizetype>(at), 4, b, 4);
    }

    bool big_;
    QByteArray data_;
};

/// RAW simulado: IFD0 con vista previa grande y IFD1 con miniatura pequeña.
inline QByteArray fakeRaw(bool bigEndian = false, QSize preview = {1616, 1080}) {
    Builder t(bigEndian);
    const QByteArray big = jpeg(preview.width(), preview.height());
    const QByteArray small = jpeg(160, 120, Qt::gray);
    const quint32 bigAt = t.blob(big);
    const quint32 smallAt = t.blob(small);
    const quint32 ifd1 = t.ifd({{0x0201, 4, 1, smallAt}, {0x0202, 4, 1, quint32(small.size())}});
    const quint32 ifd0 = t.ifd(
        {{0x0112, 3, 1, 1}, {0x0201, 4, 1, bigAt}, {0x0202, 4, 1, quint32(big.size())}}, ifd1);
    t.setFirstIfd(ifd0);
    return t.bytes();
}

}  // namespace tifftest

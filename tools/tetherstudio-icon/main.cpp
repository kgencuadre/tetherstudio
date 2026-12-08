// tetherstudio-icon: dibuja el icono de la app (iris dorado sobre negro cálido)
// en todos los tamaños de un .iconset de macOS, un PNG de 512 para Linux y un .ico
// para el .exe de Windows (se genera en la Mac: ver packaging/windows/tetherstudio.rc).
//
//   tetherstudio-icon CARPETA_DE_SALIDA

#include <QBuffer>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QImage>
#include <QPainter>
#include <QPainterPath>
#include <QtMath>
#include <cstdio>

namespace {

const QColor kBlack(0x0B, 0x0B, 0x0C);
const QColor kGold(0xC9, 0xA2, 0x4B);
const QColor kCream(0xF5, 0xF1, 0xE8);

QImage draw(int size) {
    QImage img(size, size, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing);
    const qreal s = size;

    // Fondo: cuadrado redondeado de macOS (márgenes de la plantilla de Apple, ~10 %).
    const QRectF tile(s * 0.1, s * 0.1, s * 0.8, s * 0.8);
    QLinearGradient bg(tile.topLeft(), tile.bottomRight());
    bg.setColorAt(0, QColor(0x1A, 0x18, 0x15));
    bg.setColorAt(1, kBlack);
    p.setPen(Qt::NoPen);
    p.setBrush(bg);
    p.drawRoundedRect(tile, s * 0.18, s * 0.18);

    // Iris: seis láminas como cuerdas tangentes a la apertura central.
    const QPointF c = tile.center();
    const qreal outer = s * 0.27;
    const qreal inner = s * 0.10;
    QPen gold(kGold, std::max(1.0, s * 0.018));
    gold.setCapStyle(Qt::RoundCap);
    p.setPen(gold);
    p.setBrush(Qt::NoBrush);
    p.drawEllipse(c, outer, outer);
    for (int i = 0; i < 6; ++i) {
        const qreal a = qDegreesToRadians(60.0 * i + 15.0);
        // Punto de tangencia en la apertura y recta perpendicular hasta el anillo.
        const QPointF t = c + QPointF(qCos(a), qSin(a)) * inner;
        const QPointF dir(-qSin(a), qCos(a));
        const qreal reach = std::sqrt(outer * outer - inner * inner);
        p.drawLine(t, t + dir * reach);
    }
    // Punto de luz crema en el centro.
    p.setPen(Qt::NoPen);
    p.setBrush(kCream);
    p.drawEllipse(c, s * 0.022, s * 0.022);
    return img;
}

// .ico con una imagen PNG por tamaño (válido desde Windows Vista). En el directorio,
// ancho y alto 0 significan 256.
bool writeIco(const QString& path) {
    const QList<int> sizes{16, 24, 32, 48, 64, 128, 256};
    QList<QByteArray> images;
    for (int size : sizes) {
        QByteArray png;
        QBuffer buffer(&png);
        buffer.open(QIODevice::WriteOnly);
        if (!draw(size).save(&buffer, "PNG")) return false;
        images.append(png);
    }
    constexpr int kHeaderBytes = 6;
    constexpr int kEntryBytes = 16;
    constexpr quint16 kTypeIcon = 1;
    constexpr quint16 kBitsPerPixel = 32;
    QByteArray ico;
    auto put16 = [&ico](quint16 v) { ico.append(char(v & 0xFF)).append(char(v >> 8)); };
    auto put32 = [&put16](quint32 v) {
        put16(quint16(v & 0xFFFF));
        put16(quint16(v >> 16));
    };
    put16(0);
    put16(kTypeIcon);
    put16(quint16(sizes.size()));
    quint32 offset = quint32(kHeaderBytes + kEntryBytes * sizes.size());
    for (qsizetype i = 0; i < sizes.size(); ++i) {
        const char side = char(sizes[i] >= 256 ? 0 : sizes[i]);
        ico.append(side).append(side).append(char(0)).append(char(0));  // sin paleta
        put16(1);                                                       // planos
        put16(kBitsPerPixel);
        put32(quint32(images[i].size()));
        put32(offset);
        offset += quint32(images[i].size());
    }
    for (const QByteArray& png : images) ico.append(png);
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(ico) == ico.size();
}

}  // namespace

int main(int argc, char** argv) {
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QGuiApplication app(argc, argv);
    if (argc < 2) {
        std::fprintf(stderr, "uso: tetherstudio-icon CARPETA\n");
        return 1;
    }
    const QDir out(QString::fromLocal8Bit(argv[1]));
    const QString iconset = out.filePath(QStringLiteral("TetherStudio.iconset"));
    QDir().mkpath(iconset);
    for (int base : {16, 32, 128, 256, 512}) {
        draw(base).save(QStringLiteral("%1/icon_%2x%2.png").arg(iconset).arg(base));
        draw(base * 2).save(QStringLiteral("%1/icon_%2x%2@2x.png").arg(iconset).arg(base));
    }
    draw(512).save(out.filePath(QStringLiteral("tetherstudio.png")));
    if (!writeIco(out.filePath(QStringLiteral("tetherstudio.ico")))) {
        std::fprintf(stderr, "no se pudo escribir tetherstudio.ico\n");
        return 1;
    }
    std::printf("%s\n", qPrintable(iconset));
    return 0;
}

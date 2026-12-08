#include "app/AppIcons.h"

#include <QFontDatabase>
#include <QPainter>
#include <QPainterPath>
#include <QtMath>
#include <algorithm>

namespace tetherstudio::AppIcons {

namespace {

const QColor kBlack(0x0B, 0x0B, 0x0C);
const QColor kGold(0xC9, 0xA2, 0x4B);
const QColor kCream(0xF5, 0xF1, 0xE8);
const QColor kIvory(0xE6, 0xDC, 0xC3);

QRectF tile(qreal s) { return QRectF(s * 0.1, s * 0.1, s * 0.8, s * 0.8); }

void background(QPainter& p, qreal s, const QColor& a, const QColor& b) {
    QLinearGradient g(tile(s).topLeft(), tile(s).bottomRight());
    g.setColorAt(0, a);
    g.setColorAt(1, b);
    p.setPen(Qt::NoPen);
    p.setBrush(g);
    p.drawRoundedRect(tile(s), s * 0.18, s * 0.18);
}

void iris(QPainter& p, qreal s, const QColor& line, const QColor& dot, int blades = 6) {
    const QPointF c = tile(s).center();
    const qreal outer = s * 0.27, inner = s * 0.10;
    QPen pen(line, std::max(1.0, s * 0.018));
    pen.setCapStyle(Qt::RoundCap);
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);
    p.drawEllipse(c, outer, outer);
    for (int i = 0; i < blades; ++i) {
        const qreal a = qDegreesToRadians(360.0 / blades * i + 15.0);
        const QPointF t = c + QPointF(qCos(a), qSin(a)) * inner;
        const QPointF dir(-qSin(a), qCos(a));
        p.drawLine(t, t + dir * std::sqrt(outer * outer - inner * inner));
    }
    p.setPen(Qt::NoPen);
    p.setBrush(dot);
    p.drawEllipse(c, s * 0.022, s * 0.022);
}

void letters(QPainter& p, qreal s, const QString& text, const QColor& color, qreal scale) {
    const QStringList families = QFontDatabase::families();
    QFont f(families.contains(QStringLiteral("Cormorant Garamond"))
                ? QStringLiteral("Cormorant Garamond")
                : QStringLiteral("Georgia"));
    f.setPixelSize(int(s * scale));
    f.setWeight(QFont::Medium);
    p.setFont(f);
    p.setPen(color);
    p.drawText(tile(s), Qt::AlignCenter, text);
}

}  // namespace

QImage draw(int variant, int size) {
    const int v = std::clamp(variant, 1, kCount);
    QImage img(size, size, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);
    const qreal s = size;
    switch (v) {
        case 1:
            background(p, s, QColor(0x1A, 0x18, 0x15), kBlack);
            iris(p, s, kGold, kCream);
            break;
        case 2:
            background(p, s, QColor(0x1A, 0x18, 0x15), kBlack);
            iris(p, s, kCream, kGold);
            break;
        case 3:
            background(p, s, QColor(0xD8, 0xB4, 0x62), kGold);
            iris(p, s, kBlack, kBlack);
            break;
        case 4:
            background(p, s, QColor(0x1A, 0x18, 0x15), kBlack);
            letters(p, s, QStringLiteral("T"), kGold, 0.52);
            break;
        case 5:
            background(p, s, QColor(0x1A, 0x18, 0x15), kBlack);
            letters(p, s, QStringLiteral("TS"), kCream, 0.40);
            break;
        case 6:
            background(p, s, kIvory, QColor(0xCF, 0xC3, 0xA5));
            iris(p, s, kBlack, kGold);
            break;
        case 7: {  // marco de diapositiva
            background(p, s, QColor(0x1A, 0x18, 0x15), kBlack);
            QPen pen(kGold, s * 0.02);
            p.setPen(pen);
            p.setBrush(Qt::NoBrush);
            const QRectF r = tile(s).adjusted(s * 0.16, s * 0.24, -s * 0.16, -s * 0.24);
            p.drawRoundedRect(r, s * 0.02, s * 0.02);
            p.drawRect(r.adjusted(s * 0.06, s * 0.05, -s * 0.06, -s * 0.05));
            break;
        }
        case 8: {  // anillos de objetivo
            background(p, s, QColor(0x1A, 0x18, 0x15), kBlack);
            const QPointF c = tile(s).center();
            for (int i = 0; i < 4; ++i) {
                p.setPen(QPen(i % 2 ? kCream : kGold, s * 0.014));
                p.setBrush(Qt::NoBrush);
                p.drawEllipse(c, s * (0.28 - i * 0.06), s * (0.28 - i * 0.06));
            }
            break;
        }
        case 9:
            background(p, s, QColor(0x1A, 0x18, 0x15), kBlack);
            iris(p, s, kGold, kCream, 8);
            break;
        case 10:
            background(p, s, QColor(0x1A, 0x18, 0x15), kBlack);
            letters(p, s, QStringLiteral("K"), kGold, 0.52);
            break;
    }
    return img;
}

QIcon icon(int variant) {
    QIcon out;
    for (int size : {16, 32, 64, 128, 256, 512})
        out.addPixmap(QPixmap::fromImage(draw(variant, size)));
    return out;
}

QImage Provider::requestImage(const QString& id, QSize* size, const QSize& requestedSize) {
    constexpr int kDefaultEdge = 128, kMinEdge = 16, kMaxEdge = 1024;
    const int edge = std::clamp(requestedSize.width() > 0 ? requestedSize.width() : kDefaultEdge,
                                kMinEdge, kMaxEdge);
    QImage img = draw(id.toInt(), edge);
    if (size) *size = img.size();
    return img;
}

}  // namespace tetherstudio::AppIcons

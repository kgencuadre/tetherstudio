#include "core/session/NumberingGap.h"

#include <QRegularExpression>

namespace tetherstudio {

namespace {

struct Numbered {
    QString prefix;
    qsizetype width = 0;
    qint64 number = 0;
};

// «DSC09871.JPG» → DSC, 5 cifras, 9871. Las copias «DSC09871-2» no cuentan.
std::optional<Numbered> parse(const QString& file) {
    static const QRegularExpression pattern(QStringLiteral("^(.*?)(\\d{4,9})(\\.[^.]*)?$"));
    const QRegularExpressionMatch m = pattern.match(file);
    if (!m.hasMatch()) return std::nullopt;
    return Numbered{m.captured(1), m.capturedLength(2), m.captured(2).toLongLong()};
}

QString nameFor(const Numbered& base, qint64 number) {
    return base.prefix + QString::number(number).rightJustified(base.width, QLatin1Char('0'));
}

}  // namespace

std::optional<MissingPhotos> findNumberingGap(const QString& previous, const QString& next) {
    const auto before = parse(previous);
    const auto after = parse(next);
    if (!before || !after) return std::nullopt;
    if (before->prefix != after->prefix || before->width != after->width) return std::nullopt;
    if (after->number <= before->number + 1) return std::nullopt;
    return MissingPhotos{{},
                         nameFor(*after, before->number + 1),
                         nameFor(*after, after->number - 1),
                         int(after->number - before->number - 1)};
}

bool hasCameraNumber(const QString& file) { return parse(file).has_value(); }

QString describeMissing(const MissingPhotos& missing) {
    const QString range = missing.first == missing.last
                              ? missing.first
                              : QStringLiteral("%1–%2").arg(missing.first, missing.last);
    const QString from =
        missing.camera.isEmpty() ? QString() : QStringLiteral(" de %1").arg(missing.camera);
    if (missing.count == 1)
        return QStringLiteral("Falta 1 foto%1 (%2): quedó en la tarjeta de la cámara")
            .arg(from, range);
    return QStringLiteral("Faltan %1 fotos%2 (%3): quedaron en la tarjeta de la cámara")
        .arg(QString::number(missing.count), from, range);
}

}  // namespace tetherstudio

#include "core/update/Version.h"

#include <QStringList>
#include <array>

namespace tetherstudio::update {

namespace {

constexpr qsizetype kMaxParts = 3;
/// Cada parte, como mucho seis cifras: de sobra para una versión y sin desbordes.
constexpr qsizetype kMaxDigits = 6;

bool isNumber(const QString& part) {
    if (part.isEmpty() || part.size() > kMaxDigits) return false;
    for (const QChar c : part)
        if (c < u'0' || c > u'9') return false;
    return true;
}

}  // namespace

Result<Version> Version::parse(const QString& text) {
    QString body = text.trimmed();
    if (body.startsWith(u'v', Qt::CaseInsensitive)) body = body.mid(1);
    const QStringList parts = body.split(u'.');
    if (parts.size() > kMaxParts)
        return fail(QStringLiteral("Versión con más de tres partes: «%1»").arg(text));
    std::array<int, kMaxParts> numbers{};
    for (qsizetype i = 0; i < parts.size(); ++i) {
        if (!isNumber(parts.at(i)))
            return fail(QStringLiteral("Versión no válida: «%1»").arg(text));
        numbers.at(size_t(i)) = parts.at(i).toInt();
    }
    return Version{numbers[0], numbers[1], numbers[2]};
}

QString Version::toString() const {
    return QStringLiteral("%1.%2.%3").arg(major).arg(minor).arg(patch);
}

}  // namespace tetherstudio::update

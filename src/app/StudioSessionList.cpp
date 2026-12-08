#include "StudioSessionList.h"

#include <QDateTime>
#include <QStringList>
#include <QVariantMap>
#include <algorithm>

namespace tetherstudio {

namespace {

/// Minúsculas y sin acentos: «José» y «jose» son lo mismo al buscar.
QString folded(const QString& text) {
    QString out;
    for (const QChar c : text.normalized(QString::NormalizationForm_D))
        if (c.category() != QChar::Mark_NonSpacing) out += c.toCaseFolded();
    return out;
}

bool matches(const QString& name, const QStringList& words) {
    const QString hay = folded(name);
    return std::ranges::all_of(words, [&hay](const QString& w) { return hay.contains(w); });
}

}  // namespace

QVariantList studioSessionList(const QVariantList& peers, const QString& query, const QString& host) {
    const QStringList words = folded(query).split(QLatin1Char(' '), Qt::SkipEmptyParts);
    QVariantList rows;
    for (const QVariant& p : peers) {
        const QVariantMap peer = p.toMap();
        if (!peer.value(QStringLiteral("online")).toBool()) continue;
        const QString peerHost = peer.value(QStringLiteral("host")).toString();
        if (!host.isEmpty() && peerHost != host) continue;
        for (const QVariant& s : peer.value(QStringLiteral("sessions")).toList()) {
            QVariantMap row = s.toMap();
            if (!matches(row.value(QStringLiteral("name")).toString(), words)) continue;
            row.insert(QStringLiteral("host"), peerHost);
            row.insert(QStringLiteral("stationName"), peer.value(QStringLiteral("name")));
            row.insert(QStringLiteral("stationColor"), peer.value(QStringLiteral("color")));
            rows << row;
        }
    }
    const auto when = [](const QVariant& v) {
        return QDateTime::fromString(v.toMap().value(QStringLiteral("createdAt")).toString(), Qt::ISODate);
    };
    std::ranges::stable_sort(rows, [&when](const QVariant& a, const QVariant& b) { return when(a) > when(b); });
    return rows;
}

}  // namespace tetherstudio

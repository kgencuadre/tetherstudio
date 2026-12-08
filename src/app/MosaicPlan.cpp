#include "app/MosaicPlan.h"

#include <QVariantMap>
#include <algorithm>

#include "app/PhotoModel.h"

namespace tetherstudio::mosaic {

namespace {

QVariantMap slide(const SessionSummary& s, const QStringList& files, const QString& kind) {
    QStringList sources;
    for (const QString& f : files) sources << PhotoModel::sourceFor(f);
    return {{QStringLiteral("name"), s.name},
            {QStringLiteral("photoCount"), s.photoCount},
            {QStringLiteral("kind"), kind},
            {QStringLiteral("sources"), sources}};
}

// Por vueltas: la primera página de cada sesión, luego la segunda, y así.
void appendInTurns(QVariantList& out, const QVector<SessionSummary>& sessions,
                   QStringList SessionSummary::* files, const QString& kind, qsizetype tiles) {
    bool more = true;
    for (qsizetype start = 0; more; start += tiles) {
        more = false;
        for (const SessionSummary& s : sessions) {
            const QStringList& all = s.*files;
            if (!s.error.isEmpty() || start >= all.size()) continue;
            out << slide(s, all.mid(start, tiles), kind);
            more = true;
        }
    }
}

// `count` fotos repartidas por toda la lista, no las primeras.
QStringList spread(const QStringList& files, qsizetype count) {
    if (files.size() <= count) return files;
    QStringList out;
    for (qsizetype i = 0; i < count; ++i) out << files.at(i * files.size() / count);
    return out;
}

}  // namespace

QVariantList plan(const QVector<SessionSummary>& sessions, qsizetype tiles) {
    tiles = std::max<qsizetype>(1, tiles);
    QVariantList out;
    appendInTurns(out, sessions, &SessionSummary::starredFiles, QStringLiteral("stars"), tiles);
    appendInTurns(out, sessions, &SessionSummary::unratedPickedFiles, QStringLiteral("picked"),
                  tiles);
    if (!out.isEmpty()) return out;
    for (const SessionSummary& s : sessions) {
        if (out.size() >= kRecentSessions) break;
        if (s.error.isEmpty() && !s.sampleFiles.isEmpty())
            out << slide(s, spread(s.sampleFiles, tiles), QStringLiteral("recent"));
    }
    return out;
}

}  // namespace tetherstudio::mosaic

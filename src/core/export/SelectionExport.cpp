#include "core/export/SelectionExport.h"

#include <QSet>
#include <QStringList>

namespace tetherstudio::SelectionExport {

namespace {

QString stemOf(const QString& file) {
    const qsizetype dot = file.lastIndexOf(QLatin1Char('.'));
    return dot > 0 ? file.left(dot) : file;
}

QStringList namesFor(const QString& file, Extension extension) {
    const QString stem = stemOf(file);
    switch (extension) {
        case Extension::Original: return {file};
        case Extension::None: return {stem};
        case Extension::Jpg: return {stem + QStringLiteral(".JPG")};
        case Extension::Arw: return {stem + QStringLiteral(".ARW")};
        case Extension::JpgAndArw:
            return {stem + QStringLiteral(".JPG"), stem + QStringLiteral(".ARW")};
    }
    return {file};
}

bool usesRating(PhotoFilter filter) {
    return filter == PhotoFilter::Rated || filter == PhotoFilter::PickedAndRated;
}

}  // namespace

QString build(const Session& session, const Options& options) {
    QStringList names;
    QSet<QString> seen;
    for (const Photo& photo : session.filtered(options.filter)) {
        if (usesRating(options.filter) && photo.rating < options.minRating) continue;
        for (const QString& name : namesFor(photo.file, options.extension)) {
            if (seen.contains(name)) continue;
            seen.insert(name);
            names << name;
        }
    }
    if (names.isEmpty()) return {};
    if (options.format == Format::Comma) return names.join(QStringLiteral(", "));
    return names.join(QLatin1Char('\n')) + QLatin1Char('\n');
}

}  // namespace tetherstudio::SelectionExport

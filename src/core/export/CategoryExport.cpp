#include "core/export/CategoryExport.h"

namespace tetherstudio::CategoryExport {

namespace {

QStringList namesOf(const Photo& photo, Naming naming, int position) {
    const qsizetype dot = photo.file.lastIndexOf(QLatin1Char('.'));
    const QString stem = dot > 0 ? photo.file.left(dot) : photo.file;
    switch (naming) {
        case Naming::Bare: return {stem};
        case Naming::Arw: return {stem + QStringLiteral(".ARW")};
        case Naming::Jpg: return {stem + QStringLiteral(".JPG")};
        case Naming::Both: return {stem + QStringLiteral(".JPG"), stem + QStringLiteral(".ARW")};
        case Naming::NumberOnly:
            return {QString::number(Session::numberFromName(photo.file, position))};
    }
    return {photo.file};
}

QString joined(const QStringList& names, Separator separator) {
    return separator == Separator::Comma ? names.join(QStringLiteral(", ")) + QLatin1Char('\n')
                                         : names.join(QLatin1Char('\n')) + QLatin1Char('\n');
}

struct Category {
    QString title;
    PhotoFilter filter;
};

QVector<Category> categoriesOf(const Options& o) {
    QVector<Category> out;
    if (o.picked) out.push_back({QStringLiteral("Elegidas"), PhotoFilter::Picked});
    for (int stars = Session::kMaxRating; stars >= 1; --stars)
        if (o.stars.contains(stars))
            out.push_back({QStringLiteral("★%1").arg(stars),
                           static_cast<PhotoFilter>(int(PhotoFilter::Stars1) + stars - 1)});
    return out;
}

}  // namespace

QString build(const Session& session, const Options& o) {
    const auto& photos = session.photos();
    const QVector<Category> categories = categoriesOf(o);
    QStringList blocks;

    if (o.grouping == Grouping::ByCategory) {
        for (const Category& c : categories) {
            QStringList names;
            int count = 0;
            for (qsizetype i = 0; i < photos.size(); ++i) {
                if (!Session::matches(photos.at(i), c.filter)) continue;
                ++count;
                names << namesOf(photos.at(i), o.naming, int(i) + 1);
            }
            if (count == 0) continue;
            blocks << QStringLiteral("%1 (%2)\n").arg(c.title).arg(count) +
                          joined(names, o.separator);
        }
    } else {
        // Una sola lista, en orden de llegada: cada foto una vez aunque esté en varias categorías.
        QStringList names;
        for (qsizetype i = 0; i < photos.size(); ++i) {
            const bool wanted = std::any_of(
                categories.cbegin(), categories.cend(),
                [&](const Category& c) { return Session::matches(photos.at(i), c.filter); });
            if (wanted) names << namesOf(photos.at(i), o.naming, int(i) + 1);
        }
        if (!names.isEmpty()) blocks << joined(names, o.separator);
    }

    if (!o.header.isEmpty()) blocks.prepend(o.header + QLatin1Char('\n'));
    if (!o.footer.isEmpty()) blocks.append(o.footer + QLatin1Char('\n'));
    return blocks.join(QLatin1Char('\n'));
}

}  // namespace tetherstudio::CategoryExport

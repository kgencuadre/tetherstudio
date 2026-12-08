#include "core/session/Session.h"

#include <algorithm>

namespace tetherstudio {

bool Session::addPhoto(const QString& file, const QDateTime& arrivedAt) {
    if (file.isEmpty() || index_.contains(file)) return false;
    index_.insert(file, photos_.size());
    photos_.push_back(Photo{file, arrivedAt});
    return true;
}

bool Session::removePhoto(const QString& file) {
    const auto it = index_.constFind(file);
    if (it == index_.constEnd()) return false;
    photos_.removeAt(*it);
    reindex();
    return true;
}

bool Session::setRating(const QString& file, int rating) {
    Photo* p = find(file);
    if (!p) return false;
    p->rating = std::clamp(rating, 0, kMaxRating);
    return true;
}

bool Session::setPicked(const QString& file, bool picked) {
    Photo* p = find(file);
    if (!p) return false;
    p->picked = picked;
    return true;
}

bool Session::togglePicked(const QString& file) {
    Photo* p = find(file);
    if (!p) return false;
    p->picked = !p->picked;
    return true;
}

bool Session::setRenderable(const QString& file, bool renderable) {
    Photo* p = find(file);
    if (!p) return false;
    p->renderable = renderable;
    return true;
}

bool Session::setCamera(const QString& file, const QString& cameraName) {
    Photo* p = find(file);
    if (!p) return false;
    p->camera = business::cleanName(cameraName);
    return true;
}

const Photo* Session::photo(const QString& file) const {
    const auto it = index_.constFind(file);
    return it == index_.constEnd() ? nullptr : &photos_.at(*it);
}

bool Session::matches(const Photo& photo, PhotoFilter filter) {
    switch (filter) {
        case PhotoFilter::All: return true;
        case PhotoFilter::Picked: return photo.picked;
        case PhotoFilter::Rated: return photo.rating > 0;
        case PhotoFilter::PickedAndRated: return photo.picked && photo.rating > 0;
        case PhotoFilter::PickedOrRated: return photo.picked || photo.rating > 0;
        case PhotoFilter::Stars1:
        case PhotoFilter::Stars2:
        case PhotoFilter::Stars3:
        case PhotoFilter::Stars4:
        case PhotoFilter::Stars5: return photo.rating == int(filter) - int(PhotoFilter::Stars1) + 1;
    }
    return false;
}

QVector<Photo> Session::filtered(PhotoFilter filter) const {
    QVector<Photo> out;
    std::copy_if(photos_.begin(), photos_.end(), std::back_inserter(out),
                 [filter](const Photo& p) { return matches(p, filter); });
    return out;
}

int Session::pickedCount() const {
    return static_cast<int>(
        std::count_if(photos_.begin(), photos_.end(), [](const Photo& p) { return p.picked; }));
}

int Session::countWithRating(int stars) const {
    return static_cast<int>(std::count_if(photos_.begin(), photos_.end(),
                                          [stars](const Photo& p) { return p.rating == stars; }));
}

int Session::ratedCount() const {
    return static_cast<int>(
        std::count_if(photos_.begin(), photos_.end(), [](const Photo& p) { return p.rating > 0; }));
}

Photo* Session::find(const QString& file) {
    const auto it = index_.constFind(file);
    return it == index_.constEnd() ? nullptr : &photos_[*it];
}

void Session::reindex() {
    index_.clear();
    for (qsizetype i = 0; i < photos_.size(); ++i) index_.insert(photos_.at(i).file, i);
}

int Session::numberFromName(const QString& file, int fallback) {
    const QString stem = file.left(
        file.lastIndexOf(QLatin1Char('.')) > 0 ? file.lastIndexOf(QLatin1Char('.')) : file.size());
    qsizetype end = stem.size();
    while (end > 0 && !stem.at(end - 1).isDigit()) --end;
    qsizetype start = end;
    while (start > 0 && stem.at(start - 1).isDigit()) --start;
    // Copias «DSC0042-2»: el número de la foto es el del nombre, no el del sufijo.
    // Solo si el sufijo es corto (1–2 cifras) y el número de delante, largo: así una
    // fecha «2024-05-01» no se confunde con una copia.
    if (start > 1 && stem.at(start - 1) == QLatin1Char('-') && end - start <= 2) {
        qsizetype e = start - 1;
        qsizetype b = e;
        while (b > 0 && stem.at(b - 1).isDigit()) --b;
        if (e - b >= 4) {
            start = b;
            end = e;
        }
    }
    if (start == end || end - start > 9) return fallback;
    return stem.mid(start, end - start).toInt();
}

}  // namespace tetherstudio

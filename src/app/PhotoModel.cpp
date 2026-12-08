#include "app/PhotoModel.h"

#include "core/session/SessionStore.h"

namespace tetherstudio {

PhotoModel::PhotoModel(QObject* parent) : QAbstractListModel(parent) {}

QString PhotoModel::sourceFor(const QString& path) {
    return QStringLiteral("image://photo/") +
           QString::fromLatin1(path.toUtf8().toBase64(QByteArray::Base64UrlEncoding |
                                                      QByteArray::OmitTrailingEquals));
}

QString PhotoModel::pathOf(const QString& file) const {
    return resolvePhotoPath(photosDir_, folder_.isEmpty() ? photosDir_ : folder_, file);
}

void PhotoModel::setSession(Session* session, const QString& photosDir, const QString& folder) {
    beginResetModel();
    session_ = session;
    photosDir_ = photosDir;
    folder_ = folder;
    const bool cameraReset = !cameraFilter_.isEmpty();
    cameraFilter_.clear();  // otra sesión empieza con todas las cámaras
    selected_.clear();  // cambiar de sesión descarta la selección
    undo_.clear();      // y el historial de deshacer
    rebuild();
    endResetModel();
    emit countsChanged();
    emit selectionChanged();
    if (cameraReset) emit filterChanged();
}

void PhotoModel::rebuild() {
    rows_.clear();
    if (!session_) return;
    const auto& photos = session_->photos();
    for (qsizetype i = 0; i < photos.size(); ++i)
        if (shows(photos.at(i))) rows_.push_back(i);
}

void PhotoModel::photoAppended() {
    if (!session_ || session_->photos().isEmpty()) return;
    const qsizetype index = session_->photos().size() - 1;
    if (shows(session_->photos().at(index))) {
        const int row = int(rows_.size());
        beginInsertRows({}, row, row);
        rows_.push_back(index);
        endInsertRows();
    }
    emit countsChanged();
}

void PhotoModel::marksMerged() {
    beginResetModel();
    rebuild();
    endResetModel();
    pruneSelection();
    emit countsChanged();
}

int PhotoModel::rowCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : int(rows_.size());
}

const Photo* PhotoModel::photoAt(int row) const {
    if (!session_ || row < 0 || row >= rows_.size()) return nullptr;
    return &session_->photos().at(rows_.at(row));
}

QVariant PhotoModel::data(const QModelIndex& index, int role) const {
    const Photo* p = photoAt(index.row());
    if (!p) return {};
    switch (role) {
        case Qt::DisplayRole:
        case FileRole: return p->file;
        case PathRole: return pathOf(p->file);
        case SourceRole: return sourceFor(pathOf(p->file));
        case NumberRole: return numberFromName(p->file, int(rows_.at(index.row())) + 1);
        case SelectedRole: return selected_.contains(p->file);
        case TimeRole: return p->arrivedAt.toLocalTime().toString(QStringLiteral("HH:mm"));
        case RatingRole: return p->rating;
        case PickedRole: return p->picked;
        case RenderableRole: return p->renderable;
        default: return {};
    }
}

QHash<int, QByteArray> PhotoModel::roleNames() const {
    return {{FileRole, "file"},        {PathRole, "path"},
            {SourceRole, "source"},    {NumberRole, "number"},
            {TimeRole, "time"},        {RatingRole, "rating"},
            {PickedRole, "picked"},    {RenderableRole, "renderable"},
            {SelectedRole, "selected"}};
}

int PhotoModel::total() const { return session_ ? int(session_->photos().size()) : 0; }
int PhotoModel::pickedCount() const { return session_ ? session_->pickedCount() : 0; }
int PhotoModel::ratedCount() const { return session_ ? session_->ratedCount() : 0; }

void PhotoModel::setFilter(int filter) {
    const auto f = static_cast<PhotoFilter>(std::clamp(filter, 0, int(Stars5)));
    if (f == filter_) return;
    beginResetModel();
    filter_ = f;
    rebuild();
    endResetModel();
    pruneSelection();  // una foto que el filtro oculta deja de estar seleccionada
    emit filterChanged();
    emit countsChanged();
}

QVariantMap PhotoModel::infoOf(const QString& file) const {
    const Photo* p = session_ ? session_->photo(file) : nullptr;
    if (!p) return {};
    const auto& photos = session_->photos();
    const auto pos = std::find_if(photos.cbegin(), photos.cend(),
                                  [&file](const Photo& x) { return x.file == file; }) -
                     photos.cbegin();
    return {{QStringLiteral("source"), sourceFor(pathOf(file))},
            {QStringLiteral("rating"), p->rating},
            {QStringLiteral("picked"), p->picked},
            {QStringLiteral("number"), numberFromName(file, int(pos) + 1)}};
}

void PhotoModel::rateFile(const QString& file, int stars) {
    const int row = rowOf(file);
    if (row >= 0) return rate(row, stars);
    const Photo* p = session_ ? session_->photo(file) : nullptr;
    if (!p) return;
    const int wanted = std::clamp(stars, 0, Session::kMaxRating);
    const int previous = p->rating;
    const bool removing = previous == wanted;
    if (removing && previous == 0) return;
    remember({file});
    session_->setRating(file, removing ? 0 : wanted);
    reconcile();
    noticeRating(removing ? previous : wanted, 1, removing, previous);
}

void PhotoModel::togglePickedFile(const QString& file) {
    const int row = rowOf(file);
    if (row >= 0) return togglePicked(row);
    if (!session_ || !session_->photo(file)) return;
    remember({file});
    session_->togglePicked(file);
    reconcile();
    noticePick(session_->photo(file)->picked, 1);
}

// Una foto oculta por el filtro cambió y puede volver a cumplirlo.
void PhotoModel::reconcile() {
    beginResetModel();
    rebuild();
    endResetModel();
    pruneSelection();
    emit countsChanged();
    emit edited();
}

void PhotoModel::remember(const QStringList& files) {
    QVector<Mark> step;
    for (const QString& f : files)
        if (const Photo* p = session_->photo(f)) step.push_back({f, p->rating, p->picked});
    undo_.push_back(std::move(step));
    if (undo_.size() > kUndoSteps) undo_.removeFirst();
}

void PhotoModel::undo() {
    if (!session_ || undo_.isEmpty()) return;
    const QVector<Mark> step = undo_.takeLast();
    for (const Mark& m : step) {
        session_->setRating(m.file, m.rating);
        session_->setPicked(m.file, m.picked);
    }
    // Lo deshecho puede volver a cumplir el filtro, o dejar de hacerlo.
    reconcile();
    emit selectionChanged();
}

QString PhotoModel::prefixOf(const QString& file) {
    QString name = file.startsWith(QLatin1Char('_')) ? file.mid(1) : file;
    qsizetype end = 0;
    while (end < name.size() && !name.at(end).isDigit() && name.at(end) != QLatin1Char('.')) ++end;
    return name.left(end);
}

QStringList PhotoModel::cameraPrefixes() const {
    if (!session_) return {};
    QStringList prefixes;
    for (const Photo& p : session_->photos()) {
        const QString prefix = prefixOf(p.file);
        if (!prefixes.contains(prefix)) prefixes << prefix;
    }
    prefixes.sort();
    return prefixes;
}

void PhotoModel::setCameraFilter(const QString& prefix) {
    if (prefix == cameraFilter_) return;
    beginResetModel();
    cameraFilter_ = prefix;
    rebuild();
    endResetModel();
    pruneSelection();
    emit filterChanged();
    emit countsChanged();
}

bool PhotoModel::shows(const Photo& photo) const {
    return Session::matches(photo, effectiveFilter()) &&
           (cameraFilter_.isEmpty() || prefixOf(photo.file) == cameraFilter_);
}

PhotoFilter PhotoModel::effectiveFilter() const {
    return selectionModule_ ? filter_ : PhotoFilter::All;
}

void PhotoModel::setSelectionModule(bool on) {
    if (on == selectionModule_) return;
    beginResetModel();
    selectionModule_ = on;
    rebuild();
    endResetModel();
    pruneSelection();
    emit filterChanged();
    emit countsChanged();
}

QVariantList PhotoModel::starCounts() const {
    QVariantList out;
    for (int stars = 0; stars <= Session::kMaxRating; ++stars)
        out << (session_ ? session_->countWithRating(stars) : 0);
    return out;
}

namespace {

QString photosRated(int n) {
    return n == 1 ? PhotoModel::tr("1 foto valorada") : PhotoModel::tr("%1 fotos valoradas").arg(n);
}
QString withStars(int stars) {
    return stars == 1 ? PhotoModel::tr("con 1 estrella")
                      : PhotoModel::tr("con %1 estrellas").arg(stars);
}
QString photosPicked(int n) {
    return n == 1 ? PhotoModel::tr("1 foto elegida") : PhotoModel::tr("%1 fotos elegidas").arg(n);
}

}  // namespace

// «2 fotos valoradas con 3 estrellas»; con varias a la vez, «5 fotos valoradas
// con 1 estrella · 12 en total»; al quitar, «Valoración quitada · …».
void PhotoModel::noticeRating(int stars, int changed, bool removed, int previous) {
    if (!session_ || stars <= 0) return;
    const int total = session_->countWithRating(stars);
    if (removed) {
        Q_UNUSED(previous)
        emit notice(tr("Valoración quitada · %1 %2").arg(photosRated(total), withStars(stars)));
    } else if (changed == 1) {
        emit notice(photosRated(total) + QLatin1Char(' ') + withStars(stars));
    } else {
        emit notice(
            tr("%1 %2 · %3 en total").arg(photosRated(changed), withStars(stars)).arg(total));
    }
}

void PhotoModel::noticePick(bool picked, int changed) {
    if (!session_) return;
    if (pickNotice_) {
        if (const QString text = pickNotice_(picked, changed); !text.isEmpty())
            return emit notice(text);
    }
    const int total = session_->pickedCount();
    if (!picked)
        emit notice(tr("Elegida quitada · %1").arg(photosPicked(total)));
    else if (changed == 1)
        emit notice(photosPicked(total));
    else
        emit notice(tr("%1 · %2 en total").arg(photosPicked(changed)).arg(total));
}

void PhotoModel::afterEdit(int row) {
    const Photo* p = photoAt(row);
    if (!p) return;
    if (shows(*p)) {
        emit dataChanged(index(row), index(row), {RatingRole, PickedRole});
    } else {
        // Con un filtro activo, la foto que deja de cumplirlo sale de la lista y
        // se sugiere la vecina (la que ocupa su sitio, o la anterior si era la última).
        beginRemoveRows({}, row, row);
        rows_.remove(row);
        endRemoveRows();
        pruneSelection();
        if (!rows_.isEmpty()) emit currentSuggested(std::min(row, int(rows_.size()) - 1));
    }
    emit countsChanged();
    emit edited();
    if (!selected_.isEmpty()) emit selectionChanged();  // estrellas comunes de la barra de grupo
}

void PhotoModel::togglePicked(int row) {
    const Photo* p = photoAt(row);
    if (!p) return;
    remember({p->file});
    if (!session_->togglePicked(p->file)) {
        undo_.removeLast();
        return;
    }
    const bool picked = session_->photo(p->file)->picked;
    afterEdit(row);
    noticePick(picked, 1);
}

void PhotoModel::setRating(int row, int rating) {
    const Photo* p = photoAt(row);
    if (!p) return;
    const int clamped = std::clamp(rating, 0, Session::kMaxRating);
    if (p->rating == clamped) return;
    remember({p->file});
    if (!session_->setRating(p->file, clamped)) {
        undo_.removeLast();
        return;
    }
    afterEdit(row);
}

void PhotoModel::rate(int row, int stars) {
    const Photo* p = photoAt(row);
    if (!p) return;
    const int wanted = std::clamp(stars, 0, Session::kMaxRating);
    const int previous = p->rating;
    const bool removing = previous == wanted;
    if (removing && previous == 0) return;
    setRating(row, removing ? 0 : wanted);
    noticeRating(removing ? previous : wanted, 1, removing, previous);
}

bool PhotoModel::removeFile(const QString& file) {
    if (!session_ || !session_->photo(file)) return false;
    const int row = rowOf(file);
    if (row >= 0) beginRemoveRows({}, row, row);
    session_->removePhoto(file);
    if (selected_.remove(file)) emit selectionChanged();
    // Su historial se descarta: deshacer nunca devuelve una foto borrada.
    for (auto& step : undo_) step.removeIf([&file](const Mark& m) { return m.file == file; });
    undo_.removeIf([](const QVector<Mark>& step) { return step.isEmpty(); });
    // Los índices de las fotos posteriores cambian: se recalcula la vista.
    rebuild();
    if (row >= 0) endRemoveRows();
    emit countsChanged();
    emit edited();
    return true;
}

QString PhotoModel::fileAt(int row) const {
    const Photo* p = photoAt(row);
    return p ? p->file : QString();
}

QString PhotoModel::pathAt(int row) const {
    const Photo* p = photoAt(row);
    return p ? pathOf(p->file) : QString();
}

QString PhotoModel::sourceAt(int row) const {
    const QString path = pathAt(row);
    return path.isEmpty() ? QString() : sourceFor(path);
}

int PhotoModel::rowOf(const QString& file) const {
    for (int row = 0; row < rows_.size(); ++row)
        if (session_->photos().at(rows_.at(row)).file == file) return row;
    return -1;
}

int PhotoModel::numberFromName(const QString& file, int fallback) {
    return Session::numberFromName(file, fallback);
}

}  // namespace tetherstudio

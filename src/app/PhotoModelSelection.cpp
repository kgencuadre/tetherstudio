// PhotoModel: selección múltiple y ediciones en bloque.
#include "app/PhotoModel.h"

namespace tetherstudio {

// --- Selección múltiple -------------------------------------------------------

bool PhotoModel::isSelected(int row) const {
    const Photo* p = photoAt(row);
    return p && selected_.contains(p->file);
}

void PhotoModel::toggleSelected(int row) {
    const Photo* p = photoAt(row);
    if (!p) return;
    if (!selected_.remove(p->file)) selected_.insert(p->file);
    emit dataChanged(index(row), index(row), {SelectedRole});
    emit selectionChanged();
}

void PhotoModel::selectRange(int from, int to) {
    if (rows_.isEmpty()) return;
    const int a = std::clamp(std::min(from, to), 0, int(rows_.size()) - 1);
    const int b = std::clamp(std::max(from, to), 0, int(rows_.size()) - 1);
    for (int r = a; r <= b; ++r) selected_.insert(photoAt(r)->file);
    emit dataChanged(index(a), index(b), {SelectedRole});
    emit selectionChanged();
}

void PhotoModel::selectAll() { selectRange(0, int(rows_.size()) - 1); }

void PhotoModel::clearSelection() {
    if (selected_.isEmpty()) return;
    selected_.clear();
    if (!rows_.isEmpty()) emit dataChanged(index(0), index(int(rows_.size()) - 1), {SelectedRole});
    emit selectionChanged();
}

QStringList PhotoModel::selectedFiles() const {
    QStringList out;
    for (int r = 0; r < rows_.size(); ++r)
        if (selected_.contains(photoAt(r)->file)) out << photoAt(r)->file;
    return out;
}

int PhotoModel::selectedRating() const {
    int common = -2;
    for (const QString& f : selectedFiles()) {
        const int r = session_->photo(f)->rating;
        if (common == -2)
            common = r;
        else if (common != r)
            return -1;
    }
    return common < 0 ? 0 : common;
}

bool PhotoModel::selectedAllPicked() const {
    const QStringList files = selectedFiles();
    return !files.isEmpty() && std::all_of(files.cbegin(), files.cend(), [this](const QString& f) {
        return session_->photo(f)->picked;
    });
}

void PhotoModel::pickSelected(bool picked) {
    const QStringList files = selectedFiles();
    if (files.isEmpty()) return;
    remember(files);
    for (const QString& f : files) session_->setPicked(f, picked);
    afterBulkEdit();
    noticePick(picked, int(files.size()));
}

void PhotoModel::rateSelected(int stars) {
    const QStringList files = selectedFiles();
    if (files.isEmpty()) return;
    const int wanted = std::clamp(stars, 0, Session::kMaxRating);
    const int common = selectedRating();
    const int value = common == wanted ? 0 : wanted;
    if (value == common) return;  // nada cambia: ni paso de deshacer ni aviso
    remember(files);
    for (const QString& f : files) session_->setRating(f, value);
    afterBulkEdit();
    noticeRating(value == 0 ? common : value, int(files.size()), value == 0, common);
}

void PhotoModel::afterBulkEdit() {
    // De atrás hacia delante: las que dejan de cumplir el filtro salen de la vista.
    for (int r = int(rows_.size()) - 1; r >= 0; --r) {
        if (Session::matches(session_->photos().at(rows_.at(r)), effectiveFilter())) continue;
        beginRemoveRows({}, r, r);
        rows_.remove(r);
        endRemoveRows();
    }
    if (!rows_.isEmpty())
        emit dataChanged(index(0), index(int(rows_.size()) - 1), {RatingRole, PickedRole});
    pruneSelection();
    emit selectionChanged();
    emit countsChanged();
    emit edited();
}

void PhotoModel::pruneSelection() {
    if (selected_.isEmpty()) return;
    QSet<QString> visible;
    for (int r = 0; r < rows_.size(); ++r) visible.insert(photoAt(r)->file);
    const qsizetype before = selected_.size();
    selected_.intersect(visible);
    if (selected_.size() != before) emit selectionChanged();
}

}  // namespace tetherstudio

#include "app/SessionListModel.h"

#include <QLocale>
#include <algorithm>

#include "app/PhotoModel.h"

namespace tetherstudio {

SessionListModel::SessionListModel(QObject* parent) : QAbstractListModel(parent) {}

void SessionListModel::sortSessions() {
    std::stable_sort(sessions_.begin(), sessions_.end(),
                     [this](const SessionSummary& a, const SessionSummary& b) {
                         const bool pa = pinned_.contains(a.folder);
                         const bool pb = pinned_.contains(b.folder);
                         if (pa != pb) return pa;
                         return a.createdAt > b.createdAt;
                     });
}

void SessionListModel::setSessions(QVector<SessionSummary> sessions, QSet<QString> pinned) {
    beginResetModel();
    sessions_ = std::move(sessions);
    pinned_ = std::move(pinned);
    sortSessions();
    endResetModel();
    emit countChanged();
}

bool SessionListModel::togglePinned(const QString& folder) {
    const bool nowPinned = !pinned_.contains(folder);
    if (nowPinned)
        pinned_.insert(folder);
    else
        pinned_.remove(folder);
    beginResetModel();
    sortSessions();
    endResetModel();
    return nowPinned;
}

int SessionListModel::rowCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : int(sessions_.size());
}

QVariant SessionListModel::data(const QModelIndex& index, int role) const {
    if (index.row() < 0 || index.row() >= sessions_.size()) return {};
    const SessionSummary& s = sessions_.at(index.row());
    switch (role) {
        case Qt::DisplayRole:
        case NameRole: return s.name;
        case FolderRole: return s.folder;
        case DateRole:
            return s.createdAt.isValid()
                       ? QLocale().toString(s.createdAt.toLocalTime().date(), QLocale::ShortFormat)
                       : QString();
        case PhotoCountRole: return s.photoCount;
        case PickedCountRole: return s.pickedCount;
        case CoverRole:
            return s.coverFile.isEmpty() ? QString() : PhotoModel::sourceFor(s.coverFile);
        case ErrorRole: return s.error;
        case PinnedRole: return pinned_.contains(s.folder);
        case PicksRole: {
            QStringList urls;
            for (const QString& f : s.pickedFiles) urls << PhotoModel::sourceFor(f);
            return urls;
        }
        case TypeRole: return s.sessionType;
        case ProfileRole: return s.profileId;
        default: return {};
    }
}

QHash<int, QByteArray> SessionListModel::roleNames() const {
    return {{FolderRole, "folder"},
            {NameRole, "name"},
            {DateRole, "date"},
            {PhotoCountRole, "photoCount"},
            {PickedCountRole, "pickedCount"},
            {CoverRole, "cover"},
            {ErrorRole, "error"},
            {PinnedRole, "pinned"},
            {PicksRole, "picks"},
            {TypeRole, "sessionType"},
            {ProfileRole, "profileId"}};
}

}  // namespace tetherstudio

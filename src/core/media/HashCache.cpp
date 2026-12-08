#include "core/media/HashCache.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QMutex>
#include <QtConcurrent/QtConcurrentRun>

namespace tetherstudio {

struct HashCache::State {
    struct Entry {
        qint64 size = 0;
        QDateTime modified;
        QString sha256;
    };
    QMutex mutex;
    QHash<QString, Entry> entries;
};

QString sha256OfFile(const QString& path) {
    QFile file(path);
    QCryptographicHash hash(QCryptographicHash::Sha256);
    if (!file.open(QIODevice::ReadOnly) || !hash.addData(&file))
        return {};
    return QString::fromLatin1(hash.result().toHex());
}

HashCache::HashCache() : state_(std::make_shared<State>()) {}

QString HashCache::sha256(const QString& path) const {
    const QFileInfo info(path);
    if (!info.isFile())
        return {};
    const QString key = info.absoluteFilePath();
    {
        const QMutexLocker lock(&state_->mutex);
        const auto it = state_->entries.constFind(key);
        if (it != state_->entries.cend() && it->size == info.size() && it->modified == info.lastModified())
            return it->sha256;
    }
    // Se lee sin el cerrojo: dos hilos con el mismo archivo solo repiten trabajo.
    const QString hex = sha256OfFile(key);
    if (hex.isEmpty())
        return {};
    const QMutexLocker lock(&state_->mutex);
    state_->entries.insert(key, {info.size(), info.lastModified(), hex});
    return hex;
}

QFuture<QString> HashCache::sha256Async(const QString& path) const {
    return QtConcurrent::run([cache = *this, path] { return cache.sha256(path); });
}

}  // namespace tetherstudio

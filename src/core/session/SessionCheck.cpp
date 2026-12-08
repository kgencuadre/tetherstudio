#include "core/session/SessionCheck.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <algorithm>

#include "core/camera/FolderBackend.h"

namespace tetherstudio {

namespace {

constexpr qint64 kPrefixBytes = 64 * 1024;

// SHA-256 de los primeros `limit` bytes (o de todo con -1). Vacío = ilegible.
QByteArray digest(const QString& path, qint64 limit = -1) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) return {};
    QCryptographicHash hash(QCryptographicHash::Sha256);
    if (limit >= 0) {
        hash.addData(file.read(limit));
        return file.error() == QFileDevice::NoError ? hash.result() : QByteArray();
    }
    if (!hash.addData(&file)) return {};
    return hash.result();
}

// Agrupa por resumen; los ilegibles no se agrupan nunca (no son «repetidas»).
QVector<QStringList> groupBy(const QDir& dir, const QStringList& names, qint64 limit) {
    QHash<QByteArray, QStringList> groups;
    for (const QString& name : names) {
        const QByteArray d = digest(dir.filePath(name), limit);
        if (!d.isEmpty()) groups[d] << name;
    }
    QVector<QStringList> out;
    for (const QStringList& g : std::as_const(groups))
        if (g.size() > 1) out << g;
    return out;
}

}  // namespace

QString CheckReport::summary() const {
    if (ok()) return QStringLiteral("Sesión correcta");
    QStringList parts;
    if (!missing.isEmpty()) parts << QStringLiteral("%1 sin archivo").arg(missing.size());
    if (!orphans.isEmpty()) parts << QStringLiteral("%1 sin anotar").arg(orphans.size());
    if (!partials.isEmpty()) parts << QStringLiteral("%1 a medio escribir").arg(partials.size());
    if (!duplicates.isEmpty()) parts << QStringLiteral("%1 repetidas").arg(duplicates.size());
    return parts.join(QStringLiteral(" · "));
}

namespace SessionCheck {

CheckReport run(const OpenedSession& opened, bool findDuplicates) {
    CheckReport report;
    const QDir photos(opened.photosDir());
    const bool flat = opened.photosDir() == opened.folder;
    QSet<QString> listed;
    for (const Photo& p : opened.session.photos()) {
        listed.insert(p.file);
        if (!QFileInfo(opened.photoPath(p.file)).isFile()) report.missing << p.file;
    }

    // Archivos en disco: imágenes sin anotar y restos de escrituras cortadas.
    QHash<qint64, QStringList> bySize;
    for (const QFileInfo& f :
         photos.entryInfoList(QDir::Files | QDir::NoDotAndDotDot, QDir::Name)) {
        const QString name = f.fileName();
        if (name.endsWith(QLatin1String(".part"))) {
            report.partials << name;
            continue;
        }
        if (!FolderBackend::isImageFile(name)) continue;
        // En una sesión antigua las fotos están junto a lo demás de su carpeta: una
        // imagen que su lista no tiene (una exportada, un RAW suelto) no se añade sola.
        if (!listed.contains(name) && !flat) report.orphans << name;
        bySize[f.size()] << name;
    }

    if (!findDuplicates) return report;
    // Repetidas: mismo tamaño, luego mismos primeros 64 KB y solo entonces el
    // contenido entero. Los RAW sin comprimir miden todos igual: así no se leen
    // gigas enteros por nada.
    for (auto it = bySize.cbegin(); it != bySize.cend(); ++it) {
        if (it.value().size() < 2) continue;
        for (const QStringList& prefix : groupBy(photos, it.value(), kPrefixBytes))
            report.duplicates += groupBy(photos, prefix, -1);
    }
    return report;
}

int adoptOrphans(OpenedSession& opened, const CheckReport& report) {
    const QDir photos(opened.photosDir());
    QVector<QFileInfo> files;
    for (const QString& name : report.orphans) files << QFileInfo(photos.filePath(name));
    std::sort(files.begin(), files.end(), [](const QFileInfo& a, const QFileInfo& b) {
        return a.lastModified() < b.lastModified();
    });
    int adopted = 0;
    for (const QFileInfo& f : files)
        if (opened.session.addPhoto(f.fileName(), f.lastModified().toUTC())) ++adopted;
    return adopted;
}

}  // namespace SessionCheck

}  // namespace tetherstudio

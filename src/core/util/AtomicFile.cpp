#include "core/util/AtomicFile.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QThread>

namespace tetherstudio::AtomicFile {

namespace {

// En Windows, el antivirus o el indexador abren un archivo recién escrito unos
// milisegundos y reemplazarlo da «Acceso denegado». Se reintenta poco y rápido.
constexpr int kReplaceAttempts = 4;
constexpr int kReplaceRetryMs = 40;

Status writeOnce(const QString& path, const QByteArray& data) {
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly))
        return fail(QStringLiteral("No se pudo abrir %1: %2").arg(path, file.errorString()));
    if (file.write(data) != data.size()) {
        file.cancelWriting();
        return fail(QStringLiteral("No se pudo escribir %1: %2").arg(path, file.errorString()));
    }
    if (!file.commit())
        return fail(QStringLiteral("No se pudo guardar %1: %2").arg(path, file.errorString()));
    return {};
}

}  // namespace

Status write(const QString& path, const QByteArray& data) {
    Status result = writeOnce(path, data);
    for (int attempt = 1; !result && attempt < kReplaceAttempts; ++attempt) {
        QThread::msleep(static_cast<unsigned long>(kReplaceRetryMs * attempt));
        result = writeOnce(path, data);
    }
    return result;
}

namespace {

QString candidatePath(const QDir& base, const QString& name, int n) {
    if (n <= 1) return base.filePath(name);
    const qsizetype dot = name.lastIndexOf(QLatin1Char('.'));
    const QString stem = dot > 0 ? name.left(dot) : name;
    const QString ext = dot > 0 ? name.mid(dot) : QString();
    return base.filePath(QStringLiteral("%1-%2%3").arg(stem).arg(n).arg(ext));
}

bool sameContent(const QString& path, const QByteArray& data) {
    QFile file(path);
    if (file.size() != data.size() || !file.open(QIODevice::ReadOnly)) return false;
    return file.readAll() == data;
}

}  // namespace

QString findIdentical(const QString& dir, const QString& name, const QByteArray& data) {
    const QDir base(dir);
    for (int n = 1;; ++n) {
        const QString candidate = candidatePath(base, name, n);
        if (!QFileInfo::exists(candidate)) return {};
        if (sameContent(candidate, data)) return candidate;
    }
}

QString uniquePath(const QString& dir, const QString& name) {
    const QDir base(dir);
    QString candidate = base.filePath(name);
    if (!QFileInfo::exists(candidate)) return candidate;

    const qsizetype dot = name.lastIndexOf(QLatin1Char('.'));
    const QString stem = dot > 0 ? name.left(dot) : name;
    const QString ext = dot > 0 ? name.mid(dot) : QString();
    for (int n = 2;; ++n) {
        candidate = base.filePath(QStringLiteral("%1-%2%3").arg(stem).arg(n).arg(ext));
        if (!QFileInfo::exists(candidate)) return candidate;
    }
}

Result<QString> writeNew(const QString& dir, const QString& name, const QByteArray& data) {
    const QString target = uniquePath(dir, name);
    const QString part = target + QStringLiteral(".part");
    // Un .part viejo (corte de luz) o un enlace plantado se quita: remove() borra
    // el enlace, no su destino. NewOnly abre con O_EXCL y no sigue enlaces.
    QFile::remove(part);
    {
        QFile file(part);
        if (!file.open(QIODevice::WriteOnly | QIODevice::NewOnly))
            return fail(QStringLiteral("No se pudo crear %1: %2").arg(part, file.errorString()));
        const bool written = file.write(data) == data.size() && file.flush();
        const QString error = file.errorString();
        file.close();
        // El búfer puede fallar al vaciarse (disco lleno): nunca se renombra un .part truncado.
        if (!written || file.error() != QFileDevice::NoError) {
            QFile::remove(part);
            return fail(QStringLiteral("No se pudo escribir %1: %2").arg(part, error));
        }
    }
    // rename() no pisa un archivo existente.
    if (!QFile::rename(part, target)) {
        QFile::remove(part);
        return fail(QStringLiteral("No se pudo renombrar %1").arg(part));
    }
    return target;
}

}  // namespace tetherstudio::AtomicFile

#include "core/camera/FolderBackend.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>

namespace tetherstudio {

FolderBackend::FolderBackend(QString folder) : folder_(std::move(folder)) {}

bool FolderBackend::isImageFile(const QString& name) {
    if (name.startsWith(QLatin1Char('.')) || name.endsWith(QLatin1String(".part"))) return false;
    static const QStringList extensions = {"jpg", "jpeg", "arw", "dng",  "heif",
                                           "hif", "heic", "tif", "tiff", "png"};
    return extensions.contains(QFileInfo(name).suffix().toLower());
}

CameraResult<QVector<CameraInfo>> FolderBackend::detect() {
    if (!QFileInfo(folder_).isDir()) return QVector<CameraInfo>{};
    return QVector<CameraInfo>{{QStringLiteral("Carpeta"), folder_}};
}

CameraResult<CameraInfo> FolderBackend::open(const CameraInfo&, OpenMode) {
    if (!QFileInfo(folder_).isDir())
        return cameraFail(CameraError::make(CameraError::Kind::NoCamera,
                                            QStringLiteral("No existe la carpeta %1").arg(folder_),
                                            QStringLiteral("Elige otra carpeta.")));
    known_.clear();
    pending_.clear();
    for (const QString& name : currentImages()) known_.insert(name);
    open_ = true;
    return CameraInfo{QStringLiteral("Carpeta"), folder_};
}

void FolderBackend::close() {
    open_ = false;
    pending_.clear();
    pendingError_.reset();
}

QStringList FolderBackend::currentImages() const {
    QStringList out;
    for (const QString& name : QDir(folder_).entryList(QDir::Files | QDir::Hidden, QDir::Name))
        if (isImageFile(name)) out << name;
    return out;
}

CameraResult<QVector<IncomingPhoto>> FolderBackend::poll(int) {
    if (!open_)
        return cameraFail(
            CameraError::make(CameraError::Kind::NoCamera, QStringLiteral("Carpeta cerrada")));
    if (!QFileInfo(folder_).isDir())
        return cameraFail(
            CameraError::make(CameraError::Kind::Disconnected,
                              QStringLiteral("La carpeta %1 ya no está").arg(folder_),
                              QStringLiteral("Vuelve a montar la carpeta o tarjeta.")));

    if (pendingError_) {
        const CameraError e = *pendingError_;
        pendingError_.reset();
        return cameraFail(e);
    }

    QVector<IncomingPhoto> ready;
    const QDir dir(folder_);
    for (const QString& name : currentImages()) {
        if (known_.contains(name)) continue;
        const QFileInfo info(dir.filePath(name));
        const qint64 size = info.size();
        Pending& p = pending_[name];
        p.stableCount = (p.size == size) ? p.stableCount + 1 : 1;
        p.size = size;
        if (size <= 0 || p.stableCount < stablePolls_) continue;

        QFile file(info.absoluteFilePath());
        QByteArray data;
        if (file.open(QIODevice::ReadOnly)) data = file.readAll();
        // Lectura corta o fallida: se reintenta en el próximo sondeo, con tope.
        if (data.size() != size) {
            if (++p.failures < kMaxReadFailures) continue;
            known_.insert(name);
            pending_.remove(name);
            pendingError_ = CameraError::make(
                CameraError::Kind::Io,
                QStringLiteral("No se pudo leer %1: %2").arg(name, file.errorString()),
                QStringLiteral("Revisa los permisos del archivo e impórtalo a mano."));
            continue;
        }
        ready.push_back({name, std::move(data), info.lastModified().toUTC()});
        known_.insert(name);
        pending_.remove(name);
    }
    if (ready.isEmpty() && pendingError_) {
        const CameraError e = *pendingError_;
        pendingError_.reset();
        return cameraFail(e);
    }
    return ready;
}

CameraResult<IncomingPhoto> FolderBackend::capture() {
    return cameraFail(CameraError::make(CameraError::Kind::NotSupported,
                                        QStringLiteral("Una carpeta no puede disparar")));
}

}  // namespace tetherstudio

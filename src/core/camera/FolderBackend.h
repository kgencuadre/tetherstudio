#pragma once

#include <QHash>
#include <QSet>
#include <optional>

#include "core/camera/CameraBackend.h"

namespace tetherstudio {

/// Vigila una carpeta y entrega como fotos los archivos de imagen que aparecen
/// después de abrirla, cuando su tamaño deja de cambiar. Sirve sin cámara
/// (software de terceros que escribe en una carpeta, tarjeta montada, etc.).
class FolderBackend : public CameraBackend {
public:
    explicit FolderBackend(QString folder);

    QString name() const override { return QStringLiteral("Carpeta"); }
    CameraResult<QVector<CameraInfo>> detect() override;
    CameraResult<CameraInfo> open(const CameraInfo& target = {},
                                  OpenMode mode = OpenMode::Fresh) override;
    void close() override;
    bool isOpen() const override { return open_; }
    CameraResult<QVector<IncomingPhoto>> poll(int timeoutMs) override;
    bool supportsCapture() const override { return false; }
    CameraResult<IncomingPhoto> capture() override;

    /// Cuántos sondeos seguidos con el mismo tamaño hacen falta para entregar.
    void setStablePolls(int polls) { stablePolls_ = std::max(1, polls); }

    static bool isImageFile(const QString& name);

    /// Lecturas fallidas de un archivo antes de informar y dejarlo de lado.
    static constexpr int kMaxReadFailures = 5;

private:
    struct Pending {
        qint64 size = -1;
        int stableCount = 0;
        int failures = 0;
    };

    QStringList currentImages() const;

    QString folder_;
    bool open_ = false;
    int stablePolls_ = 2;
    QSet<QString> known_;
    std::optional<CameraError> pendingError_;  ///< se entrega en el próximo sondeo
    QHash<QString, Pending> pending_;
};

}  // namespace tetherstudio

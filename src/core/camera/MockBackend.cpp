#include "core/camera/MockBackend.h"

#include <QBuffer>
#include <QImage>
#include <QPainter>

namespace tetherstudio {

CameraResult<QVector<CameraInfo>> MockBackend::detect() {
    return QVector<CameraInfo>{{QStringLiteral("Cámara de prueba"), QStringLiteral("mock:")}};
}

CameraResult<CameraInfo> MockBackend::open(const CameraInfo&, OpenMode mode) {
    if (openFailures_ != 0) {
        if (openFailures_ > 0) --openFailures_;
        return cameraFail(
            CameraError::make(openError_, QStringLiteral("Prueba: no se pudo abrir")));
    }
    open_ = true;
    sinceLast_.start();
    if (mode == OpenMode::Recover) buffered_ += waiting_;
    waiting_.clear();
    return CameraInfo{QStringLiteral("Cámara de prueba"), QStringLiteral("mock:")};
}

CameraResult<QVector<IncomingPhoto>> MockBackend::poll(int) {
    if (!open_)
        return cameraFail(
            CameraError::make(CameraError::Kind::NoCamera, QStringLiteral("Prueba: cerrada")));

    if (!buffered_.isEmpty()) return takeBuffered();

    if (!steps_.isEmpty()) {
        const Step step = steps_.dequeue();
        switch (step.type) {
            case Step::Type::Photo: return QVector<IncomingPhoto>{nextPhoto(step.name)};
            case Step::Type::Idle: return QVector<IncomingPhoto>{};
            case Step::Type::Error:
                return cameraFail(
                    CameraError::make(step.errorKind, QStringLiteral("Prueba: error")));
            case Step::Type::Burst: {
                QVector<IncomingPhoto> burst;
                for (int i = 0; i < step.count; ++i) burst.push_back(nextPhoto());
                return burst;
            }
            case Step::Type::Repeat:
                if (last_.data.isEmpty()) return QVector<IncomingPhoto>{};  // nada que repetir
                return QVector<IncomingPhoto>{last_};
            case Step::Type::Cut:
                shootWhileClosed(step.count);
                failOpenWith(CameraError::Kind::Io, step.failedReopens);
                return cameraFail(CameraError::make(CameraError::Kind::Disconnected,
                                                    QStringLiteral("Prueba: corte")));
        }
    }

    if (autoIntervalMs_ >= 0 && sinceLast_.elapsed() >= autoIntervalMs_) {
        sinceLast_.restart();
        return QVector<IncomingPhoto>{nextPhoto()};
    }
    return QVector<IncomingPhoto>{};
}

CameraResult<IncomingPhoto> MockBackend::capture() {
    if (!open_)
        return cameraFail(
            CameraError::make(CameraError::Kind::NoCamera, QStringLiteral("Prueba: cerrada")));
    return nextPhoto();
}

void MockBackend::script(QVector<Step> steps) {
    steps_.clear();
    for (auto& s : steps) steps_.enqueue(std::move(s));
}

void MockBackend::setAutoInterval(int ms) { autoIntervalMs_ = ms; }

bool MockBackend::resetLink() {
    if (!resetHandler_ || !resetHandler_()) return false;
    if (resetHeals_) openFailures_ = 0;  // como al desenchufar: la cámara vuelve a contestar
    return true;
}

void MockBackend::failOpenWith(CameraError::Kind kind, int times) {
    openError_ = kind;
    openFailures_ = times;
}

void MockBackend::shootWhileClosed(int shots) {
    for (int i = 0; i < shots; ++i) waiting_.push_back(nextPhoto());
}

IncomingPhoto MockBackend::nextPhoto(const QString& name) {
    ++counter_;
    if (power_.shotsLeft > 0) --power_.shotsLeft;  // como una tarjeta de verdad
    const QString file =
        name.isEmpty() ? QStringLiteral("MOCK%1.JPG").arg(counter_, 5, 10, QLatin1Char('0')) : name;
    last_ = {file, makeJpeg(counter_), QDateTime::currentDateTimeUtc()};
    return last_;
}

QByteArray MockBackend::makeJpeg(int index) {
    // Degradado cálido con formas suaves: nada de texto, para no necesitar fuentes.
    // Una de cada tres es vertical, como en una sesión real (CAP-92).
    const bool portrait = index % 3 == 0;
    const int w = portrait ? 800 : 1200;
    const int h = portrait ? 1200 : 800;
    QImage image(w, h, QImage::Format_RGB32);
    QPainter p(&image);
    const int hue = (index * 37) % 360;
    QLinearGradient bg(0, 0, w, h);
    bg.setColorAt(0, QColor::fromHsv(hue, 90, 70));
    bg.setColorAt(1, QColor::fromHsv((hue + 40) % 360, 140, 200));
    p.fillRect(image.rect(), bg);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    for (int i = 0; i < 5; ++i) {
        p.setBrush(QColor::fromHsv((hue + i * 25) % 360, 60, 240, 70));
        const int r = 120 + ((index + i) * 53) % 220;
        p.drawEllipse(
            QPoint((150 + i * 230) * w / 1200, (260 + ((index * 17 + i * 90) % 300)) * h / 800), r,
            r);
    }
    p.end();

    QByteArray out;
    QBuffer buffer(&out);
    buffer.open(QIODevice::WriteOnly);
    image.save(&buffer, "JPG", 85);
    return out;
}

}  // namespace tetherstudio

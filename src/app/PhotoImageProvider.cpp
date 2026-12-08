#include "app/PhotoImageProvider.h"

#include <QPainter>
#include <QPainterPath>
#include <QRunnable>
#include <atomic>
#include <memory>

#include "core/media/Thumbnailer.h"

namespace tetherstudio {

namespace {

// Patrón de la documentación de Qt: el trabajo va en un objeto aparte que se
// borra solo y avisa con conexión en cola. Si QML cancela y borra la respuesta
// antes de que termine, la conexión desaparece y no se toca memoria liberada.
class DecodeJob : public QObject, public QRunnable {
    Q_OBJECT
public:
    DecodeJob(QString path, int edge, QSize cover, int radius,
              std::shared_ptr<std::atomic_bool> cancelled)
        : path_(std::move(path)),
          edge_(edge),
          cover_(cover),
          radius_(radius),
          cancelled_(std::move(cancelled)) {}

    void run() override {
        // Al desplazar rápido, las celdas que ya salieron cancelan su petición:
        // no se decodifica lo que nadie va a ver.
        if (cancelled_->load()) return;
        auto decoded = cover_.isValid() ? Thumbnailer::decodeCovering(path_, cover_)
                                        : Thumbnailer::decode(path_, edge_);
        if (decoded)
            emit done(radius_ > 0 ? PhotoImageProvider::rounded(decoded->image, radius_)
                                  : std::move(decoded->image),
                      {});
        else
            emit done({}, decoded.error());
    }

signals:
    void done(const QImage& image, const QString& error);

private:
    QString path_;
    int edge_;
    QSize cover_;  ///< caja a cubrir, o inválida
    int radius_;
    std::shared_ptr<std::atomic_bool> cancelled_;
};

class PhotoResponse : public QQuickImageResponse {
public:
    std::shared_ptr<std::atomic_bool> cancelled = std::make_shared<std::atomic_bool>(false);

    void cancel() override { cancelled->store(true); }

    QQuickTextureFactory* textureFactory() const override {
        return QQuickTextureFactory::textureFactoryForImage(image_);
    }
    QString errorString() const override { return error_; }

    void finish(const QImage& image, const QString& error) {
        image_ = image;
        error_ = error;
        emit finished();
    }

private:
    QImage image_;
    QString error_;
};

}  // namespace

PhotoImageProvider::PhotoImageProvider() {
    // Pocos hilos: con más, los picos de memoria crecen (cada uno decodifica una
    // foto a la vez) y la cuadrícula no gana fluidez. Deja núcleos libres para la
    // interfaz y el hilo de cámara.
    pool_.setMaxThreadCount(std::clamp(QThread::idealThreadCount() - 2, 1, kMaxDecodeThreads));
}

QString PhotoImageProvider::pathFromId(const QString& id) {
    const auto decoded = QByteArray::fromBase64Encoding(
        id.section(QLatin1Char('?'), 0, 0).toLatin1(),
        QByteArray::Base64UrlEncoding | QByteArray::AbortOnBase64DecodingErrors);
    return decoded ? QString::fromUtf8(*decoded) : QString();
}

namespace {
QStringList queryOf(const QString& id) {
    return id.section(QLatin1Char('?'), 1).split(QLatin1Char('&'), Qt::SkipEmptyParts);
}
}  // namespace

int PhotoImageProvider::radiusFromId(const QString& id) {
    for (const QString& part : queryOf(id))
        if (part.startsWith(QLatin1String("r="))) return std::clamp(part.mid(2).toInt(), 0, 256);
    return 0;
}

bool PhotoImageProvider::coversFromId(const QString& id) {
    return queryOf(id).contains(QLatin1String("cover"));
}

QImage PhotoImageProvider::rounded(const QImage& image, int radius) {
    if (radius <= 0 || image.isNull()) return image;
    QImage out(image.size(), QImage::Format_ARGB32_Premultiplied);
    out.fill(Qt::transparent);
    QPainter p(&out);
    p.setRenderHint(QPainter::Antialiasing);
    QPainterPath path;
    const qreal r = std::min<qreal>(radius, std::min(image.width(), image.height()) / 2.0);
    path.addRoundedRect(QRectF(image.rect()), r, r);
    p.setClipPath(path);
    p.drawImage(0, 0, image);
    return out;
}

QQuickImageResponse* PhotoImageProvider::requestImageResponse(const QString& id,
                                                              const QSize& requestedSize) {
    // Con sourceSize de una sola dimensión, QML pide (w, 0): vale la que haya.
    const int asked = std::max(requestedSize.width(), requestedSize.height());
    const int edge = asked > 0 ? asked : kDefaultEdge;
    auto* response = new PhotoResponse;
    // QML ya multiplica sourceSize por la densidad de la pantalla.
    const QSize cover = coversFromId(id) ? requestedSize : QSize();
    auto* job = new DecodeJob(pathFromId(id), edge, cover, radiusFromId(id), response->cancelled);
    QObject::connect(job, &DecodeJob::done, response, &PhotoResponse::finish, Qt::QueuedConnection);
    pool_.start(job);  // autoDelete: el pool borra el trabajo al acabar
    return response;
}

}  // namespace tetherstudio

#include "PhotoImageProvider.moc"

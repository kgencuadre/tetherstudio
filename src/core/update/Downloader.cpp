#include "core/update/Downloader.h"

#include <QDir>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QRegularExpression>

#include "core/update/GuardedGet.h"

namespace tetherstudio::update {

namespace {

/// Un `.sha256` trae la huella y el nombre del archivo: unos cien bytes.
constexpr qint64 kMaxFingerprintBytes = 4096;
constexpr auto kPartSuffix = ".part";

bool isFingerprint(const QString& text) {
    static const QRegularExpression hex(QStringLiteral("^[0-9a-f]{64}$"));
    return hex.match(text).hasMatch();
}

}  // namespace

Downloader::Downloader(Options options, QObject* parent)
    : QObject(parent), options_(std::move(options)), network_(new QNetworkAccessManager(this)) {}

Downloader::~Downloader() {
    if (reply_) {
        reply_->disconnect(this);
        reply_->abort();
    }
    if (part_) part_->remove();
}

void Downloader::start(const ReleaseInfo& release, const QString& folder) {
    if (reply_ || part_) return;
    release_ = release;
    target_ = QDir(folder).filePath(release.zipName);
    if (!release.installable()) {
        fail(QStringLiteral("El release no trae huella SHA-256: no se descarga"));
        return;
    }
    if (release.zipSize > options_.maxBytes) {
        fail(QStringLiteral("La actualización es más grande de lo permitido"));
        return;
    }
    if (!QDir().mkpath(folder)) {
        fail(QStringLiteral("No se pudo crear la carpeta %1").arg(QDir::toNativeSeparators(folder)));
        return;
    }
    if (release.sha256.isEmpty()) {
        fetchFingerprint();
        return;
    }
    expected_ = release.sha256.toLower();
    fetchZip();
}

void Downloader::fetchFingerprint() {
    if (!options_.allowed(release_.sha256Url)) {
        fail(QStringLiteral("Dirección de la huella no permitida"));
        return;
    }
    QNetworkReply* reply = guardedGet(*network_, release_.sha256Url, options_.allowed,
                                      options_.userAgent, kMaxFingerprintBytes);
    reply_ = reply;
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();
        reply_.clear();
        if (const QString error = guardedError(*reply); !error.isEmpty()) {
            fail(QStringLiteral("No se pudo bajar la huella. %1").arg(error));
            return;
        }
        const QString text = QString::fromLatin1(reply->read(kMaxFingerprintBytes)).trimmed();
        const QString first = text.section(QRegularExpression(QStringLiteral("\\s+")), 0, 0).toLower();
        if (!isFingerprint(first)) {
            fail(QStringLiteral("El archivo de huella no trae un SHA-256 válido"));
            return;
        }
        expected_ = first;
        fetchZip();
    });
}

void Downloader::fetchZip() {
    if (!options_.allowed(release_.zipUrl)) {
        fail(QStringLiteral("Dirección de descarga no permitida"));
        return;
    }
    part_ = std::make_unique<QFile>(target_ + QLatin1String(kPartSuffix));
    if (!part_->open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        const QString error = part_->errorString();
        part_.reset();
        fail(QStringLiteral("No se pudo escribir la descarga: %1").arg(error));
        return;
    }
    hash_.reset();
    received_ = 0;
    QNetworkReply* reply =
        guardedGet(*network_, release_.zipUrl, options_.allowed, options_.userAgent, options_.maxBytes);
    reply_ = reply;
    connect(reply, &QNetworkReply::readyRead, this, &Downloader::writeChunk);
    connect(reply, &QNetworkReply::finished, this, &Downloader::finishZip);
}

void Downloader::writeChunk() {
    if (!reply_ || !part_) return;
    const QByteArray chunk = reply_->readAll();
    if (chunk.isEmpty()) return;
    received_ += chunk.size();
    if (received_ > options_.maxBytes) {
        fail(QStringLiteral("La actualización es más grande de lo permitido"));
        return;
    }
    if (part_->write(chunk) != chunk.size()) {
        fail(QStringLiteral("No se pudo escribir la descarga: %1").arg(part_->errorString()));
        return;
    }
    hash_.addData(chunk);
    emit progress(received_, release_.zipSize > 0 ? release_.zipSize : -1);
}

void Downloader::finishZip() {
    QNetworkReply* reply = reply_;
    if (!reply) return;
    if (const QString error = guardedError(*reply); !error.isEmpty()) {
        fail(QStringLiteral("No se pudo bajar la actualización. %1").arg(error));
        return;
    }
    writeChunk();
    if (!part_) return;  // writeChunk ya falló
    reply->disconnect(this);
    reply->deleteLater();
    reply_.clear();
    if (!part_->flush()) {
        fail(QStringLiteral("No se pudo escribir la descarga: %1").arg(part_->errorString()));
        return;
    }
    part_->close();
    if (QString::fromLatin1(hash_.result().toHex()) != expected_) {
        fail(QStringLiteral("La huella SHA-256 del zip no coincide: se descarta"));
        return;
    }
    QFile::remove(target_);
    if (!part_->rename(target_)) {
        fail(QStringLiteral("No se pudo renombrar la descarga: %1").arg(part_->errorString()));
        return;
    }
    part_.reset();
    emit finished(target_);
}

void Downloader::fail(const QString& reason) {
    if (reply_) {
        QNetworkReply* reply = reply_;
        reply_.clear();
        reply->disconnect(this);
        reply->abort();
        reply->deleteLater();
    }
    if (part_) {
        part_->close();
        part_->remove();
        part_.reset();
    }
    emit failed(reason);
}

}  // namespace tetherstudio::update

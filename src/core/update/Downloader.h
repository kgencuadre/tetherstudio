#pragma once

#include <QCryptographicHash>
#include <QFile>
#include <QObject>
#include <QPointer>
#include <QString>
#include <functional>
#include <memory>

#include "core/update/ReleaseInfo.h"
#include "core/update/UrlPolicy.h"

class QNetworkAccessManager;
class QNetworkReply;

namespace tetherstudio::update {

/// Baja el zip de un release (CAP-96) a `<carpeta>/<zip>.part`, calcula su SHA-256
/// mientras llega y solo si coincide con la huella lo renombra al nombre final.
/// Si algo falla borra el `.part`. Nunca acepta más de `maxBytes`.
class Downloader : public QObject {
    Q_OBJECT
public:
    struct Options {
        /// Cada dirección, también la de cada redirección, pasa por aquí.
        std::function<bool(const QUrl&)> allowed = UrlPolicy::isAllowed;
        qint64 maxBytes = 500LL * 1024 * 1024;
        QString userAgent = QStringLiteral("ReveluzCapture");
    };

    explicit Downloader(Options options, QObject* parent = nullptr);
    ~Downloader() override;

    /// Empieza la descarga; no hace nada si ya hay una en curso.
    void start(const ReleaseInfo& release, const QString& folder);

signals:
    void progress(qint64 received, qint64 total);
    void finished(const QString& path);
    void failed(const QString& reason);

private:
    void fetchFingerprint();
    void fetchZip();
    void writeChunk();
    void finishZip();
    void fail(const QString& reason);

    Options options_;
    QNetworkAccessManager* network_ = nullptr;
    QPointer<QNetworkReply> reply_;
    ReleaseInfo release_;
    QString expected_;
    QString target_;
    std::unique_ptr<QFile> part_;
    QCryptographicHash hash_{QCryptographicHash::Sha256};
    qint64 received_ = 0;
};

}  // namespace tetherstudio::update

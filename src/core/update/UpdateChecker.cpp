#include "core/update/UpdateChecker.h"

#include <QCoreApplication>
#include <QNetworkAccessManager>
#include <QNetworkReply>

#include "core/update/GuardedGet.h"

namespace tetherstudio::update {

namespace {

/// La respuesta de «latest» ocupa unos KB: más de esto no es GitHub.
constexpr qint64 kMaxAnswerBytes = 1024 * 1024;

}  // namespace

bool UpdateChecker::enabledByDefault() {
    if (qEnvironmentVariableIsSet("TETHERSTUDIO_NO_UPDATE")) return false;
#ifdef Q_OS_WIN
    return true;
#else
    return false;
#endif
}

UpdateChecker::UpdateChecker(Options options, QObject* parent)
    : QObject(parent), options_(std::move(options)), network_(new QNetworkAccessManager(this)) {
    timer_.setSingleShot(true);
    connect(&timer_, &QTimer::timeout, this, [this] {
        checkNow();
        timer_.start(options_.interval);
    });
}

UpdateChecker::~UpdateChecker() {
    if (reply_) reply_->abort();
}

void UpdateChecker::start() {
    if (!options_.enabled) return;
    timer_.start(options_.firstDelay);
}

void UpdateChecker::checkNow() {
    if (reply_) return;
    if (!options_.allowed(options_.latestUrl)) {
        emit failed(QStringLiteral("Dirección de actualización no permitida"));
        return;
    }
    QNetworkReply* reply =
        guardedGet(*network_, options_.latestUrl, options_.allowed,
                   QStringLiteral("ReveluzCapture/%1").arg(options_.current.toString()), kMaxAnswerBytes,
                   "application/vnd.github+json");
    reply_ = reply;
    connect(reply, &QNetworkReply::finished, this, [this, reply] { finish(reply); });
}

void UpdateChecker::finish(QNetworkReply* reply) {
    reply->deleteLater();
    reply_.clear();
    if (const QString error = guardedError(*reply); !error.isEmpty()) {
        emit failed(QStringLiteral("No se pudo consultar la actualización. %1").arg(error));
        return;
    }
    const auto release = ReleaseInfo::parse(reply->read(kMaxAnswerBytes));
    if (!release) {
        emit failed(release.error());
        return;
    }
    if (release->version > options_.current)
        emit updateAvailable(*release);
    else
        emit upToDate();
}

}  // namespace tetherstudio::update

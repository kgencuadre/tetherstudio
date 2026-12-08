#pragma once

#include <QObject>
#include <QPointer>
#include <QTimer>
#include <QUrl>
#include <chrono>
#include <functional>

#include "core/update/ReleaseInfo.h"
#include "core/update/UrlPolicy.h"
#include "core/update/Version.h"

class QNetworkAccessManager;
class QNetworkReply;

namespace tetherstudio::update {

/// Pregunta a GitHub por el último release (CAP-95): a los `firstDelay` de
/// arrancar y luego cada `interval`. Solo en Windows y si no está puesta
/// `TETHERSTUDIO_NO_UPDATE`. La petición no lleva nada del usuario: solo el
/// nombre de la app y su versión.
class UpdateChecker : public QObject {
    Q_OBJECT
public:
    struct Options {
        Version current;
        QUrl latestUrl = UrlPolicy::latestRelease();
        /// Cada dirección, también la de cada redirección, pasa por aquí.
        std::function<bool(const QUrl&)> allowed = UrlPolicy::isAllowed;
        std::chrono::milliseconds firstDelay = std::chrono::seconds(10);
        std::chrono::milliseconds interval = std::chrono::hours(6);
        bool enabled = UpdateChecker::enabledByDefault();
    };

    /// Windows y sin `TETHERSTUDIO_NO_UPDATE`.
    static bool enabledByDefault();

    explicit UpdateChecker(Options options, QObject* parent = nullptr);
    ~UpdateChecker() override;

    /// Programa la primera comprobación y las siguientes (si está activo).
    void start();
    /// Comprueba ya, aunque esté apagado; no hace nada si ya hay una en curso.
    void checkNow();

signals:
    void updateAvailable(const tetherstudio::update::ReleaseInfo& release);
    void upToDate();
    void failed(const QString& reason);

private:
    void finish(QNetworkReply* reply);

    Options options_;
    QTimer timer_;
    QNetworkAccessManager* network_ = nullptr;
    QPointer<QNetworkReply> reply_;
};

}  // namespace tetherstudio::update

#include "app/ClientModeController.h"

namespace tetherstudio {

namespace {
const QString kKeyLocked = QStringLiteral("client/locked");
}

ClientModeController::ClientModeController(StudioProfiles* profiles, QSettings* settings,
                                           QObject* parent)
    : QObject(parent), profiles_(profiles), settings_(settings) {
    locked_ = settings_ && settings_->value(kKeyLocked, false).toBool() && enabled();
    countdown_.setInterval(1000);
    connect(&countdown_, &QTimer::timeout, this, [this] {
        if (waitSeconds() == 0) countdown_.stop();
        emit changed();
    });
}

PinLock::Stored ClientModeController::stored() const {
    const auto p = profiles_->active();
    return p ? PinLock::Stored{p->pinSalt, p->pinHash} : PinLock::Stored{};
}

bool ClientModeController::enabled() const {
    const auto p = profiles_->active();
    return p && p->clientMode && !p->pinHash.isEmpty();
}

bool ClientModeController::exportAllowed() const {
    const auto p = profiles_->active();
    return p && p->clientCanExport;
}

void ClientModeController::setLocked(bool on) {
    locked_ = on;
    if (settings_) settings_->setValue(kKeyLocked, on);
    emit changed();
}

void ClientModeController::setCanExport(bool on) {
    if (locked_) return;  // con el candado, nada de ajustes
    if (profiles_->update(QStringLiteral("clientCanExport"), on)) emit changed();
}

int ClientModeController::waitSeconds() const {
    return attempts_.secondsLeft(QDateTime::currentDateTimeUtc());
}

bool ClientModeController::enable(const QString& pin, const QString& confirm) {
    if (locked_ || !profiles_->active() || pin != confirm || !PinLock::isValidPin(pin))
        return false;
    const PinLock::Stored s = PinLock::store(pin);
    if (!profiles_->update(QStringLiteral("pinSalt"), s.salt) ||
        !profiles_->update(QStringLiteral("pinHash"), s.hash) ||
        !profiles_->update(QStringLiteral("clientMode"), true))
        return false;
    emit changed();
    return true;
}

bool ClientModeController::changePin(const QString& current, const QString& pin,
                                     const QString& confirm) {
    if (locked_) return false;
    const auto outcome = attempts_.attempt(stored(), current, QDateTime::currentDateTimeUtc());
    if (outcome != PinLock::Outcome::Unlocked) {
        if (waitSeconds() > 0) countdown_.start();
        emit changed();
        return false;
    }
    return enable(pin, confirm);
}

void ClientModeController::forgetPin() {
    if (locked_) return;  // con el candado, solo el PIN lo quita
    profiles_->update(QStringLiteral("clientMode"), false);
    profiles_->update(QStringLiteral("pinSalt"), QString());
    profiles_->update(QStringLiteral("pinHash"), QString());
    setLocked(false);
}

void ClientModeController::lock() {
    if (!enabled() || locked_) return;
    setLocked(true);
}

QString ClientModeController::unlock(const QString& pin) {
    switch (attempts_.attempt(stored(), pin, QDateTime::currentDateTimeUtc())) {
        case PinLock::Outcome::Unlocked: setLocked(false); return QStringLiteral("ok");
        case PinLock::Outcome::Waiting: return QStringLiteral("wait");
        case PinLock::Outcome::Wrong:
            if (waitSeconds() > 0) countdown_.start();
            emit changed();
            return QStringLiteral("wrong");
    }
    return QStringLiteral("wrong");
}

void ClientModeController::profileChanged() {
    if (!enabled() && locked_)
        setLocked(false);  // sin PIN no hay candado
    else
        emit changed();
}

}  // namespace tetherstudio

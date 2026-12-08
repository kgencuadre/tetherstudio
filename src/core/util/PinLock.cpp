#include "core/util/PinLock.h"

#include <QCryptographicHash>
#include <QPasswordDigestor>
#include <QRandomGenerator>

namespace tetherstudio {

namespace {

constexpr int kSaltBytes = 16;
// PBKDF2 con SHA-256: lento a propósito, para que quien lea el archivo de ajustes
// no pruebe los 10 000 PIN posibles en un instante.
constexpr int kIterations = 120'000;
constexpr int kKeyBytes = 32;

QString digest(const QString& salt, const QString& pin) {
    return QString::fromLatin1(QPasswordDigestor::deriveKeyPbkdf2(QCryptographicHash::Sha256,
                                                                  pin.toUtf8(), salt.toLatin1(),
                                                                  kIterations, kKeyBytes)
                                   .toHex());
}

// Comparación en tiempo constante: no revela cuántos caracteres coinciden.
bool sameText(const QString& a, const QString& b) {
    if (a.size() != b.size()) return false;
    char16_t diff = 0;
    for (qsizetype i = 0; i < a.size(); ++i) diff |= a.at(i).unicode() ^ b.at(i).unicode();
    return diff == 0;
}

}  // namespace

bool PinLock::isValidLongPin(const QString& pin) {
    if (pin.size() < kDigits || pin.size() > kMaxLongDigits) return false;
    return std::all_of(pin.cbegin(), pin.cend(),
                       [](QChar c) { return c >= QLatin1Char('0') && c <= QLatin1Char('9'); });
}

bool PinLock::isValidPin(const QString& pin) {
    return pin.size() == kDigits && isValidLongPin(pin);
}

PinLock::Stored PinLock::store(const QString& pin) {
    QByteArray salt(kSaltBytes, Qt::Uninitialized);
    QRandomGenerator::system()->fillRange(reinterpret_cast<quint32*>(salt.data()),
                                          kSaltBytes / int(sizeof(quint32)));
    Stored s;
    s.salt = QString::fromLatin1(salt.toHex());
    s.hash = digest(s.salt, pin);
    return s;
}

bool PinLock::matches(const Stored& stored, const QString& pin) {
    if (stored.isEmpty() || !isValidLongPin(pin)) return false;
    return sameText(digest(stored.salt, pin), stored.hash);
}

PinLock::Outcome PinLock::attempt(const Stored& stored, const QString& pin, const QDateTime& now) {
    if (secondsLeft(now) > 0) return Outcome::Waiting;
    if (matches(stored, pin)) {
        failures_ = 0;
        return Outcome::Unlocked;
    }
    if (++failures_ >= kMaxFailures) {
        failures_ = 0;
        waitUntil_ = now.addSecs(kWaitSeconds);
    }
    return Outcome::Wrong;
}

int PinLock::secondsLeft(const QDateTime& now) const {
    if (!waitUntil_.isValid() || now >= waitUntil_) return 0;
    return int(now.secsTo(waitUntil_));
}

}  // namespace tetherstudio

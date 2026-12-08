#pragma once

#include <QByteArray>
#include <QDateTime>
#include <QString>

namespace tetherstudio {

/// PIN de 4 dígitos del modo cliente. Nunca se guarda en claro: sal aleatoria y
/// PBKDF2-SHA-256. Tras 3 fallos seguidos hay que esperar 30 s.
class PinLock {
public:
    static constexpr int kDigits = 4;
    static constexpr int kMaxFailures = 3;
    static constexpr int kWaitSeconds = 30;

    struct Stored {
        QString salt;  ///< hexadecimal
        QString hash;  ///< SHA-256 en hexadecimal
        bool isEmpty() const { return hash.isEmpty(); }
    };
    enum class Outcome { Unlocked, Wrong, Waiting };

    static constexpr int kMaxLongDigits = 6;

    static bool isValidPin(const QString& pin);
    /// PIN de kDigits a kMaxLongDigits cifras ASCII (lo usa Selección para Android).
    static bool isValidLongPin(const QString& pin);
    static Stored store(const QString& pin);
    static bool matches(const Stored& stored, const QString& pin);

    Outcome attempt(const Stored& stored, const QString& pin, const QDateTime& now);
    int secondsLeft(const QDateTime& now) const;

private:
    int failures_ = 0;
    QDateTime waitUntil_;
};

}  // namespace tetherstudio

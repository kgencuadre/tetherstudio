#include <QtTest>

#include "core/util/PinLock.h"

using namespace tetherstudio;

// PIN del modo cliente: 4 dígitos, guardado con sal y SHA-256, espera de 30 s
// después de 3 fallos.
class TstPinLock : public QObject {
    Q_OBJECT
private slots:
    void onlyFourDigits() {
        QVERIFY(PinLock::isValidPin("0429"));
        QVERIFY(!PinLock::isValidPin("429"));
        QVERIFY(!PinLock::isValidPin("04291"));
        QVERIFY(!PinLock::isValidPin("12a4"));
        QVERIFY(!PinLock::isValidPin("١٢٣٤"));  // solo cifras ASCII
    }

    // Selección (Android) comparte PinLock y admite PIN de 4 a 6 cifras.
    void longPinsFourToSixDigits() {
        QVERIFY(PinLock::isValidLongPin("0429"));
        QVERIFY(PinLock::isValidLongPin("042913"));
        QVERIFY(!PinLock::isValidLongPin("429"));
        QVERIFY(!PinLock::isValidLongPin("0429133"));
        QVERIFY(!PinLock::isValidLongPin("04a913"));
        QVERIFY(!PinLock::isValidLongPin("١٢٣٤٥"));
        QVERIFY(!PinLock::isValidPin("042913"));  // el escritorio sigue con 4
        const PinLock::Stored s = PinLock::store("042913");
        QVERIFY(PinLock::matches(s, "042913"));
        QVERIFY(!PinLock::matches(s, "042914"));
        QVERIFY(!PinLock::matches(s, "0429"));
    }

    void storedHashedWithSalt() {
        const PinLock::Stored a = PinLock::store("1234");
        const PinLock::Stored b = PinLock::store("1234");
        QVERIFY(!a.hash.contains("1234"));
        QCOMPARE(a.hash.size(), 64);  // SHA-256 en hexadecimal
        QVERIFY(a.salt != b.salt);    // sal distinta cada vez
        QVERIFY(a.hash != b.hash);
        QVERIFY(PinLock::matches(a, "1234"));
        QVERIFY(!PinLock::matches(a, "1235"));
        QVERIFY(!PinLock::matches({}, "1234"));  // sin PIN guardado, nada coincide
    }

    void threeFailuresMeanThirtySeconds() {
        const PinLock::Stored pin = PinLock::store("2468");
        PinLock lock;
        const QDateTime t0 = QDateTime::currentDateTimeUtc();
        QCOMPARE(lock.attempt(pin, "0000", t0), PinLock::Outcome::Wrong);
        QCOMPARE(lock.attempt(pin, "0000", t0), PinLock::Outcome::Wrong);
        QCOMPARE(lock.attempt(pin, "0000", t0), PinLock::Outcome::Wrong);
        // Ahora espera, aunque el PIN sea el bueno.
        QCOMPARE(lock.attempt(pin, "2468", t0.addSecs(10)), PinLock::Outcome::Waiting);
        QCOMPARE(lock.secondsLeft(t0.addSecs(10)), 20);
        QCOMPARE(lock.attempt(pin, "2468", t0.addSecs(31)), PinLock::Outcome::Unlocked);
        QCOMPARE(lock.secondsLeft(t0.addSecs(31)), 0);
        // Acertar pone el contador a cero.
        QCOMPARE(lock.attempt(pin, "1111", t0.addSecs(40)), PinLock::Outcome::Wrong);
        QCOMPARE(lock.attempt(pin, "1111", t0.addSecs(40)), PinLock::Outcome::Wrong);
        QCOMPARE(lock.attempt(pin, "2468", t0.addSecs(40)), PinLock::Outcome::Unlocked);
        QCOMPARE(lock.attempt(pin, "1111", t0.addSecs(41)), PinLock::Outcome::Wrong);
        QCOMPARE(lock.secondsLeft(t0.addSecs(41)), 0);
    }
};

QTEST_GUILESS_MAIN(TstPinLock)
#include "tst_pin_lock.moc"

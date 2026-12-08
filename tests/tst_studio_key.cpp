#include <QSettings>
#include <QtTest>

#include "core/network/StudioKey.h"

using namespace tetherstudio;

// Clave del estudio: la comparten los puestos y va en cada petición entre ellos.
class TstStudioKey : public QObject {
    Q_OBJECT
    QTemporaryDir dir_;

private slots:
    void generatesGroupedBase32Keys() {
        const QString key = StudioKey::generate();
        // 32 bytes en base32 son 52 letras, en grupos de 4 con guiones.
        QCOMPARE(key.size(), 52 + 12);
        QCOMPARE(key.count('-'), 12);
        QVERIFY(QRegularExpression("^([A-Z2-7]{4}-){12}[A-Z2-7]{4}$").match(key).hasMatch());
        QVERIFY(StudioKey::isValid(key));
        QVERIFY(StudioKey::generate() != key);
    }

    void acceptsKeysTypedByHand() {
        const QString key = StudioKey::generate();
        QString typed = key.toLower();
        typed.replace('-', ' ');
        QVERIFY(StudioKey::isValid(typed));
        QCOMPARE(StudioKey::normalize(typed), StudioKey::normalize(key));
        QVERIFY(StudioKey::matches(typed, key));
    }

    void refusesBrokenKeys() {
        const QString key = StudioKey::generate();
        QVERIFY(!StudioKey::isValid(""));
        QVERIFY(!StudioKey::isValid(key.left(key.size() - 1)));
        QVERIFY(!StudioKey::isValid(key + "A"));
        QVERIFY(!StudioKey::isValid(QString(key).replace(0, 1, "1")));  // fuera del alfabeto
        QVERIFY(!StudioKey::isValid(QString(52, 'Z')));  // sobran bits al final
    }

    void comparesWholeKeys() {
        const QString key = StudioKey::generate();
        QString other = key;
        other[other.size() - 2] = other.at(other.size() - 2) == 'A' ? 'B' : 'A';
        QVERIFY(StudioKey::matches(key, key));
        QVERIFY(!StudioKey::matches(key, other));
        QVERIFY(!StudioKey::matches(key, key.left(10)));
        QVERIFY(!StudioKey::matches("", ""));  // sin clave no entra nadie
    }

    void savesAndLoadsFromSettings() {
        QSettings settings(dir_.filePath("ajustes.ini"), QSettings::IniFormat);
        QVERIFY(StudioKey::load(settings).isEmpty());
        QVERIFY(!StudioKey::save(settings, "no vale"));
        QVERIFY(StudioKey::load(settings).isEmpty());
        const QString key = StudioKey::generate();
        QVERIFY(StudioKey::save(settings, key.toLower()));
        QCOMPARE(StudioKey::load(settings), key);
        // Una clave dañada en los ajustes no se usa.
        settings.setValue(StudioKey::kSettingsKey, "ROTA");
        QVERIFY(StudioKey::load(settings).isEmpty());
    }
};

QTEST_GUILESS_MAIN(TstStudioKey)
#include "tst_studio_key.moc"

#include <QtTest>

#include "app/ClientModeController.h"
#include "app/StudioProfiles.h"

using namespace tetherstudio;

// Modo cliente: se activa con un PIN (dos veces), el candado bloquea y solo el
// PIN lo abre; «Olvidé el PIN» lo borra y apaga el modo.
class TstClientMode : public QObject {
    Q_OBJECT
    QTemporaryDir dir_;
private slots:
    void enableLockUnlockAndForget() {
        QSettings s(dir_.filePath("c.ini"), QSettings::IniFormat);
        StudioProfiles profiles(&s);
        ClientModeController client(&profiles, &s);
        QVERIFY(!client.enable("1234", "1234"));  // sin perfil no hay modo cliente
        profiles.create("Estudio");
        client.profileChanged();

        QVERIFY(!client.enable("1234", "1243"));  // no coinciden
        QVERIFY(!client.enable("12", "12"));      // no son 4 dígitos
        QVERIFY(client.enable("1234", "1234"));
        QVERIFY(client.enabled());
        QVERIFY(!profiles.active()->pinHash.contains("1234"));

        client.lock();
        QVERIFY(client.locked());
        QCOMPARE(client.unlock("0000"), QString("wrong"));
        QVERIFY(client.locked());
        QCOMPARE(client.unlock("1234"), QString("ok"));
        QVERIFY(!client.locked());

        // Cambiar el PIN pide el actual.
        QVERIFY(!client.changePin("9999", "5678", "5678"));
        QVERIFY(client.changePin("1234", "5678", "5678"));
        client.lock();
        QCOMPARE(client.unlock("1234"), QString("wrong"));
        QCOMPARE(client.unlock("5678"), QString("ok"));

        // Tres fallos: espera.
        client.lock();
        for (int i = 0; i < 3; ++i) client.unlock("0000");
        QCOMPARE(client.unlock("5678"), QString("wait"));
        QVERIFY(client.waitSeconds() > 0);

        // Con el candado no se borra ni se cambia nada.
        client.forgetPin();
        QVERIFY(client.enabled());
        QVERIFY(!client.changePin("5678", "1111", "1111"));
        // El candado sobrevive a un reinicio de la app.
        {
            ClientModeController again(&profiles, &s);
            QVERIFY(again.locked());
        }
    }

    void forgetPinWhenUnlocked() {
        QSettings s(dir_.filePath("f.ini"), QSettings::IniFormat);
        StudioProfiles profiles(&s);
        profiles.create("Estudio");
        ClientModeController client(&profiles, &s);
        QVERIFY(client.enable("1234", "1234"));
        // «Cambiar PIN» también espera tras 3 fallos.
        for (int i = 0; i < 3; ++i) QVERIFY(!client.changePin("0000", "5555", "5555"));
        QVERIFY(client.waitSeconds() > 0);
        QVERIFY(!client.changePin("1234", "5555", "5555"));
        client.forgetPin();
        QVERIFY(!client.enabled());
        QVERIFY(!client.locked());
        QVERIFY(profiles.active()->pinHash.isEmpty());
    }

    void exportAllowedOnlyIfTheProfileSaysSo() {
        QSettings s(dir_.filePath("e.ini"), QSettings::IniFormat);
        StudioProfiles profiles(&s);
        profiles.create("Estudio");
        ClientModeController client(&profiles, &s);
        QVERIFY(client.enable("1111", "1111"));
        client.lock();
        QVERIFY(!client.canExport());
        client.setCanExport(true);  // con el candado, los ajustes no cambian
        QVERIFY(!client.canExport());
        QCOMPARE(client.unlock("1111"), QString("ok"));
        client.setCanExport(true);
        client.lock();
        QVERIFY(client.canExport());
        // Un ajuste dañado no deja un PIN a medias.
        QVERIFY(!profiles.update("pinHash", "no-es-hex"));
    }
};

QTEST_MAIN(TstClientMode)
#include "tst_client_mode.moc"

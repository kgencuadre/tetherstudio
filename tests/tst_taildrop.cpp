#include <QtTest>

#include "PlatformSkips.h"
#include "core/network/Taildrop.h"

using namespace tetherstudio;

// Envío por Taildrop (CAP-73) con una herramienta «tailscale» falsa: un script
// que responde a «status --json» y a «file cp», y deja constancia de lo enviado.
class TstTaildrop : public QObject {
    Q_OBJECT

    QTemporaryDir dir_;

    static QByteArray statusJson() {
        return R"({"Self":{"HostName":"estudio","DNSName":"estudio.tail1.ts.net.","OS":"macOS","Online":true},
"Peer":{
 "nodekey:a":{"HostName":"pc-oficina","DNSName":"pc-oficina.tail1.ts.net.","OS":"windows","Online":true},
 "nodekey:b":{"HostName":"iMac de Kevin","DNSName":"imac-kevin.tail1.ts.net.","OS":"macOS","Online":true},
 "nodekey:c":{"HostName":"portatil","DNSName":"portatil.tail1.ts.net.","OS":"macOS","Online":false},
 "nodekey:d":{"HostName":"raro","DNSName":"mal;rm -rf.tail1.ts.net.","OS":"linux","Online":true}
}})";
    }

    // Script que imita la herramienta; «offline» hace que el envío falle como con
    // un equipo apagado.
    QString fakeCli(const QString& mode) {
        const QString path = dir_.filePath("tailscale-" + mode);
        QFile f(path);
        if (!f.open(QIODevice::WriteOnly)) return {};
        QByteArray script = "#!/bin/sh\n";
        // Como el programa de la app de macOS: abierto desde otra app intenta
        // mostrar su ventana (y sale con 0) si no se le pide que sea herramienta.
        if (mode == "macapp")
            script +=
                "[ \"$TAILSCALE_BE_CLI\" = 1 ] || "
                "{ echo 'The Tailscale GUI failed to start: (CLIError error 3.)'; exit 0; }\n";
        if (mode == "garbled") script += "echo 'algo que no es una respuesta'; exit 0\n";
        script += "if [ \"$1\" = status ]; then cat <<'JSON'\n" + statusJson() +
                  "\nJSON\nexit 0; fi\n"
                  "if [ \"$1\" = file ] && [ \"$2\" = cp ]; then\n";
        if (mode == "offline")
            script += "  echo 'tailscale: imac-kevin is offline' >&2; exit 1\n";
        else
            // file cp --name=<archivo> - <equipo>: con el texto por la entrada estándar
            // (app de macOS); file cp <archivo> <equipo>: con un archivo (Windows, Linux).
            script +=
                "  if [ \"$4\" = - ]; then\n"
                "    cat > \"" +
                dir_.filePath("recibido.txt").toUtf8() +
                "\"\n"
                "    echo \"$3 $5\" > \"" +
                dir_.filePath("destino").toUtf8() +
                "\"; exit 0\n"
                "  fi\n"
                "  [ -f \"$3\" ] || exit 4\n"
                "  cat \"$3\" > \"" +
                dir_.filePath("recibido.txt").toUtf8() +
                "\"\n"
                "  echo \"$(basename \"$3\") $4\" > \"" +
                dir_.filePath("destino").toUtf8() + "\"; exit 0\n";
        script += "fi\nexit 2\n";
        f.write(script);
        f.close();
        f.setPermissions(f.permissions() | QFileDevice::ExeOwner);
        return path;
    }

private slots:
    void initTestCase() { QVERIFY(dir_.isValid()); }

    void devicesListOnlineFirstAndMacsFirst() {
        const auto devices = Taildrop::parseStatus(statusJson());
        // El equipo propio no aparece y el nombre inválido se descarta.
        QCOMPARE(devices.size(), 3);
        QCOMPARE(devices.at(0).name, QString("imac-kevin"));
        QCOMPARE(devices.at(0).label, QString("iMac de Kevin"));
        QVERIFY(devices.at(0).online);
        QCOMPARE(devices.at(1).name, QString("pc-oficina"));
        QCOMPARE(devices.at(2).name, QString("portatil"));
        QVERIFY(!devices.at(2).online);
        QVERIFY(Taildrop::parseStatus("esto no es json").isEmpty());
    }

    void stoppedTailscaleIsDetected() {
        QVERIFY(Taildrop::isStopped(R"({"BackendState":"Stopped","Peer":{}})"));
        QVERIFY(Taildrop::isStopped(R"({"BackendState":"NeedsLogin"})"));
        QVERIFY(!Taildrop::isStopped(R"({"BackendState":"Running"})"));
        QVERIFY(!Taildrop::isStopped(statusJson()));  // sin el campo: se asume en marcha
    }

    void validatesDeviceNames() {
        QVERIFY(Taildrop::isValidDevice("imac-kevin"));
        QVERIFY(Taildrop::isValidDevice("100.64.0.2"));
        QVERIFY(!Taildrop::isValidDevice(""));
        QVERIFY(!Taildrop::isValidDevice("imac kevin"));
        QVERIFY(!Taildrop::isValidDevice("-imac"));
        QVERIFY(!Taildrop::isValidDevice("a;rm"));
        QVERIFY(!Taildrop::isValidDevice("iMac:"));
    }

    void listsAndSendsWithTheCli() {
        TETHERSTUDIO_SKIP_WITHOUT_SHELL();
        Taildrop drop(fakeCli("ok"));
        QSignalSpy listed(&drop, &Taildrop::devicesListed);
        drop.listDevices();
        QTRY_COMPARE_WITH_TIMEOUT(listed.count(), 1, 5000);
        QCOMPARE(listed.first().at(0).value<QVector<Taildrop::Device>>().size(), 3);
        QVERIFY(listed.first().at(1).toString().isEmpty());

        QSignalSpy done(&drop, &Taildrop::finished);
        drop.setInput(Taildrop::Input::Stdin);
        drop.send("DSC1.ARW, DSC2.ARW", "Boda Lucía.txt", "imac-kevin");
        QTRY_COMPARE_WITH_TIMEOUT(done.count(), 1, 5000);
        QCOMPARE(done.first().at(0).value<Taildrop::Result>(), Taildrop::Result::Sent);
        QFile got(dir_.filePath("recibido.txt"));
        QVERIFY(got.open(QIODevice::ReadOnly));
        QCOMPARE(QString::fromUtf8(got.readAll()), QString("DSC1.ARW, DSC2.ARW"));
        QFile target(dir_.filePath("destino"));
        QVERIFY(target.open(QIODevice::ReadOnly));
        // macOS descompone los acentos al pasar argumentos (NFD): se compara normalizado.
        QCOMPARE(
            QString::fromUtf8(target.readAll().trimmed()).normalized(QString::NormalizationForm_C),
            QString("--name=Boda Lucía.txt imac-kevin:"));
    }

    // En Windows el texto por la entrada estándar se quedaba «enviando» para siempre:
    // fuera de la app de macOS se envía un archivo de verdad, que luego se borra.
    void outsideTheMacAppARealFileIsSent() {
        TETHERSTUDIO_SKIP_WITHOUT_SHELL();
        QVERIFY(Taildrop::needsStdin("/Applications/Tailscale.app/Contents/MacOS/Tailscale"));
        QVERIFY(!Taildrop::needsStdin("C:/Program Files/Tailscale/tailscale.exe"));
        QVERIFY(!Taildrop::needsStdin("/opt/homebrew/bin/tailscale"));
        Taildrop drop(fakeCli("ok"));
        QCOMPARE(drop.input(), Taildrop::Input::File);
        QSignalSpy done(&drop, &Taildrop::finished);
        drop.send("DSC1.ARW, DSC2.ARW", "Boda Lucía", "imac-kevin");
        QTRY_COMPARE_WITH_TIMEOUT(done.count(), 1, 5000);
        QCOMPARE(done.first().at(0).value<Taildrop::Result>(), Taildrop::Result::Sent);
        QFile got(dir_.filePath("recibido.txt"));
        QVERIFY(got.open(QIODevice::ReadOnly));
        QCOMPARE(QString::fromUtf8(got.readAll()), QString("DSC1.ARW, DSC2.ARW"));
        QFile target(dir_.filePath("destino"));
        QVERIFY(target.open(QIODevice::ReadOnly));
        QCOMPARE(
            QString::fromUtf8(target.readAll().trimmed()).normalized(QString::NormalizationForm_C),
            QString("Boda Lucía.txt imac-kevin:"));
    }

    // Cada envío lleva fecha y hora: el equipo de destino nunca dice «ya existe».
    void everySendHasItsOwnName() {
        const QDateTime at(QDate(2026, 12, 4), QTime(18, 5, 9));
        QCOMPARE(Taildrop::stampedName("Boda Lucía", at),
                 QString("Boda Lucía 2026-12-04 18-05-09"));
        QCOMPARE(Taildrop::stampedName("lista.txt", at), QString("lista 2026-12-04 18-05-09"));
        QCOMPARE(Taildrop::stampedName("", at), QString("lista 2026-12-04 18-05-09"));
    }

    void macAppBinaryIsAskedToActAsCli() {
        TETHERSTUDIO_SKIP_WITHOUT_SHELL();
        qunsetenv("TAILSCALE_BE_CLI");  // como al abrir la app desde el Finder
        Taildrop drop(fakeCli("macapp"));
        QSignalSpy listed(&drop, &Taildrop::devicesListed);
        drop.listDevices();
        QTRY_COMPARE_WITH_TIMEOUT(listed.count(), 1, 5000);
        QCOMPARE(listed.first().at(0).value<QVector<Taildrop::Device>>().size(), 3);

        QFile::remove(dir_.filePath("recibido.txt"));
        QSignalSpy done(&drop, &Taildrop::finished);
        drop.setInput(Taildrop::Input::Stdin);
        drop.send("DSC9.ARW", "lista.txt", "imac-kevin");
        QTRY_COMPARE_WITH_TIMEOUT(done.count(), 1, 5000);
        QCOMPARE(done.first().at(0).value<Taildrop::Result>(), Taildrop::Result::Sent);
        QVERIFY(QFile::exists(dir_.filePath("recibido.txt")));  // de verdad se envió
    }

    void unreadableAnswerIsAnErrorNotAnEmptyNetwork() {
        TETHERSTUDIO_SKIP_WITHOUT_SHELL();
        Taildrop drop(fakeCli("garbled"));
        QSignalSpy listed(&drop, &Taildrop::devicesListed);
        drop.listDevices();
        QTRY_COMPARE_WITH_TIMEOUT(listed.count(), 1, 5000);
        QVERIFY(listed.first().at(1).toString().contains("algo que no es una respuesta"));
    }

    void offlineDeviceIsReported() {
        TETHERSTUDIO_SKIP_WITHOUT_SHELL();
        Taildrop drop(fakeCli("offline"));
        QSignalSpy done(&drop, &Taildrop::finished);
        drop.send("DSC1.ARW", "lista.txt", "imac-kevin");
        QTRY_COMPARE_WITH_TIMEOUT(done.count(), 1, 5000);
        QCOMPARE(done.first().at(0).value<Taildrop::Result>(), Taildrop::Result::Offline);
    }

    void missingCliIsReportedWithoutHanging() {
        Taildrop drop(dir_.filePath("no-existe"));
        QSignalSpy listed(&drop, &Taildrop::devicesListed);
        QSignalSpy done(&drop, &Taildrop::finished);
        drop.listDevices();
        drop.send("x", "lista.txt", "imac-kevin");
        QTRY_COMPARE_WITH_TIMEOUT(done.count(), 1, 3000);
        QCOMPARE(done.first().at(0).value<Taildrop::Result>(), Taildrop::Result::NotInstalled);
        QTRY_COMPARE_WITH_TIMEOUT(listed.count(), 1, 3000);
        QVERIFY(!listed.first().at(1).toString().isEmpty());
    }

    void invalidDeviceIsRefusedBeforeRunning() {
        Taildrop drop(fakeCli("ok"));
        QSignalSpy done(&drop, &Taildrop::finished);
        drop.send("x", "lista.txt", "imac;reboot");
        QTRY_COMPARE_WITH_TIMEOUT(done.count(), 1, 3000);
        QCOMPARE(done.first().at(0).value<Taildrop::Result>(), Taildrop::Result::Failed);
    }
};

QTEST_GUILESS_MAIN(TstTaildrop)
#include "tst_taildrop.moc"

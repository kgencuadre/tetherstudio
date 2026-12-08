#include <QtTest>

#include "core/camera/KnownCameras.h"

using namespace tetherstudio;

// «Mis cámaras»: las cámaras que este puesto ya usó, con una sola automática.
// Se guarda en los ajustes del equipo, no en el perfil.
class TstKnownCameras : public QObject {
    Q_OBJECT

    QTemporaryDir dir_;
    std::unique_ptr<QSettings> settings_;

private slots:
    void init() {
        settings_ = std::make_unique<QSettings>(dir_.filePath("k.ini"), QSettings::IniFormat);
        settings_->clear();
    }

    void newCamerasAreManualAndKeepTheirName() {
        KnownCameras known(settings_.get());
        QVERIFY(known.remember("wifi:192.168.2.31", "Cámara A"));
        QVERIFY(known.remember("usb", "ILCE-7C"));
        QVERIFY(!known.remember("wifi:192.168.2.31", "Otro nombre"));  // ya estaba
        QCOMPARE(known.all().size(), 2);
        QCOMPARE(known.nameOf("wifi:192.168.2.31"), QString("Cámara A"));
        QVERIFY(known.autoSource().isEmpty());
    }

    // La identidad se completa por partes y nunca se cambia por la de otro aparato.
    void identityIsRememberedAndNeverSwapped() {
        KnownCameras known(settings_.get());
        QVERIFY(!known.setIdentity("wifi:10.0.0.5", {"10:a5:d0:00:00:0a", {}}));  // no guardada
        known.remember("wifi:10.0.0.5", "Cámara A");
        QVERIFY(known.setIdentity("wifi:10.0.0.5", {{}, "uuid:a"}));
        QVERIFY(known.setIdentity("wifi:10.0.0.5", {"10:a5:d0:00:00:0a", {}}));
        QCOMPARE(known.identityOf("wifi:10.0.0.5").mac, QString("10:a5:d0:00:00:0a"));
        QCOMPARE(known.identityOf("wifi:10.0.0.5").udn, QString("uuid:a"));
        QVERIFY(!known.setIdentity("wifi:10.0.0.5", {"10:a5:d0:00:00:0b", {}}));  // otra
        QCOMPARE(known.identityOf("wifi:10.0.0.5").mac, QString("10:a5:d0:00:00:0a"));
        QVERIFY(known.forget("wifi:10.0.0.5"));
        QVERIFY(known.identityOf("wifi:10.0.0.5").isEmpty());
    }

    // La cámara pasa a su IP nueva con su nombre, su identidad y la automática.
    void relocateKeepsNameIdentityAndAutomatic() {
        KnownCameras known(settings_.get());
        known.remember("usb", "USB");
        known.remember("wifi:192.168.2.31", "Cámara A");
        known.remember("wifi:192.168.1.128", {});  // registro viejo de esa IP
        known.setIdentity("wifi:192.168.2.31", {"10:a5:d0:00:00:0a", {}});
        known.setAutoSource("wifi:192.168.2.31");
        known.relocate({{"wifi:192.168.2.31", "wifi:192.168.1.128"}});
        QCOMPARE(known.all().size(), 2);
        QCOMPARE(known.all().at(1).source, QString("wifi:192.168.1.128"));
        QCOMPARE(known.nameOf("wifi:192.168.1.128"), QString("Cámara A"));
        QVERIFY(!known.contains("wifi:192.168.2.31"));
        QCOMPARE(known.identityOf("wifi:192.168.1.128").mac, QString("10:a5:d0:00:00:0a"));
        QCOMPARE(known.autoSource(), QString("wifi:192.168.1.128"));
    }

    void relocateSwapsTwoCamerasAndRenamesGenericNames() {
        KnownCameras known(settings_.get());
        known.remember("wifi:10.0.0.5", "Cámara A");
        known.remember("wifi:10.0.0.6", {});  // «Cámara en 10.0.0.6»
        known.setIdentity("wifi:10.0.0.5", {"10:a5:d0:00:00:0a", {}});
        known.setIdentity("wifi:10.0.0.6", {"10:a5:d0:00:00:0b", {}});
        known.relocate({{"wifi:10.0.0.5", "wifi:10.0.0.6"}, {"wifi:10.0.0.6", "wifi:10.0.0.5"}});
        QCOMPARE(known.nameOf("wifi:10.0.0.6"), QString("Cámara A"));
        QCOMPARE(known.nameOf("wifi:10.0.0.5"), QString("Cámara en 10.0.0.5"));
        QCOMPARE(known.identityOf("wifi:10.0.0.6").mac, QString("10:a5:d0:00:00:0a"));
        QCOMPARE(known.identityOf("wifi:10.0.0.5").mac, QString("10:a5:d0:00:00:0b"));
    }

    void onlyOneIsAutomatic() {
        KnownCameras known(settings_.get());
        known.remember("usb", "USB");
        known.remember("wifi:10.0.0.2", "B");
        known.setAutoSource("usb");
        known.setAutoSource("wifi:10.0.0.2");
        QCOMPARE(known.autoSource(), QString("wifi:10.0.0.2"));
        known.setAutoSource({});
        QVERIFY(known.autoSource().isEmpty());
    }

    void renameForgetAndPersist() {
        {
            KnownCameras known(settings_.get());
            known.remember("wifi:10.0.0.2", "B");
            known.remember("wifi:10.0.0.3", "C");
            known.setAutoSource("wifi:10.0.0.3");
            QVERIFY(known.rename("wifi:10.0.0.2", "  Cámara B  "));
            QVERIFY(!known.rename("wifi:10.0.0.2", "   "));  // sin nombre no
            QVERIFY(known.forget("wifi:10.0.0.3"));
            QVERIFY(known.autoSource().isEmpty());  // la automática olvidada deja de serlo
        }
        KnownCameras again(settings_.get());
        QCOMPARE(again.all().size(), 1);
        QCOMPARE(again.nameOf("wifi:10.0.0.2"), QString("Cámara B"));
    }

    void migratesTheOldSingleCameraSettingsOnce() {
        settings_->setValue("camera/source", "wifi:192.168.2.31");
        settings_->setValue("camera/knownWifi",
                            QStringList{"192.168.2.31|ILCE-7C", "192.168.2.40|Estudio 2"});
        {
            KnownCameras known(settings_.get());
            known.migrate("wifi:192.168.2.31", true);
            QCOMPARE(known.all().size(), 2);
            QCOMPARE(known.autoSource(), QString("wifi:192.168.2.31"));
            known.setAutoSource({});
        }
        KnownCameras again(settings_.get());
        again.migrate("wifi:192.168.2.31", true);  // ya se hizo: no vuelve a marcarla
        QVERIFY(again.autoSource().isEmpty());
    }

    void migrationWithoutAutoConnectLeavesAllManual() {
        KnownCameras known(settings_.get());
        known.migrate("usb", false);
        QVERIFY(known.autoSource().isEmpty());
        QCOMPARE(known.all().size(), 1);  // el USB elegido queda en la lista
    }

    void demoAndFolderAreNotRemembered() {
        KnownCameras known(settings_.get());
        QVERIFY(!known.remember("mock", "Demostración"));
        QVERIFY(!known.remember("folder:/tmp/x", "Carpeta"));
        QVERIFY(known.all().isEmpty());
        known.migrate("mock", true);
        QVERIFY(known.autoSource().isEmpty());
    }
};

QTEST_GUILESS_MAIN(TstKnownCameras)
#include "tst_known_cameras.moc"

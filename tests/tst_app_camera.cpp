#include <QtTest>

#include "AppFixture.h"

// Cámaras: origen, Wi-Fi, «Mis cámaras», varias a la vez y avisos de conexión.
class TstAppCamera : public QObject, private AppFixture {
    Q_OBJECT

private slots:
    void init() {
        QVERIFY(dir_.isValid());
        resetSettings();
    }

    void changingSourceRestartsCameraWithoutBlocking() {
        int created = 0;
        AppController app(
            [&created](const QString& source) -> std::unique_ptr<CameraBackend> {
                ++created;
                auto mock = std::make_unique<MockBackend>();
                mock->setAutoInterval(source == "mock" ? 0 : 0);
                return mock;
            },
            settings_.get());
        QSignalSpy camera(&app, &AppController::cameraChanged);
        app.startCamera();
        QTRY_COMPARE_WITH_TIMEOUT(app.cameraState(), QString("connected"), 3000);
        app.setCameraSource("folder:/tmp");
        QCOMPARE(app.cameraSource(), QString("folder:/tmp"));
        QTRY_COMPARE_WITH_TIMEOUT(created, 2, 3000);
        QTRY_COMPARE_WITH_TIMEOUT(app.cameraState(), QString("connected"), 3000);
    }

    void captureNeedsAnOpenSession() {
        AppController app(scripted(0), settings_.get());
        app.startCamera();
        QTRY_COMPARE_WITH_TIMEOUT(app.cameraState(), QString("connected"), 3000);
        app.capture();
        QVERIFY(app.message().contains("sesión"));
        QVERIFY(app.exportText(0, 0, 0).isEmpty());
    }

    void rapidSourceChangesEndOnTheLastOne() {
        settings_->setValue("camera/source", "usb");  // sin modo demostración
        QStringList created;
        AppController app(
            [&created](const QString& source) -> std::unique_ptr<CameraBackend> {
                created << source;
                return std::make_unique<MockBackend>();
            },
            settings_.get());
        app.startCamera();
        QTRY_COMPARE_WITH_TIMEOUT(app.cameraState(), QString("connected"), 3000);
        app.setCameraSource("folder:/a");
        app.setCameraSource("folder:/b");
        app.setCameraSource("folder:/c");
        QTRY_COMPARE_WITH_TIMEOUT(app.cameraState(), QString("connected"), 3000);
        QCOMPARE(created.last(), QString("folder:/c"));
        QCOMPARE(created.size(), 2);  // la primera y solo la última, sin cámaras intermedias
    }

    void demoIsASwitchNotASource() {
        // Ajustes viejos con «mock» como origen pasan a USB + modo demostración.
        AppController app(scripted(0), settings_.get());
        QVERIFY(app.demoMode());
        QCOMPARE(app.cameraSource(), QString("usb"));
        QCOMPARE(app.effectiveSource(), QString("mock"));
        app.setDemoMode(false);
        QCOMPARE(app.effectiveSource(), QString("usb"));
        app.setCameraSource("folder:/tmp");
        app.setDemoMode(true);
        QCOMPARE(app.effectiveSource(), QString("mock"));
        QCOMPARE(app.cameraSource(), QString("folder:/tmp"));  // se recuerda al apagarlo
    }

    void choosingAWifiCameraTurnsDemoOffAndUsesItsName() {
        QStringList created;
        AppController app(
            [&created](const QString& source) -> std::unique_ptr<CameraBackend> {
                created << source;
                return std::make_unique<MockBackend>();
            },
            settings_.get());
        app.cameraDeck()->knownCameras().remember("wifi:192.168.2.31", "ILCE-7C");
        QVERIFY(app.cameraDeck()->connectCamera("wifi:192.168.2.31"));
        QVERIFY(!app.demoMode());
        QCOMPARE(app.cameraSource(), QString("wifi:192.168.2.31"));
        QCOMPARE(app.wifiCameraName(), QString("ILCE-7C"));
        QTRY_COMPARE_WITH_TIMEOUT(app.cameraState(), QString("connected"), 3000);
        QCOMPARE(created.last(), QString("wifi:192.168.2.31"));
        // El nombre llega con «connected», un instante después del estado.
        QTRY_COMPARE_WITH_TIMEOUT(app.cameraModel(), QString("ILCE-7C · Wi-Fi"), 3000);
        QCOMPARE(AppController::defaultBackend("wifi:192.168.2.31")->name(), QString("Wi-Fi"));
    }

    void wifiCamerasAreRememberedAndAutoConnectRespectsInterruptions() {
        settings_->setValue("camera/source", "usb");
        {
            AppController app([](const QString&) { return std::make_unique<MockBackend>(); },
                              settings_.get());
            QVERIFY(!app.connectIp("192.168.1"));  // no es una IP
            QVERIFY(app.connectIp(" 192.168.2.31 "));
            QTRY_COMPARE_WITH_TIMEOUT(app.cameraState(), QString("connected"), 3000);
            // Se anota en «Mis cámaras» al terminar de conectar.
            QTRY_VERIFY_WITH_TIMEOUT(
                !cameraIn(app.cameraDeck()->known(), "wifi:192.168.2.31").isEmpty(), 3000);
        }
        {
            // Se recuerda; «olvidar» la quita.
            AppController app([](const QString&) { return std::make_unique<MockBackend>(); },
                              settings_.get());
            QVERIFY(!cameraIn(app.cameraDeck()->known(), "wifi:192.168.2.31").isEmpty());
            app.cameraDeck()->forget("wifi:192.168.2.31");
            QVERIFY(cameraIn(app.cameraDeck()->known(), "wifi:192.168.2.31").isEmpty());
        }
        // Cierre a mitad de conectar: al volver no reintenta solo.
        settings_->setValue("camera/connectingAtExit", true);
        AppController again([](const QString&) { return std::make_unique<MockBackend>(); },
                            settings_.get());
        again.autoStart();
        QTest::qWait(300);
        QCOMPARE(again.cameraState(), QString("disconnected"));
        again.setAutoConnect(false);
        again.autoStart();
        QTest::qWait(300);
        QCOMPARE(again.cameraState(), QString("disconnected"));
        again.setAutoConnect(true);
        again.autoStart();
        QTRY_COMPARE_WITH_TIMEOUT(again.cameraState(), QString("connected"), 3000);
    }

    void homeHidesPairedCamerasUntilTheNetworkSeesThem() {
        settings_->setValue("camera/source", "usb");
        settings_->setValue("station/camerasMigrated", true);
        settings_->setValue("station/cameras", QStringList{"wifi:10.9.9.1|Cámara A"});
        AppController app(scripted(0), settings_.get());
        CameraDeck* deck = app.cameraDeck();
        // Emparejada pero ausente: ni en Inicio ni en «+ Cámara».
        QVERIFY(cameraIn(deck->listed(), "wifi:10.9.9.1").isEmpty());
        QVERIFY(cameraIn(deck->addable(), "wifi:10.9.9.1").isEmpty());
        QVERIFY(!cameraIn(deck->addable(), "usb").isEmpty());  // el USB no se anuncia

        QSignalSpy changed(deck, &CameraDeck::changed);
        const QDateTime seen = QDateTime::currentDateTimeUtc();
        announce(app, "10.9.9.1", "ILCE-7C", seen);
        announce(app, "10.9.9.2", "ILCE-7RM4", seen);
        QVERIFY(changed.count() > 0);  // la pantalla se entera
        const QVariantMap paired = cameraIn(deck->listed(), "wifi:10.9.9.1");
        QVERIFY(paired.value("paired").toBool());
        QVERIFY(!paired.value("inUse").toBool());
        QCOMPARE(paired.value("name").toString(), QString("Cámara A"));  // su nombre manda
        QCOMPARE(paired.value("address").toString(), QString("10.9.9.1"));
        QCOMPARE(paired.value("manufacturer").toString(), QString("Sony"));
        const QVariantMap fresh = cameraIn(deck->listed(), "wifi:10.9.9.2");
        QVERIFY(!fresh.value("paired").toBool());
        QCOMPARE(fresh.value("name").toString(), QString("ILCE-7RM4"));
        QVERIFY(!cameraIn(deck->addable(), "wifi:10.9.9.1").isEmpty());

        app.networkDiscovery()->expire(seen.addSecs(120));  // dejan de anunciarse
        QVERIFY(cameraIn(deck->listed(), "wifi:10.9.9.1").isEmpty());
        QVERIFY(cameraIn(deck->listed(), "wifi:10.9.9.2").isEmpty());
    }

    void anAbsentAutomaticCameraStaysHiddenWhileItRetries() {
        settings_->setValue("camera/source", "usb");
        settings_->setValue("station/camerasMigrated", true);
        settings_->setValue("station/cameras", QStringList{"wifi:10.9.9.1|Cámara A"});
        settings_->setValue("station/autoCamera", "wifi:10.9.9.1");
        AppController app(unreachable(), settings_.get());
        app.autoStart();
        CameraDeck* deck = app.cameraDeck();
        QTest::qWait(200);
        QCOMPARE(deck->cameras().size(), 1);  // sigue intentando por detrás
        QVERIFY(cameraIn(deck->listed(), "wifi:10.9.9.1").isEmpty());

        announce(app, "10.9.9.1", "ILCE-7C");
        const QVariantMap shown = cameraIn(deck->listed(), "wifi:10.9.9.1");
        QVERIFY(shown.value("inUse").toBool());
        QVERIFY(shown.value("auto").toBool());
        QCOMPARE(deck->listed().size(), 1);  // una sola fila por cámara
    }

    // --- Cámaras Wi-Fi que cambian de IP (se las sigue por su MAC) ---------------
    /// Cámaras que nunca contestan, y la lista de orígenes que se intentaron.
    static AppController::BackendFactory recording(std::shared_ptr<QStringList> asked) {
        return [asked](const QString& source) {
            *asked << source;
            auto mock = std::make_unique<MockBackend>();
            mock->failOpenWith(CameraError::Kind::Io);
            return mock;
        };
    }
    void savedWifiCamera(const QString& mac) {
        settings_->setValue("camera/source", "usb");
        settings_->setValue("station/camerasMigrated", true);
        settings_->setValue("station/cameras", QStringList{"wifi:10.9.9.1|Cámara A"});
        settings_->setValue("station/autoCamera", "wifi:10.9.9.1");
        if (!mac.isEmpty())
            settings_->setValue("station/cameraIds", QStringList{"wifi:10.9.9.1|" + mac + "|"});
    }

    // El caso del estudio: la automática se emparejó en una IP y el router le da otra.
    void anAutomaticCameraFollowsItsNewIp() {
        savedWifiCamera("10:a5:d0:00:00:0a");
        auto asked = std::make_shared<QStringList>();
        AppController app(recording(asked), settings_.get());
        app.autoStart();
        QTRY_VERIFY(asked->contains("wifi:10.9.9.1"));
        announce(app, "10.9.9.7", "ILCE-7C");
        app.networkDiscovery()->setMac("10.9.9.7", "10-A5-D0-00-00-0A");
        QTRY_VERIFY_WITH_TIMEOUT(asked->contains("wifi:10.9.9.7"), 3000);
        CameraDeck* deck = app.cameraDeck();
        QCOMPARE(deck->knownCameras().autoSource(), QString("wifi:10.9.9.7"));
        QCOMPARE(deck->knownCameras().nameOf("wifi:10.9.9.7"), QString("Cámara A"));
        QCOMPARE(deck->knownCameras().all().size(), 1);
        QCOMPARE(app.cameraSource(), QString("wifi:10.9.9.7"));
        QTRY_VERIFY(cameraIn(deck->cameras(), "wifi:10.9.9.1").isEmpty());
        QCOMPARE(cameraIn(deck->listed(), "wifi:10.9.9.7").value("inUse").toBool(), true);
    }

    // Las cámaras guardadas por IP (versiones anteriores) aprenden su MAC al verlas.
    void aCameraSavedBeforeThisVersionLearnsItsMac() {
        savedWifiCamera({});
        AppController app(unreachable(), settings_.get());
        announce(app, "10.9.9.1", "ILCE-7C");
        app.networkDiscovery()->setMac("10.9.9.1", "10:a5:d0:00:00:0a");
        QCOMPARE(app.cameraDeck()->knownCameras().identityOf("wifi:10.9.9.1").mac,
                 QString("10:a5:d0:00:00:0a"));
    }

    // Otra cámara anuncia la IP guardada: no se la confunde. La guardada queda
    // buscándose (sin conectar a nada) y vuelve en cuanto aparece.
    void anotherCameraOnTheSavedIpIsNotMistaken() {
        savedWifiCamera("10:a5:d0:00:00:0a");
        auto asked = std::make_shared<QStringList>();
        AppController app(recording(asked), settings_.get());
        announce(app, "10.9.9.1", "ILCE-7RM4");
        app.networkDiscovery()->setMac("10.9.9.1", "10:a5:d0:00:00:0b");  // otra
        app.autoStart();
        QTest::qWait(300);
        QVERIFY(!asked->contains("wifi:10.9.9.1"));
        const QString waiting = app.cameraDeck()->knownCameras().autoSource();
        QVERIFY(CameraLocator::isWaiting(waiting));
        QCOMPARE(app.cameraDeck()->knownCameras().nameOf(waiting), QString("Cámara A"));
        QVERIFY(!app.cameraDeck()->connectCamera(waiting));  // no es una dirección
        announce(app, "10.9.9.5", "ILCE-7C");
        app.networkDiscovery()->setMac("10.9.9.5", "10:a5:d0:00:00:0a");
        QTRY_VERIFY_WITH_TIMEOUT(asked->contains("wifi:10.9.9.5"), 3000);
        QCOMPARE(app.cameraDeck()->knownCameras().autoSource(), QString("wifi:10.9.9.5"));
    }

    void homeSaysNothingAboutACameraThatIsNotThere() {
        settings_->setValue("camera/source", "usb");
        settings_->setValue("station/camerasMigrated", true);
        settings_->setValue("station/autoCamera", "wifi:10.9.9.1");
        AppController app(
            [](const QString&) {
                auto mock = std::make_unique<MockBackend>();
                mock->failOpenWith(CameraError::Kind::Io);  // apagada: no contesta
                return mock;
            },
            settings_.get());
        app.autoStart();
        QTRY_VERIFY_WITH_TIMEOUT(!app.message().isEmpty(), 3000);  // en la sesión sí cuenta
        QVERIFY(!app.homeMessageVisible());
        QSignalSpy changed(&app, &AppController::homeMessageChanged);
        announce(app, "10.9.9.1", "ILCE-7C");  // está en la red: el aviso ya sirve
        QVERIFY(changed.count() > 0);
        QVERIFY(app.homeMessageVisible());
        app.networkDiscovery()->expire(QDateTime::currentDateTimeUtc().addSecs(120));
        QVERIFY(!app.homeMessageVisible());
        QVERIFY(!app.connectIp("no es una ip"));  // un aviso que no es de la cámara
        QVERIFY(app.homeMessageVisible());
    }

    void camerasAskedForByHandAreListedWithoutAnnouncing() {
        settings_->setValue("camera/source", "usb");
        settings_->setValue("station/camerasMigrated", true);
        AppController app(unreachable(), settings_.get());
        CameraDeck* deck = app.cameraDeck();
        QVERIFY(app.connectIp("10.9.9.7"));
        QVERIFY(cameraIn(deck->listed(), "wifi:10.9.9.7").value("inUse").toBool());
        QVERIFY(deck->connectManually("usb"));
        QVERIFY(!cameraIn(deck->listed(), "usb").isEmpty());
        deck->release("wifi:10.9.9.7");
        deck->release("usb");
        QTRY_VERIFY_WITH_TIMEOUT(deck->listed().isEmpty(), 3000);
    }

    void askingByHandForACameraAlreadyTryingShowsIt() {
        settings_->setValue("camera/source", "usb");
        settings_->setValue("station/camerasMigrated", true);
        settings_->setValue("station/autoCamera", "usb");
        AppController app(unreachable(), settings_.get());
        app.autoStart();
        QVERIFY(app.cameraDeck()->listed().isEmpty());
        QVERIFY(app.cameraDeck()->connectManually("usb"));
        QCOMPARE(app.cameraDeck()->listed().size(), 1);
        QCOMPARE(app.message(), QString());
    }

    void aFoundCameraKeepsItsNetworkName() {
        settings_->setValue("camera/source", "usb");
        settings_->setValue("station/camerasMigrated", true);
        AppController app(scripted(0), settings_.get());
        CameraDeck* deck = app.cameraDeck();
        announce(app, "10.9.9.3", "ILCE-7C");
        announce(app, "10.9.9.4", "ILCE-7RM4");
        QVERIFY(deck->connectCamera("wifi:10.9.9.3"));  // principal
        QTRY_COMPARE_WITH_TIMEOUT(app.cameraState(), QString("connected"), 3000);
        QTRY_COMPARE_WITH_TIMEOUT(app.cameraModel(), QString("ILCE-7C · Wi-Fi"), 3000);
        QVERIFY(deck->connectCamera("wifi:10.9.9.4"));  // una más
        QTRY_COMPARE_WITH_TIMEOUT(
            cameraIn(deck->listed(), "wifi:10.9.9.4").value("state").toString(),
            QString("connected"), 3000);
        app.networkDiscovery()->expire(QDateTime::currentDateTimeUtc().addSecs(120));
        // Conectadas se ven aunque ya no se anuncien, y con su nombre.
        QCOMPARE(cameraIn(deck->listed(), "wifi:10.9.9.3").value("name").toString(),
                 QString("ILCE-7C"));
        QTRY_COMPARE_WITH_TIMEOUT(
            cameraIn(deck->listed(), "wifi:10.9.9.4").value("name").toString(),
            QString("ILCE-7RM4"), 3000);
    }

    void anAbsentAutomaticCameraDoesNotStopTheOthersFromShooting() {
        settings_->setValue("camera/source", "usb");
        settings_->setValue("station/camerasMigrated", true);
        settings_->setValue("station/autoCamera", "wifi:10.9.9.1");
        AppController app(
            [](const QString& source) {
                auto mock = std::make_unique<MockBackend>();
                if (source == QLatin1String("wifi:10.9.9.1"))
                    mock->failOpenWith(CameraError::Kind::NoCamera);
                return mock;
            },
            settings_.get());
        app.autoStart();
        QVERIFY(app.cameraDeck()->connectCamera("wifi:10.9.9.2"));
        QTRY_COMPARE_WITH_TIMEOUT(app.cameraDeck()->shooter(), QString("wifi:10.9.9.2"), 3000);
    }

    void autoStartUsesTheStationCameraNotTheProfile() {
        settings_->setValue("camera/source", "usb");
        settings_->setValue("station/camerasMigrated", true);
        settings_->setValue("station/cameras", QStringList{"wifi:10.0.0.5|Cámara A"});
        settings_->setValue("station/autoCamera", "wifi:10.0.0.5");
        AppController app(scripted(0), settings_.get());
        app.autoStart();
        QTRY_COMPARE_WITH_TIMEOUT(app.cameraState(), QString("connected"), 3000);
        QCOMPARE(app.cameraSource(), QString("wifi:10.0.0.5"));
        QVERIFY(app.autoConnect());
    }

    void withoutAnAutomaticCameraNothingConnectsAlone() {
        settings_->setValue("camera/source", "usb");
        settings_->setValue("station/camerasMigrated", true);
        AppController app(scripted(0), settings_.get());
        QVERIFY(!app.autoConnect());
        app.autoStart();
        QTest::qWait(300);
        QCOMPARE(app.cameraState(), QString("disconnected"));
    }

    void secondCameraConnectsByHandAndItsPhotosGoToTheSession() {
        // Cada cámara con su prefijo, como se configura en el menú de cada Sony.
        AppController app(
            [](const QString& source) {
                auto mock = std::make_unique<MockBackend>();
                const QString prefix = source == QLatin1String("mock") ? "AAA" : "BBB";
                mock->script({MockBackend::Step::photo(prefix + "1.JPG"),
                              MockBackend::Step::photo(prefix + "2.JPG")});
                return mock;
            },
            settings_.get());
        QSignalSpy arrived(&app, &AppController::photoArrived);
        QVERIFY(app.newSession("Dos cámaras"));
        app.startCamera();  // la principal («mock»)
        QVERIFY(app.cameraDeck()->connectCamera("wifi:10.0.0.7"));
        QTRY_COMPARE_WITH_TIMEOUT(arrived.count(), 4, 5000);
        QCOMPARE(app.photos()->total(), 4);
        const QVariantList cams = app.cameraDeck()->cameras();
        QVERIFY(cameraIn(cams, "mock").value("primary").toBool());
        QTRY_COMPARE_WITH_TIMEOUT(
            cameraIn(app.cameraDeck()->cameras(), "wifi:10.0.0.7").value("state").toString(),
            QString("connected"), 3000);
        // Queda en «Mis cámaras» como manual.
        QVERIFY(!cameraIn(app.cameraDeck()->cameras(), "wifi:10.0.0.7").value("auto").toBool());
        QVERIFY(!app.cameraDeck()->connectCamera("wifi:10.0.0.7"));  // ya está
        QVERIFY(app.message().contains("ya está conectada"));
    }

    void wifiLimitIsExplained() {
        AppController app(scripted(0), settings_.get());
        app.startCamera();
        for (int i = 1; i <= 3; ++i)
            QVERIFY(app.cameraDeck()->connectCamera(QString("wifi:10.0.0.%1").arg(i)));
        QVERIFY(!app.cameraDeck()->connectCamera("wifi:10.0.0.4"));
        QVERIFY(app.message().contains("hasta 3"));
    }

    void releasedCameraStaysFreeUntilConnectedByHand() {
        AppController app(scripted(0), settings_.get());
        app.startCamera();
        QTRY_COMPARE_WITH_TIMEOUT(app.cameraState(), QString("connected"), 3000);
        app.cameraDeck()->release("mock");
        QTRY_COMPARE_WITH_TIMEOUT(app.cameraState(), QString("disconnected"), 3000);
        // Abrir una sesión no la vuelve a tomar: se soltó para llevarla a otro puesto.
        QVERIFY(app.newSession("Después de soltar"));
        QTest::qWait(300);
        QCOMPARE(app.cameraState(), QString("disconnected"));
        QVERIFY(app.cameraDeck()->connectCamera("mock"));
        QTRY_COMPARE_WITH_TIMEOUT(app.cameraState(), QString("connected"), 3000);
    }

    void cameraClockSkewShowsOnItsPill() {
        AppController app(
            [](const QString&) {
                auto mock = std::make_unique<MockBackend>();
                mock->setClockOffset(30);
                return mock;
            },
            settings_.get());
        app.startCamera();
        QTRY_VERIFY_WITH_TIMEOUT(
            qAbs(cameraIn(app.cameraDeck()->cameras(), "mock").value("clockSkew").toInt() - 30) <= 2,
            3000);
    }

    void lowBatteryAndAlmostFullCardShowOnItsPill() {
        AppController app(
            [](const QString&) {
                auto mock = std::make_unique<MockBackend>();
                mock->setPower({12, 40});
                return mock;
            },
            settings_.get());
        app.startCamera();
        QTRY_COMPARE_WITH_TIMEOUT(
            cameraIn(app.cameraDeck()->cameras(), "mock").value("battery").toInt(), 12, 3000);
        const QVariantMap pill = cameraIn(app.cameraDeck()->cameras(), "mock");
        QCOMPARE(pill.value("shotsLeft").toInt(), 40);
        QVERIFY(pill.value("lowBattery").toBool());
        QVERIFY(pill.value("cardFull").toBool());
    }

    void batteryIsLeftOutWhenTheCameraDoesNotGiveIt() {
        AppController app(scripted(0), settings_.get());
        app.startCamera();
        QTRY_COMPARE_WITH_TIMEOUT(app.cameraDeck()->stateOf("mock"), QString("connected"), 3000);
        const QVariantMap pill = cameraIn(app.cameraDeck()->cameras(), "mock");
        QCOMPARE(pill.value("battery").toInt(), -1);
        QCOMPARE(pill.value("shotsLeft").toInt(), -1);
        QVERIFY(!pill.value("lowBattery").toBool());
        QVERIFY(!pill.value("cardFull").toBool());
    }

    void shooterAndAutomaticAreChosenPerCamera() {
        AppController app(scripted(0), settings_.get());
        app.startCamera();
        QVERIFY(app.cameraDeck()->connectCamera("wifi:10.0.0.8"));
        QTRY_COMPARE_WITH_TIMEOUT(app.cameraDeck()->shooter(), QString("mock"), 3000);
        app.cameraDeck()->setShooter("wifi:10.0.0.8");
        QCOMPARE(app.cameraDeck()->shooter(), QString("wifi:10.0.0.8"));
        QVERIFY(cameraIn(app.cameraDeck()->cameras(), "wifi:10.0.0.8").value("shooter").toBool());
        app.cameraDeck()->setAuto("wifi:10.0.0.8", true);
        QVERIFY(cameraIn(app.cameraDeck()->cameras(), "wifi:10.0.0.8").value("auto").toBool());
        QVERIFY(app.cameraDeck()->rename("wifi:10.0.0.8", "Cámara B"));
        QCOMPARE(cameraIn(app.cameraDeck()->cameras(), "wifi:10.0.0.8").value("name").toString(),
                 QString("Cámara B"));
        // Al soltar la que dispara, vuelve a disparar la principal.
        app.cameraDeck()->release("wifi:10.0.0.8");
        QTRY_COMPARE_WITH_TIMEOUT(app.cameraDeck()->shooter(), QString("mock"), 3000);
        // Olvidarla la quita de la lista y deja de ser la automática.
        app.cameraDeck()->forget("wifi:10.0.0.8");
        QVERIFY(cameraIn(app.cameraDeck()->cameras(), "wifi:10.0.0.8").isEmpty());
        QVERIFY(!app.autoConnect());
    }

    void connectionNoticesAreToldApartFromOtherMessages() {
        AppController app(
            [](const QString&) {
                auto mock = std::make_unique<MockBackend>();
                mock->failOpenWith(CameraError::Kind::Link);
                return mock;
            },
            settings_.get());
        QVERIFY(!app.messageAboutLink());
        app.startCamera();
        QTRY_VERIFY_WITH_TIMEOUT(!app.message().isEmpty(), 5000);
        QVERIFY(app.messageAboutLink());
        QVERIFY(!app.connectIp("no es una ip"));  // otro aviso: este sí se enseña
        QVERIFY(!app.messageAboutLink());
    }

    void passingCameraErrorsLeaveNoNoticeWhileConnected() {
        AppController app(
            [](const QString&) {
                auto mock = std::make_unique<MockBackend>();
                mock->script({MockBackend::Step::error(CameraError::Kind::Timeout),
                              MockBackend::Step::photo("A.JPG")});
                return mock;
            },
            settings_.get());
        QSignalSpy arrived(&app, &AppController::photoArrived);
        QVERIFY(app.newSession("Errores sueltos"));
        app.startCamera();
        QVERIFY(arrived.wait(5000));
        QCOMPARE(app.message(), QString());
        QCOMPARE(app.cameraState(), QString("connected"));
    }

    void connectionNoticeClearsWhenTheSecondCameraRecovers() {
        AppController app(
            [](const QString& source) {
                auto mock = std::make_unique<MockBackend>();
                if (source != QLatin1String("mock")) mock->failOpenWith(CameraError::Kind::Io, 1);
                return mock;
            },
            settings_.get());
        QSignalSpy messages(&app, &AppController::messageChanged);
        app.startCamera();
        QTRY_COMPARE_WITH_TIMEOUT(app.cameraState(), QString("connected"), 3000);
        QVERIFY(app.cameraDeck()->connectCamera("wifi:10.0.0.7"));
        QTRY_VERIFY_WITH_TIMEOUT(messages.count() >= 1, 3000);
        QTRY_VERIFY_WITH_TIMEOUT(app.message().isEmpty(), 5000);
    }

    void aConnectedCameraShowsEvenIfItIsNotThePrimary() {
        AppController app(scripted(0), settings_.get());
        app.startCamera();
        QVERIFY(app.cameraDeck()->connectCamera("wifi:10.0.0.7"));
        QTRY_COMPARE_WITH_TIMEOUT(
            cameraIn(app.cameraDeck()->cameras(), "wifi:10.0.0.7").value("state").toString(),
            QString("connected"), 3000);
        app.cameraDeck()->release("mock");
        QCOMPARE(app.cameraState(), QString("connected"));
        // El modelo llega con la señal «connected», que va después del cambio de estado.
        QTRY_VERIFY_WITH_TIMEOUT(!app.cameraModel().isEmpty(), 3000);
        app.cameraDeck()->release("wifi:10.0.0.7");
        QCOMPARE(app.cameraState(), QString("disconnected"));
        QCOMPARE(app.cameraModel(), QString());
    }

    void choosingAnAlreadyConnectedWifiCameraIsNotAnError() {
        AppController app(scripted(0), settings_.get());
        app.startCamera();
        QVERIFY(app.cameraDeck()->connectCamera("wifi:10.0.0.7"));
        QTRY_COMPARE_WITH_TIMEOUT(
            cameraIn(app.cameraDeck()->cameras(), "wifi:10.0.0.7").value("state").toString(),
            QString("connected"), 3000);
        QVERIFY(app.connectIp("10.0.0.7"));
        QTest::qWait(300);
        QCOMPARE(app.message(), QString());
        QCOMPARE(app.cameraDeck()->shooter(), QString("wifi:10.0.0.7"));
        QCOMPARE(app.cameraDeck()->cameras().size(), 2);
    }

    void homeListShowsTheRealStateOfEachCamera() {
        AppController app(scripted(0), settings_.get());
        const auto stateOf = [&app](const QString& source) {
            const QVariantMap cam = cameraIn(app.cameraDeck()->listed(), source);
            return cam.isEmpty() ? QStringLiteral("no está") : cam.value("state").toString();
        };
        announce(app, "10.0.0.9", "ILCE-7C");
        QCOMPARE(stateOf("wifi:10.0.0.9"), QString("disconnected"));
        QVERIFY(app.cameraDeck()->connectCamera("wifi:10.0.0.9"));
        QTRY_COMPARE_WITH_TIMEOUT(stateOf("wifi:10.0.0.9"), QString("connected"), 3000);
        app.cameraDeck()->release("wifi:10.0.0.9");
        QTRY_COMPARE_WITH_TIMEOUT(stateOf("wifi:10.0.0.9"), QString("disconnected"), 3000);
    }

    void defaultBackendKinds() {
        QCOMPARE(AppController::defaultBackend("mock")->name(), MockBackend().name());
        QCOMPARE(AppController::defaultBackend("folder:/tmp")->name(), QString("Carpeta"));
        QCOMPARE(AppController::defaultBackend("usb")->name(), QString("USB"));
    }

    // Guía de USB (Windows): una Sony sin WinUSB. La variable de entorno fuerza el
    // estado para pruebas y capturas; sin ella, fuera de Windows nunca hace falta.
    void usbDriverGuideFollowsTheForcedState() {
        qunsetenv("TETHERSTUDIO_FORCE_USB_DRIVER");
        {
            AppController app(scripted(0), settings_.get());
            QVERIFY(!app.needsUsbDriver());
        }
        qputenv("TETHERSTUDIO_FORCE_USB_DRIVER", "1");
        AppController app(scripted(0), settings_.get());
        QVERIFY(app.needsUsbDriver());
        QSignalSpy changed(&app, &AppController::usbDriverChanged);
        qputenv("TETHERSTUDIO_FORCE_USB_DRIVER", "0");
        app.refreshUsbDriver();
        QVERIFY(!app.needsUsbDriver());
        QCOMPARE(changed.size(), 1);
        app.refreshUsbDriver();  // sin cambio, sin aviso
        QCOMPARE(changed.size(), 1);
        qunsetenv("TETHERSTUDIO_FORCE_USB_DRIVER");
    }

    // Zadig va junto al ejecutable; si no está, se dice y no se abre nada.
    void openingZadigWithoutItExplainsWhy() {
        AppController app(scripted(0), settings_.get());
        QVERIFY(app.zadigPath().endsWith("/zadig.exe"));
        QVERIFY(QFileInfo(app.zadigPath()).isAbsolute());
        QVERIFY(!app.zadigAvailable());
        QVERIFY(!app.openZadig());
        QVERIFY(app.message().contains("Zadig"));
    }
};

QTEST_MAIN(TstAppCamera)
#include "tst_app_camera.moc"

#include <QtTest>
#include <cerrno>
#include <cstring>

#include "PlatformSkips.h"
#include "core/camera/CameraWorker.h"
#include "core/camera/MockBackend.h"

using namespace tetherstudio;

Q_DECLARE_METATYPE(tetherstudio::CameraState)

class TstCameraWorker : public QObject {
    Q_OBJECT

    static std::unique_ptr<MockBackend> mockWith(QVector<MockBackend::Step> steps) {
        auto mock = std::make_unique<MockBackend>();
        mock->script(std::move(steps));
        return mock;
    }

private slots:
    void initTestCase() { qRegisterMetaType<CameraState>(); }

    void connectsAndSavesPhotosToDestination() {
        QTemporaryDir dir;
        CameraController controller(
            mockWith({MockBackend::Step::photo("A.JPG"), MockBackend::Step::photo("B.JPG")}));
        controller.setDestination(dir.path());
        controller.setPollInterval(5);

        QSignalSpy connected(&controller, &CameraController::connected);
        QSignalSpy saved(&controller, &CameraController::photoSaved);
        controller.start();

        QTRY_COMPARE(connected.count(), 1);
        QTRY_COMPARE(saved.count(), 2);
        QCOMPARE(QFileInfo(saved.at(0).at(0).toString()).fileName(), QString("A.JPG"));
        QVERIFY(QFileInfo::exists(dir.filePath("A.JPG")));
        QVERIFY(QFileInfo::exists(dir.filePath("B.JPG")));
        controller.stop();
        QCOMPARE(controller.state(), CameraState::Disconnected);
    }

    void duplicateNamesDoNotOverwrite() {
        QTemporaryDir dir;
        CameraController controller(
            mockWith({MockBackend::Step::photo("A.JPG"), MockBackend::Step::photo("A.JPG")}));
        controller.setDestination(dir.path());
        controller.setPollInterval(5);
        QSignalSpy saved(&controller, &CameraController::photoSaved);
        controller.start();
        QTRY_COMPARE(saved.count(), 2);
        QVERIFY(QFileInfo::exists(dir.filePath("A-2.JPG")));
        controller.stop();
    }

    void isolatedErrorsStayQuietAndKeepSession() {
        // Por Wi-Fi hay errores sueltos sin consecuencias (F5): no se muestran.
        QTemporaryDir dir;
        CameraController controller(mockWith(
            {MockBackend::Step::error(CameraError::Kind::Io), MockBackend::Step::photo("A.JPG")}));
        controller.setDestination(dir.path());
        controller.setPollInterval(5);
        controller.setHealthPolicy({.unresponsiveAfterMs = 60'000, .errorBackoffMs = 1});
        QSignalSpy states(&controller, &CameraController::stateChanged);
        QSignalSpy errors(&controller, &CameraController::errorOccurred);
        QSignalSpy saved(&controller, &CameraController::photoSaved);
        controller.start();
        QTRY_COMPARE(saved.count(), 1);
        QCOMPARE(errors.count(), 0);
        QCOMPARE(controller.state(), CameraState::Connected);
        for (const auto& s : states)
            QVERIFY(s.at(0).value<CameraState>() != CameraState::Unresponsive);
        controller.stop();
    }

    void lostPhotoIsStillReported() {
        QTemporaryDir dir;
        CameraController controller(
            mockWith({MockBackend::Step::error(CameraError::Kind::PhotoLost),
                      MockBackend::Step::photo("A.JPG")}));
        controller.setDestination(dir.path());
        controller.setPollInterval(5);
        QSignalSpy errors(&controller, &CameraController::errorOccurred);
        QSignalSpy saved(&controller, &CameraController::photoSaved);
        controller.start();
        QTRY_COMPARE(saved.count(), 1);
        QCOMPARE(errors.count(), 1);
        QCOMPARE(errors.at(0).at(2).toInt(), int(CameraError::Kind::PhotoLost));
        QCOMPARE(controller.state(), CameraState::Connected);
        controller.stop();
    }

    void silentCameraShowsAsUnresponsiveAndRecovers() {
        // «Conectada» solo mientras contesta.
        QTemporaryDir dir;
        CameraController controller(mockWith({MockBackend::Step::error(CameraError::Kind::Timeout),
                                              MockBackend::Step::error(CameraError::Kind::Timeout),
                                              MockBackend::Step::photo("A.JPG")}));
        controller.setDestination(dir.path());
        controller.setPollInterval(5);
        controller.setHealthPolicy({.unresponsiveAfterMs = 0, .errorBackoffMs = 1});
        QSignalSpy states(&controller, &CameraController::stateChanged);
        QSignalSpy errors(&controller, &CameraController::errorOccurred);
        QSignalSpy disconnected(&controller, &CameraController::disconnected);
        QSignalSpy saved(&controller, &CameraController::photoSaved);
        controller.start();
        QTRY_COMPARE(saved.count(), 1);
        QTRY_COMPARE(controller.state(), CameraState::Connected);
        QVector<CameraState> seen;
        for (const auto& s : states) seen << s.at(0).value<CameraState>();
        QCOMPARE(seen, (QVector<CameraState>{CameraState::Connecting, CameraState::Connected,
                                             CameraState::Unresponsive, CameraState::Connected}));
        QCOMPARE(errors.count(), 0);
        QCOMPARE(disconnected.count(), 0);
        controller.stop();
    }

    void persistentErrorsReconnectAndSayItOnce() {
        QTemporaryDir dir;
        QVector<MockBackend::Step> steps;
        for (int i = 0; i < 10; ++i) steps << MockBackend::Step::error(CameraError::Kind::Unknown);
        CameraController controller(mockWith(steps));
        controller.setDestination(dir.path());
        controller.setPollInterval(5);
        controller.setReconnectDelays({10});
        controller.setHealthPolicy({.unresponsiveAfterMs = 60'000, .errorBackoffMs = 1});
        QSignalSpy errors(&controller, &CameraController::errorOccurred);
        QSignalSpy connected(&controller, &CameraController::connected);
        QSignalSpy disconnected(&controller, &CameraController::disconnected);
        controller.start();
        QTRY_COMPARE(disconnected.count(), 1);
        QTRY_COMPARE(connected.count(), 2);
        QCOMPARE(errors.count(), 1);
        QCOMPARE(errors.at(0).at(2).toInt(), int(CameraError::Kind::Link));
        controller.stop();
    }

    void fatalErrorTriggersReconnect() {
        QTemporaryDir dir;
        auto mock = mockWith({MockBackend::Step::error(CameraError::Kind::Disconnected),
                              MockBackend::Step::photo("A.JPG")});
        CameraController controller(std::move(mock));
        controller.setDestination(dir.path());
        controller.setPollInterval(5);
        controller.setReconnectDelays({10, 20});
        QSignalSpy connected(&controller, &CameraController::connected);
        QSignalSpy disconnected(&controller, &CameraController::disconnected);
        QSignalSpy saved(&controller, &CameraController::photoSaved);
        controller.start();
        QTRY_COMPARE(disconnected.count(), 1);
        QTRY_COMPARE(connected.count(), 2);
        QTRY_COMPARE(saved.count(), 1);
        controller.stop();
    }

    void openFailureRetriesAndReportsState() {
        QTemporaryDir dir;
        auto mock = std::make_unique<MockBackend>();
        mock->failOpenWith(CameraError::Kind::Io, 4);  // cuatro fallos y luego conecta
        CameraController controller(std::move(mock));
        controller.setDestination(dir.path());
        controller.setReconnectDelays({5, 5});
        QSignalSpy errors(&controller, &CameraController::errorOccurred);
        QSignalSpy connected(&controller, &CameraController::connected);
        controller.start();
        QTRY_COMPARE(connected.count(), 1);
        QCOMPARE(errors.count(), 1);  // el mismo fallo no se repite en cada reintento
        QCOMPARE(errors.at(0).at(2).toInt(), int(CameraError::Kind::Link));
        controller.stop();
    }

    void claimedCameraIsReleasedAndOpensAtOnce() {
        // Plug and play: si el sistema tiene la cámara, se suelta y se conecta en el
        // acto, sin esperar al siguiente reintento.
        QTemporaryDir dir;
        auto mock = std::make_unique<MockBackend>();
        mock->failOpenWith(CameraError::Kind::Claimed, 1);
        CameraController controller(std::move(mock));
        controller.setDestination(dir.path());
        controller.setReconnectDelays({60000});
        auto releases = std::make_shared<std::atomic<int>>(0);
        controller.setClaimReleaser([releases] {
            ++*releases;
            return true;
        });
        QSignalSpy errors(&controller, &CameraController::errorOccurred);
        QSignalSpy connected(&controller, &CameraController::connected);
        controller.start();
        QTRY_COMPARE_WITH_TIMEOUT(connected.count(), 1, 2000);
        QCOMPARE(releases->load(), 1);
        QCOMPARE(errors.count(), 0);  // se resolvió solo: no hay nada que avisar
        controller.stop();
    }

    void claimedCameraWithNothingToReleaseWaitsForTheNextTry() {
        QTemporaryDir dir;
        auto mock = std::make_unique<MockBackend>();
        mock->failOpenWith(CameraError::Kind::Claimed, -1);
        CameraController controller(std::move(mock));
        controller.setDestination(dir.path());
        controller.setReconnectDelays({60000});
        auto releases = std::make_shared<std::atomic<int>>(0);
        controller.setClaimReleaser([releases] {
            ++*releases;
            return false;
        });
        QSignalSpy errors(&controller, &CameraController::errorOccurred);
        controller.start();
        QTRY_COMPARE(errors.count(), 1);
        QTest::qWait(100);
        QCOMPARE(releases->load(), 1);  // un intento por apertura, sin bucle
        QCOMPARE(errors.at(0).at(2).toInt(), int(CameraError::Kind::Link));
        controller.stop();
    }

    void stuckCameraIsResetAndReconnectsAlone() {
        // Tras un corte por USB la a7C puede quedarse sin contestar (-10) hasta
        // desenchufarla (P053). La app reinicia el enlace sola, como el cable.
        QTemporaryDir dir;
        auto mock = std::make_unique<MockBackend>();
        mock->failOpenWith(CameraError::Kind::Timeout, -1);  // trabada hasta el reinicio
        auto resets = std::make_shared<std::atomic<int>>(0);
        mock->onResetLink([resets] {
            ++*resets;
            return true;
        });
        CameraController controller(std::move(mock));
        controller.setDestination(dir.path());
        controller.setReconnectDelays({10});
        QSignalSpy errors(&controller, &CameraController::errorOccurred);
        QSignalSpy connected(&controller, &CameraController::connected);
        controller.start();
        QTRY_COMPARE_WITH_TIMEOUT(connected.count(), 1, 2000);
        QCOMPARE(resets->load(), 1);
        QCOMPARE(errors.count(), 0);  // se resolvió solo: no se pide apagarla
        controller.stop();
    }

    void stuckCameraThatCannotBeResetIsReported() {
        QTemporaryDir dir;
        auto mock = std::make_unique<MockBackend>();
        mock->failOpenWith(CameraError::Kind::Timeout, -1);
        auto resets = std::make_shared<std::atomic<int>>(0);
        mock->onResetLink([resets] {
            ++*resets;
            return false;
        });
        CameraController controller(std::move(mock));
        controller.setDestination(dir.path());
        controller.setReconnectDelays({60000});
        QSignalSpy errors(&controller, &CameraController::errorOccurred);
        controller.start();
        QTRY_COMPARE(errors.count(), 1);
        QCOMPARE(resets->load(), 1);
        QCOMPARE(errors.at(0).at(2).toInt(), int(CameraError::Kind::Link));
        controller.stop();
    }

    void cameraStillStuckAfterAResetIsReportedNotLooped() {
        // El reinicio sale bien pero la cámara sigue sin contestar: un solo reinicio
        // por ciclo de conexión; después se avisa y se espera como siempre.
        QTemporaryDir dir;
        auto mock = std::make_unique<MockBackend>();
        mock->failOpenWith(CameraError::Kind::Timeout, -1);
        mock->setResetHeals(false);
        auto resets = std::make_shared<std::atomic<int>>(0);
        mock->onResetLink([resets] {
            ++*resets;
            return true;
        });
        CameraController controller(std::move(mock));
        controller.setDestination(dir.path());
        controller.setReconnectDelays({10});
        QSignalSpy errors(&controller, &CameraController::errorOccurred);
        controller.start();
        QTRY_COMPARE(errors.count(), 1);
        QTest::qWait(150);
        QCOMPARE(resets->load(), 1);
        QCOMPARE(errors.count(), 1);
        controller.stop();
    }

    void claimedCameraIsReleasedOncePerConnection() {
        // Otra app tiene la cámara y el sistema relanza su servicio: no se cierra
        // ese servicio en cada reintento.
        QTemporaryDir dir;
        auto mock = std::make_unique<MockBackend>();
        mock->failOpenWith(CameraError::Kind::Claimed, -1);
        CameraController controller(std::move(mock));
        controller.setDestination(dir.path());
        controller.setReconnectDelays({10});
        auto releases = std::make_shared<std::atomic<int>>(0);
        controller.setClaimReleaser([releases] {
            ++*releases;
            return true;
        });
        QSignalSpy errors(&controller, &CameraController::errorOccurred);
        controller.start();
        QTRY_COMPARE(errors.count(), 1);
        QTest::qWait(150);
        QCOMPARE(releases->load(), 1);
        controller.stop();
    }

    void missingCameraIsNotReset() {
        // Sin cámara en el bus no hay enlace que reiniciar: se espera a que aparezca.
        QTemporaryDir dir;
        auto mock = std::make_unique<MockBackend>();
        mock->failOpenWith(CameraError::Kind::NoCamera, -1);
        auto resets = std::make_shared<std::atomic<int>>(0);
        mock->onResetLink([resets] {
            ++*resets;
            return true;
        });
        CameraController controller(std::move(mock));
        controller.setDestination(dir.path());
        controller.setReconnectDelays({10});
        controller.start();
        QTest::qWait(150);
        QCOMPARE(resets->load(), 0);
        controller.stop();
    }

    void fullDiskIsNamedPlainly() {
        // Sin espacio, el aviso dice «disco lleno», no el error crudo del sistema.
        const QString full =
            CameraWorker::saveFailureText("DSC1.JPG", "No se pudo escribir x.part", 1000, 5000);
        QVERIFY2(full.startsWith("Disco lleno"), qPrintable(full));
        QVERIFY(full.contains("DSC1.JPG"));
        const QString other =
            CameraWorker::saveFailureText("DSC1.JPG", "Permiso denegado", 1LL << 30, 5000);
        QVERIFY(other.contains("Permiso denegado"));
        QVERIFY(!other.startsWith("Disco lleno"));
        // Hay discos que se niegan con unos MB libres (P053): manda el error del sistema.
        const QString enospc =
            "No se pudo escribir x.part: " + QString::fromLocal8Bit(strerror(ENOSPC));
        QVERIFY(
            CameraWorker::saveFailureText("A", enospc, 1LL << 30, 5000).startsWith("Disco lleno"));
        QVERIFY(CameraWorker::saveFailureText("A", "x: No space left on device", 1LL << 30, 5000)
                    .startsWith("Disco lleno"));
        // Sin saber el espacio libre (-1) no se afirma que esté lleno.
        QVERIFY(!CameraWorker::saveFailureText("A", "x", -1, 5000).startsWith("Disco lleno"));
    }

    void captureRequestSavesPhoto() {
        QTemporaryDir dir;
        CameraController controller(std::make_unique<MockBackend>());
        controller.setDestination(dir.path());
        controller.setPollInterval(5);
        QSignalSpy connected(&controller, &CameraController::connected);
        QSignalSpy saved(&controller, &CameraController::photoSaved);
        controller.start();
        QTRY_COMPARE(connected.count(), 1);
        controller.capture();
        QTRY_COMPARE(saved.count(), 1);
        controller.stop();
    }

    void withoutDestinationPhotosAreReportedAsErrors() {
        CameraController controller(mockWith({MockBackend::Step::photo("A.JPG")}));
        controller.setPollInterval(5);
        QSignalSpy errors(&controller, &CameraController::errorOccurred);
        controller.start();
        QTRY_VERIFY(errors.count() >= 1);
        controller.stop();
    }

    void requestStopDoesNotBlockAndReportsStopped() {
        QTemporaryDir dir;
        auto backend = std::make_unique<MockBackend>();
        backend->setAutoInterval(0);
        CameraController controller(std::move(backend));
        controller.setDestination(dir.path());
        QSignalSpy connected(&controller, &CameraController::connected);
        QSignalSpy stopped(&controller, &CameraController::stopped);
        controller.start();
        QVERIFY(connected.wait(2000));
        controller.requestStop();
        QCOMPARE(stopped.count(), 0);  // vuelve sin esperar al hilo de cámara
        QVERIFY(stopped.wait(2000));
        QCOMPARE(int(controller.state()), int(CameraState::Disconnected));
        controller.requestStop();  // sin arrancar: responde igual, en diferido
        QVERIFY(stopped.wait(1000));
    }

    void failedSavesWaitInMemoryAndKeepOrder() {
        TETHERSTUDIO_SKIP_WITHOUT_UNIX_PERMISSIONS();
        QTemporaryDir dir;
        const QString dest = dir.filePath("photos");
        QVERIFY(QDir().mkpath(dest));
        QVERIFY(QFile::setPermissions(dest, QFileDevice::ReadOwner | QFileDevice::ExeOwner));

        CameraController controller(
            mockWith({MockBackend::Step::photo("A.JPG"), MockBackend::Step::photo("B.JPG")}));
        controller.setDestination(dest);
        controller.setPollInterval(5);
        QSignalSpy saved(&controller, &CameraController::photoSaved);
        QSignalSpy pending(&controller, &CameraController::pendingChanged);
        QSignalSpy errors(&controller, &CameraController::errorOccurred);
        controller.start();
        QTRY_VERIFY_WITH_TIMEOUT(!pending.isEmpty() && pending.last().at(0).toInt() == 2, 3000);
        QCOMPARE(saved.count(), 0);
        QCOMPARE(errors.count(), 1);  // un aviso, no uno por reintento

        // Se libera el disco: las dos se guardan solas, en orden.
        QVERIFY(QFile::setPermissions(
            dest, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner));
        QTRY_COMPARE_WITH_TIMEOUT(saved.count(), 2, 3000);
        QCOMPARE(QFileInfo(saved.at(0).at(0).toString()).fileName(), QString("A.JPG"));
        QCOMPARE(QFileInfo(saved.at(1).at(0).toString()).fileName(), QString("B.JPG"));
        QCOMPARE(pending.last().at(0).toInt(), 0);
        controller.stop();
    }

    void photosWithoutDestinationWaitForOne() {
        QTemporaryDir dir;
        CameraController controller(mockWith({MockBackend::Step::photo("A.JPG")}));
        controller.setPollInterval(5);
        QSignalSpy saved(&controller, &CameraController::photoSaved);
        QSignalSpy pending(&controller, &CameraController::pendingChanged);
        controller.start();
        QVERIFY(pending.wait(3000));
        controller.setDestination(dir.path());
        QVERIFY(saved.wait(3000));
        QVERIFY(QFileInfo::exists(dir.filePath("A.JPG")));
        controller.stop();
    }

    void repeatedDeliveryIsNotDuplicated() {
        QTemporaryDir dir;
        CameraController controller(
            mockWith({MockBackend::Step::photo("A.JPG"), MockBackend::Step::repeat(),
                      MockBackend::Step::photo("A.JPG")}));
        controller.setDestination(dir.path());
        controller.setPollInterval(5);
        QSignalSpy saved(&controller, &CameraController::photoSaved);
        controller.start();
        QTRY_COMPARE_WITH_TIMEOUT(saved.count(), 3, 3000);
        // La repetida apunta al mismo archivo; la tercera es otra foto con el mismo nombre.
        QCOMPARE(saved.at(1).at(0).toString(), saved.at(0).at(0).toString());
        QCOMPARE(QFileInfo(saved.at(2).at(0).toString()).fileName(), QString("A-2.JPG"));
        QCOMPARE(QDir(dir.path()).entryList(QDir::Files).size(), 2);
        controller.stop();
    }

    void backpressureLeavesPhotosInTheCamera() {
        TETHERSTUDIO_SKIP_WITHOUT_UNIX_PERMISSIONS();
        QTemporaryDir dir;
        const QString dest = dir.filePath("photos");
        QVERIFY(QDir().mkpath(dest));
        QVERIFY(QFile::setPermissions(dest, QFileDevice::ReadOwner | QFileDevice::ExeOwner));
        QVector<MockBackend::Step> steps;
        for (int i = 0; i < 10; ++i) steps << MockBackend::Step::photo(QString("P%1.JPG").arg(i));
        CameraController controller(mockWith(steps));
        controller.setDestination(dest);
        controller.setPollInterval(5);
        // Tope pequeño: con dos fotos esperando ya se deja de pedir más.
        controller.setMaxPendingBytes(MockBackend::makeJpeg(1).size() * 3);
        QSignalSpy pending(&controller, &CameraController::pendingChanged);
        QSignalSpy saved(&controller, &CameraController::photoSaved);
        controller.start();
        QTRY_VERIFY_WITH_TIMEOUT(!pending.isEmpty() && pending.last().at(0).toInt() >= 2, 3000);
        QTest::qWait(300);
        QVERIFY(pending.last().at(0).toInt() <= 3);  // el resto sigue en la «cámara»

        QVERIFY(QFile::setPermissions(
            dest, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner));
        QTRY_COMPARE_WITH_TIMEOUT(saved.count(), 10, 8000);
        QCOMPARE(QDir(dest).entryList(QDir::Files).size(), 10);
        controller.stop();
    }

    void pendingForAVanishedSessionGoesToTheCurrentOne() {
        TETHERSTUDIO_SKIP_WITHOUT_UNIX_PERMISSIONS();
        QTemporaryDir dir;
        // Sesión A sin session.json (como si se hubiera borrado) y sin permiso de escritura.
        const QString a = dir.filePath("A/photos");
        QVERIFY(QDir().mkpath(a));
        QVERIFY(QFile::setPermissions(a, QFileDevice::ReadOwner | QFileDevice::ExeOwner));
        CameraController controller(mockWith({MockBackend::Step::photo("X.JPG")}));
        controller.setDestination(a);
        controller.setPollInterval(5);
        QSignalSpy pending(&controller, &CameraController::pendingChanged);
        QSignalSpy saved(&controller, &CameraController::photoSaved);
        controller.start();
        QVERIFY(pending.wait(3000));
        controller.setDestination(dir.path());
        QVERIFY(saved.wait(3000));
        QCOMPARE(saved.first().at(0).toString(), QDir(dir.path()).filePath("X.JPG"));
        QVERIFY(QFile::setPermissions(
            a, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner));
        controller.stop();
    }

    void photosShotDuringACutArriveOnReconnect() {
        // Dos disparos mientras no hay conexión y varios reintentos fallidos: al
        // volver, entran las dos.
        QTemporaryDir dir;
        CameraController controller(
            mockWith({MockBackend::Step::photo("A.JPG"), MockBackend::Step::cut(2, 3)}));
        controller.setDestination(dir.path());
        controller.setPollInterval(5);
        controller.setReconnectDelays({5});
        QSignalSpy connected(&controller, &CameraController::connected);
        QSignalSpy saved(&controller, &CameraController::photoSaved);
        controller.start();
        QTRY_COMPARE_WITH_TIMEOUT(connected.count(), 2, 3000);
        QTRY_COMPARE_WITH_TIMEOUT(saved.count(), 3, 3000);
        QCOMPARE(QDir(dir.path()).entryList(QDir::Files).size(), 3);
        controller.stop();
    }

    void photosAlreadyInTheCameraAreNotImportedOnFirstConnect() {
        // Lo disparado antes de conectar no es de esta sesión.
        QTemporaryDir dir;
        auto mock = std::make_unique<MockBackend>();
        mock->shootWhileClosed(2);
        CameraController controller(std::move(mock));
        controller.setDestination(dir.path());
        controller.setPollInterval(5);
        QSignalSpy connected(&controller, &CameraController::connected);
        QSignalSpy saved(&controller, &CameraController::photoSaved);
        controller.start();
        QTRY_COMPARE(connected.count(), 1);
        QTest::qWait(100);
        QCOMPARE(saved.count(), 0);
        controller.stop();
    }

    void restartingAfterACutIsAFreshConnection() {
        // Se para a propósito durante un corte: al arrancar de nuevo, lo disparado
        // mientras tanto ya no se importa.
        QTemporaryDir dir;
        auto owned = mockWith({MockBackend::Step::cut(2, -1)});
        MockBackend* mock = owned.get();
        CameraController controller(std::move(owned));
        controller.setDestination(dir.path());
        controller.setPollInterval(5);
        controller.setReconnectDelays({5});
        QSignalSpy connected(&controller, &CameraController::connected);
        QSignalSpy disconnected(&controller, &CameraController::disconnected);
        QSignalSpy saved(&controller, &CameraController::photoSaved);
        controller.start();
        QTRY_COMPARE(disconnected.count(), 1);
        controller.stop();  // bloquea: el hilo de cámara ya no toca el mock
        mock->failOpenWith(CameraError::Kind::Io, 0);
        controller.start();
        QTRY_COMPARE(connected.count(), 2);
        QTest::qWait(100);
        QCOMPARE(saved.count(), 0);
        controller.stop();
    }

    void stoppingRightAfterReconnectKeepsRecoveredPhotos() {
        // Las recuperadas ya salieron de la cámara: si se termina la sesión antes
        // del siguiente sondeo, se guardan igualmente.
        QTemporaryDir dir;
        CameraController controller(mockWith({MockBackend::Step::cut(2)}));
        controller.setDestination(dir.path());
        controller.setPollInterval(500);
        controller.setReconnectDelays({5});
        QSignalSpy connected(&controller, &CameraController::connected);
        QSignalSpy saved(&controller, &CameraController::photoSaved);
        controller.start();
        QTRY_COMPARE_WITH_TIMEOUT(connected.count(), 2, 3000);
        controller.stop();
        QCOMPARE(QDir(dir.path()).entryList(QDir::Files).size(), 2);
        QTRY_COMPARE(saved.count(), 2);
    }

    void stopIsIdempotentAndDestructorJoins() {
        auto controller = std::make_unique<CameraController>(std::make_unique<MockBackend>());
        controller->start();
        controller->stop();
        controller->stop();
        controller.reset();  // no debe colgarse
        QVERIFY(true);
    }
    void cameraClockAheadIsWarnedAndUnknownClockIsNot() {
        QTemporaryDir dir;
        // Adelantada 30 s: se avisa al conectar.
        auto ahead = mockWith({});
        ahead->setClockOffset(30);
        CameraController controller(std::move(ahead));
        controller.setDestination(dir.path());
        QSignalSpy skew(&controller, &CameraController::clockSkewChanged);
        controller.start();
        QTRY_COMPARE(skew.count(), 1);
        QVERIFY(qAbs(skew.first().at(0).toInt() - 30) <= 1);
        controller.stop();

        // Sin hora: nada que avisar.
        CameraController quiet(mockWith({}));
        quiet.setDestination(dir.path());
        QSignalSpy connected(&quiet, &CameraController::connected);
        QSignalSpy quietSkew(&quiet, &CameraController::clockSkewChanged);
        quiet.start();
        QTRY_COMPARE(connected.count(), 1);
        QTest::qWait(50);
        QCOMPARE(quietSkew.count(), 0);
        quiet.stop();

        // Dentro de los 10 s de margen, tampoco.
        QCOMPARE(CameraWorker::clockWarning(QDateTime::currentDateTime().addSecs(8),
                                            QDateTime::currentDateTime()), 0);
        QCOMPARE(CameraWorker::clockWarning(QDateTime::currentDateTime().addSecs(-45),
                                            QDateTime::currentDateTime()), -45);
    }

    void batteryAndShotsLeftAreReportedOnlyWhenGiven() {
        QTemporaryDir dir;
        // La a7C por Wi-Fi da batería y disparos restantes de la tarjeta.
        auto full = mockWith({});
        full->setPower({83, 2733});
        CameraController controller(std::move(full));
        controller.setDestination(dir.path());
        QSignalSpy power(&controller, &CameraController::powerChanged);
        controller.start();
        QTRY_COMPARE(power.count(), 1);
        QCOMPARE(power.first().at(0).toInt(), 83);
        QCOMPARE(power.first().at(1).toInt(), 2733);
        controller.stop();

        // Una cámara que no da nada: ni una señal.
        CameraController quiet(mockWith({}));
        quiet.setDestination(dir.path());
        QSignalSpy connected(&quiet, &CameraController::connected);
        QSignalSpy quietPower(&quiet, &CameraController::powerChanged);
        quiet.start();
        QTRY_COMPARE(connected.count(), 1);
        QTest::qWait(50);
        QCOMPARE(quietPower.count(), 0);
        quiet.stop();
    }

    void shotsLeftAreReadAgainSoonAfterAPhoto() {
        // T4 (P086): el contador de la tarjeta no esperaba al minuto siguiente.
        QTemporaryDir dir;
        auto mock = mockWith({MockBackend::Step::idle(), MockBackend::Step::photo("A.JPG")});
        mock->setPower({83, 2733});
        CameraController controller(std::move(mock));
        controller.setDestination(dir.path());
        QSignalSpy power(&controller, &CameraController::powerChanged);
        controller.start();
        QTRY_COMPARE(power.count(), 1);
        QTRY_COMPARE_WITH_TIMEOUT(power.count(), 2, CameraWorker::kPowerAfterPhotoMs + 3000);
        QCOMPARE(power.last().at(1).toInt(), 2732);
        controller.stop();
    }
};

QTEST_GUILESS_MAIN(TstCameraWorker)
#include "tst_camera_worker.moc"

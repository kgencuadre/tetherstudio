#include <QtTest>

#include "PlatformSkips.h"
#include "app/AppController.h"
#include "core/camera/MockBackend.h"
#include "core/session/SessionCheck.h"
#include "core/util/AtomicFile.h"

#if defined(Q_OS_WIN)
#include <qt_windows.h>
#endif

using namespace tetherstudio;
using Step = MockBackend::Step;

namespace {

// Enlace simbólico de verdad. En Windows, QFile::link crea un acceso directo (.lnk),
// que con nombre .JPG es un archivo corriente y no prueba nada.
bool makeSymlink(const QString& target, const QString& link) {
#if defined(Q_OS_WIN)
    const std::wstring from = QDir::toNativeSeparators(link).toStdWString();
    const std::wstring to = QDir::toNativeSeparators(target).toStdWString();
    // Sin «modo de desarrollador» ni permisos de administrador, falla.
    constexpr DWORD kUnprivileged = 0x2;  // SYMBOLIC_LINK_FLAG_ALLOW_UNPRIVILEGED_CREATE
    return CreateSymbolicLinkW(from.c_str(), to.c_str(), kUnprivileged) != 0;
#else
    return QFile::link(target, link);
#endif
}

}  // namespace

// Puerta F3: batería de casos de punta a punta (cámara simulada → hilo de
// cámara → disco → session.json). En cada caso, al final: ninguna foto perdida,
// ninguna duplicada y la sesión en disco coincide con lo que se ve.
class TstRobustness : public QObject {
    Q_OBJECT

    QTemporaryDir dir_;
    std::unique_ptr<QSettings> settings_;

    struct Rig {
        std::unique_ptr<AppController> app;
        MockBackend* mock =
            nullptr;  // vive en el hilo de cámara; solo se configura antes de arrancar
    };

    Rig makeRig(QVector<Step> steps, int failOpens = 0) {
        Rig rig;
        auto* holder = &rig;
        rig.app = std::make_unique<AppController>(
            [steps, failOpens, holder](const QString&) {
                auto mock = std::make_unique<MockBackend>();
                mock->script(steps);
                if (failOpens > 0) mock->failOpenWith(CameraError::Kind::NoCamera, failOpens);
                holder->mock = mock.get();
                return mock;
            },
            settings_.get());
        return rig;
    }

    // Comprueba la sesión en disco tal como la verá el usuario al reabrirla.
    void expectExact(AppController& app, int photos) {
        QVERIFY(app.flush());
        const auto loaded = SessionStore(QFileInfo(app.sessionFolder()).absolutePath())
                                .load(app.sessionFolder(), false);
        QVERIFY(loaded);
        QCOMPARE(int(loaded->session.photos().size()), photos);
        const CheckReport report = SessionCheck::run(*loaded);
        QVERIFY2(report.ok(), qPrintable(report.summary()));
        QCOMPARE(app.photos()->rowCount(), photos);
    }

private slots:
    void init() {
        settings_ = std::make_unique<QSettings>(
            dir_.filePath(QTest::currentTestFunction() + QString(".ini")), QSettings::IniFormat);
        settings_->setValue("sessions/root", dir_.filePath(QTest::currentTestFunction()));
        settings_->setValue("camera/source", "mock");
    }

    void burstOfTenArrivesComplete() {
        Rig rig = makeRig({Step::burst(10)});
        QVERIFY(rig.app->newSession("Ráfaga"));
        rig.app->startCamera();
        QTRY_COMPARE_WITH_TIMEOUT(rig.app->photos()->rowCount(), 10, 5000);
        expectExact(*rig.app, 10);
    }

    void cableOutMidBurstLosesNothing() {
        // 4 fotos, cable fuera, la cámara vuelve, 5 fotos más.
        Rig rig =
            makeRig({Step::burst(4), Step::error(CameraError::Kind::Disconnected), Step::burst(5)});
        QVERIFY(rig.app->newSession("Cable"));
        rig.app->startCamera();
        QTRY_COMPARE_WITH_TIMEOUT(rig.app->photos()->rowCount(), 9, 10000);
        QCOMPARE(rig.app->cameraState(), QString("connected"));
        expectExact(*rig.app, 9);
    }

    void cameraOffAtStartThenOn() {
        // Tres intentos fallidos de conexión (cámara apagada) y luego dispara.
        Rig rig = makeRig({Step::photo("DSC1.JPG"), Step::photo("DSC2.JPG")}, 3);
        QVERIFY(rig.app->newSession("Apagada"));
        rig.app->startCamera();
        QTRY_COMPARE_WITH_TIMEOUT(rig.app->photos()->rowCount(), 2, 20000);
        expectExact(*rig.app, 2);
    }

    void diskFullThenFreedSavesEverythingInOrder() {
        TETHERSTUDIO_SKIP_WITHOUT_UNIX_PERMISSIONS();
        Rig rig = makeRig({Step::burst(3)});
        QVERIFY(rig.app->newSession("Disco"));
        const QString photos = rig.app->sessionFolder() + "/photos";
        QVERIFY(QFile::setPermissions(photos, QFileDevice::ReadOwner | QFileDevice::ExeOwner));
        rig.app->startCamera();
        QTRY_COMPARE_WITH_TIMEOUT(rig.app->pendingPhotos(), 3, 5000);
        QCOMPARE(rig.app->photos()->rowCount(), 0);
        QVERIFY(!rig.app->message().isEmpty());
        // El aviso grande dice por qué esperan (P053: antes no se veía).
        QVERIFY(!rig.app->pendingReason().isEmpty());
        QVERIFY(!rig.app->pendingRecovered());

        QVERIFY(QFile::setPermissions(
            photos, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner));
        QTRY_COMPARE_WITH_TIMEOUT(rig.app->photos()->rowCount(), 3, 5000);
        QCOMPARE(rig.app->pendingPhotos(), 0);
        QVERIFY(rig.app->message().isEmpty());
        QVERIFY(rig.app->pendingRecovered());  // «hay espacio otra vez», un momento
        QVERIFY(rig.app->pendingReason().isEmpty());
        QCOMPARE(rig.app->photos()->fileAt(0), QString("MOCK00001.JPG"));
        QCOMPARE(rig.app->photos()->fileAt(2), QString("MOCK00003.JPG"));
        expectExact(*rig.app, 3);
    }

    void repeatedEventsAndReusedNames() {
        // La cámara repite un aviso (misma foto) y el contador reusa un nombre.
        Rig rig = makeRig({Step::photo("DSC0001.JPG"), Step::repeat(), Step::repeat(),
                           Step::photo("DSC0001.JPG")});
        QVERIFY(rig.app->newSession("Repetidas"));
        rig.app->startCamera();
        QTRY_COMPARE_WITH_TIMEOUT(rig.app->photos()->rowCount(), 2, 5000);
        QTest::qWait(300);  // por si llegara alguna de más
        QCOMPARE(rig.app->photos()->fileAt(1), QString("DSC0001-2.JPG"));
        expectExact(*rig.app, 2);
    }

    void photosBeforeASessionAreKeptAndImported() {
        settings_->setValue("camera/source", "usb");  // cámara real (simulada), sin demostración
        Rig rig = makeRig({Step::burst(2)});
        rig.app->startCamera();
        QTRY_COMPARE_WITH_TIMEOUT(rig.app->inboxCount(), 2, 5000);
        QVERIFY(rig.app->newSession("Llegó tarde"));
        QCOMPARE(rig.app->importInbox(), 2);
        expectExact(*rig.app, 2);
    }

    void demoPhotosWithoutSessionNeverReachTheInbox() {
        Rig rig = makeRig({Step::burst(2)});
        QVERIFY(rig.app->demoMode());  // el ajuste «mock» de las pruebas es el modo demostración
        rig.app->startCamera();
        QTest::qWait(800);
        QCOMPARE(rig.app->inboxCount(), 0);
        QVERIFY(!QFileInfo::exists(rig.app->inboxDir()) ||
                QDir(rig.app->inboxDir()).entryList(QDir::Files).isEmpty());
    }

    void importSkipsCopiesWithAnotherName() {
        settings_->setValue("camera/demo", false);
        settings_->setValue("camera/source", "usb");
        Rig rig = makeRig({});
        QVERIFY(rig.app->newSession("Ya importada"));
        const QByteArray same = MockBackend::makeJpeg(7);
        QVERIFY(AtomicFile::write(rig.app->sessionFolder() + "/photos/A.JPG", same).has_value());
        QVERIFY(rig.app->openSession(rig.app->sessionFolder()));
        QVERIFY(QDir().mkpath(rig.app->inboxDir()));
        QVERIFY(AtomicFile::write(rig.app->inboxDir() + "/A-2.JPG", same).has_value());
        QVERIFY(AtomicFile::write(rig.app->inboxDir() + "/B.JPG", MockBackend::makeJpeg(8))
                    .has_value());
        // A-2 era la misma foto que A: se anota A (estaba sin anotar) y se copia solo B.
        QCOMPARE(rig.app->importInbox(), 2);
        QCOMPARE(QDir(rig.app->sessionFolder() + "/photos").entryList(QDir::Files).size(), 2);
        expectExact(*rig.app, 2);
        QVERIFY(!QFileInfo::exists(rig.app->sessionFolder() + "/photos/A-2.JPG"));
        QCOMPARE(rig.app->inboxCount(), 0);
    }

    void importIgnoresSymlinksInTheInbox() {
        // Un enlace en «Sin sesión» (carpeta compartida) no copia a la sesión el
        // archivo al que apunta.
        settings_->setValue("camera/demo", false);
        settings_->setValue("camera/source", "usb");
        Rig rig = makeRig({});
        QVERIFY(rig.app->newSession("Con enlace"));
        QVERIFY(QDir().mkpath(rig.app->inboxDir()));
        QTemporaryDir elsewhere;
        const QString secret = elsewhere.filePath("privado.jpg");
        QVERIFY(AtomicFile::write(secret, MockBackend::makeJpeg(9)).has_value());
        if (!makeSymlink(secret, rig.app->inboxDir() + "/X.JPG"))
            QSKIP("Este sistema no deja crear enlaces simbólicos");
        QCOMPARE(rig.app->importInbox(), 0);
        QVERIFY(!QFileInfo::exists(rig.app->sessionFolder() + "/photos/X.JPG"));
    }

    void switchingSessionsMidStreamFilesEachPhotoOnce() {
        Rig rig =
            makeRig({Step::burst(2), Step::idle(), Step::idle(), Step::idle(), Step::burst(2)});
        QVERIFY(rig.app->newSession("Primera"));
        const QString first = rig.app->sessionFolder();
        rig.app->startCamera();
        QTRY_COMPARE_WITH_TIMEOUT(rig.app->photos()->rowCount(), 2, 5000);
        QVERIFY(rig.app->newSession("Segunda"));
        QTRY_COMPARE_WITH_TIMEOUT(rig.app->photos()->rowCount(), 2, 5000);
        expectExact(*rig.app, 2);
        QVERIFY(rig.app->openSession(first));
        expectExact(*rig.app, 2);
    }

    void quittingWithPendingWorkKeepsWhatWasSaved() {
        QString folder;
        {
            Rig rig = makeRig({Step::burst(5)});
            QVERIFY(rig.app->newSession("Salida"));
            folder = rig.app->sessionFolder();
            rig.app->startCamera();
            QTRY_COMPARE_WITH_TIMEOUT(rig.app->photos()->rowCount(), 5, 5000);
            rig.app->photos()->setRating(4, 5);  // pendiente de guardar al destruir
        }
        const auto loaded = SessionStore(QFileInfo(folder).absolutePath()).load(folder, false);
        QVERIFY(loaded);
        QCOMPARE(loaded->session.photos().size(), 5);
        QCOMPARE(loaded->session.photos().at(4).rating, 5);
        QVERIFY(SessionCheck::run(*loaded).ok());
    }
};

QTEST_MAIN(TstRobustness)
#include "tst_robustness.moc"

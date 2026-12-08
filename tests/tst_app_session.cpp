#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QtTest>

#include <QTcpServer>
#include <QUuid>

#include "AppFixture.h"
#include "app/ShareController.h"
#include "app/StationController.h"
#include "core/session/SessionStore.h"
#include "PlatformSkips.h"
#include "core/session/SessionManifest.h"
#include "core/session/SyncSidecar.h"
#include "core/util/AtomicFile.h"

// Sesiones: fotos que llegan, guardado, reapertura, borrado, exportación y diagnóstico.
class TstAppSession : public QObject, private AppFixture {
    Q_OBJECT

private slots:
    void init() {
        QVERIFY(dir_.isValid());
        resetSettings();
    }

    void photosArriveSaveAndReopen() {
        AppController app(scripted(3), settings_.get());
        QSignalSpy arrived(&app, &AppController::photoArrived);
        QVERIFY(app.newSession("Boda / Lucía"));
        QVERIFY(app.sessionOpen());
        QTRY_COMPARE_WITH_TIMEOUT(app.sessions()->rowCount(), 1,
                                  3000);  // se lista en segundo plano
        app.startCamera();
        QTRY_COMPARE_WITH_TIMEOUT(arrived.count(), 3, 5000);
        QCOMPARE(app.photos()->rowCount(), 3);
        QCOMPARE(app.lastFile(), QString("DSC3.JPG"));
        QCOMPARE(app.cameraState(), QString("connected"));

        app.photos()->setRating(0, 4);
        app.photos()->togglePicked(2);
        const QString folder = app.sessionFolder();
        app.closeSession();  // guarda lo pendiente
        QVERIFY(!app.sessionOpen());
        QCOMPARE(app.photos()->rowCount(), 0);

        QVERIFY(app.openSession(folder));
        // Tiene una elegida: se abre con el filtro «Elegidas» (CAP-07).
        QCOMPARE(app.photos()->filter(), int(PhotoModel::Picked));
        app.photos()->setFilter(PhotoModel::All);
        QCOMPARE(app.photos()->rowCount(), 3);
        QCOMPARE(app.photos()->data(app.photos()->index(0), PhotoModel::RatingRole).toInt(), 4);
        QCOMPARE(app.exportText(0, 1, 0), QString("DSC3.ARW\n"));
        QCOMPARE(app.exportText(2, 0, 1), QString("DSC1.JPG, DSC3.JPG"));
        QCOMPARE(app.exportText(1, 2, 0), QString("DSC1.JPG\nDSC1.ARW\n"));
        QVERIFY(!app.openSession(dir_.filePath("no-existe")));
        QVERIFY(!app.message().isEmpty());
    }

    void ratingsAreSavedAfterAShortDelay() {
        AppController app(scripted(1), settings_.get());
        QSignalSpy arrived(&app, &AppController::photoArrived);
        QVERIFY(app.newSession("Retrato"));
        app.startCamera();
        QVERIFY(arrived.wait(5000));
        app.photos()->setRating(0, 2);
        const QString manifest = app.sessionFolder() + "/session.json";
        QTRY_VERIFY_WITH_TIMEOUT(
            [&] {
                QFile f(manifest);
                if (!f.open(QIODevice::ReadOnly)) return false;
                const auto saved = SessionManifest::fromJson(f.readAll());
                return saved && saved->countWithRating(2) == 1;
            }(),
            3000);
    }

    void exifIsReadInBackground() {
        AppController app(scripted(0), settings_.get());
        const QString path = dir_.filePath("x.jpg");
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(MockBackend::makeJpeg(1));
        f.close();
        QSignalSpy ready(&app, &AppController::exifReady);
        app.requestExif(path);
        QVERIFY(ready.wait(3000));
        const QVariantMap info = ready.first().at(1).toMap();
        QCOMPARE(info.value("file").toString(), QString("x.jpg"));
        QVERIFY(info.value("dimensions").toString().contains("×"));
    }

    void exifCarriesTheCameraOfASessionPhoto() {
        AppController app(scripted(0), settings_.get());
        QVERIFY(app.newSession("Info"));
        const QString path = app.sessionFolder() + "/photos/AAA1.JPG";
        QVERIFY(AtomicFile::write(path, MockBackend::makeJpeg(1)).has_value());
        app.onPhotoSaved("mock", path, {});
        QSignalSpy ready(&app, &AppController::exifReady);
        app.requestExif(path);
        QVERIFY(ready.wait(3000));
        QCOMPARE(ready.first().at(1).toMap().value("camera").toString(),
                 app.cameraDeck()->displayName("mock"));

        // Un archivo de fuera de la sesión no tiene cámara.
        const QString outside = dir_.filePath("fuera.jpg");
        QVERIFY(AtomicFile::write(outside, MockBackend::makeJpeg(2)).has_value());
        app.requestExif(outside);
        QVERIFY(ready.wait(3000));
        QVERIFY(!ready.last().at(1).toMap().contains("camera"));
    }

    void reopeningTheOpenSessionKeepsPendingEdits() {
        AppController app(scripted(1), settings_.get());
        QSignalSpy arrived(&app, &AppController::photoArrived);
        QVERIFY(app.newSession("Misma"));
        app.startCamera();
        QVERIFY(arrived.wait(5000));
        app.photos()->setRating(0, 3);  // aún sin guardar (retardo de 300 ms)
        QVERIFY(app.openSession(app.sessionFolder()));
        QCOMPARE(app.photos()->data(app.photos()->index(0), PhotoModel::RatingRole).toInt(), 3);
        QVERIFY(app.flush());
        QFile f(app.sessionFolder() + "/session.json");
        QVERIFY(f.open(QIODevice::ReadOnly));
        const auto saved = SessionManifest::fromJson(f.readAll());
        QVERIFY(saved);
        QCOMPARE(saved->countWithRating(3), 1);
    }

    void photoWithoutSessionGoesToInbox() {
        settings_->setValue("camera/source", "usb");  // sin modo demostración
        AppController app(scripted(1), settings_.get());
        app.startCamera();
        QTRY_VERIFY_WITH_TIMEOUT(app.message().contains("sin sesión"), 5000);
        QVERIFY(QFileInfo::exists(app.inboxDir() + "/DSC1.JPG"));
        QTRY_COMPARE_WITH_TIMEOUT(app.inboxCount(), 1, 3000);
        // La bandeja no es una sesión: no aparece en la lista.
        QSignalSpy listed(&app, &AppController::sessionsChanged);
        app.refreshSessions();
        QVERIFY(listed.wait(3000));
        QCOMPARE(app.sessions()->rowCount(), 0);

        // Al abrir una sesión, la foto se importa y sale de la bandeja.
        QVERIFY(app.newSession("Tarde"));
        QCOMPARE(app.importInbox(), 1);
        QCOMPARE(app.photos()->rowCount(), 1);
        QCOMPARE(app.inboxCount(), 0);
        QVERIFY(QFileInfo::exists(app.sessionFolder() + "/photos/DSC1.JPG"));
        QCOMPARE(app.importInbox(), 0);
    }

    void openingRecoversPhotosWrittenButNotNoted() {
        AppController app(scripted(0), settings_.get());
        QVERIFY(app.newSession("Corte"));
        const QString folder = app.sessionFolder();
        app.closeSession();
        // Como si la app se hubiera cerrado entre escribir la foto y anotarla.
        QVERIFY(
            AtomicFile::write(folder + "/photos/DSC9.JPG", MockBackend::makeJpeg(9)).has_value());
        QVERIFY(app.openSession(folder));
        QCOMPARE(app.photos()->rowCount(), 1);
        QVERIFY(app.message().contains("recuperaron 1"));
        app.closeSession();
        QVERIFY(app.openSession(folder));
        QCOMPARE(app.photos()->rowCount(), 1);  // ya anotada: no se repite
    }

    void diagnosticsReportHasVersionsAndLog() {
        AppController app(scripted(0), settings_.get());
        QVERIFY(app.newSession("Boda de Lucía Pérez"));
        const QString path = app.exportDiagnostics(dir_.path());
        QVERIFY(!path.isEmpty());
        QFile f(path);
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QString text = QString::fromUtf8(f.readAll());
        QVERIFY(text.contains("libgphoto2:"));
        QVERIFY(text.contains("--- Registro ---"));
        QVERIFY(text.contains("Origen: mock"));
        QVERIFY(!text.contains(QDir::homePath()));
        QVERIFY(!text.contains("Lucía Pérez"));  // sin nombres de clientes
        QVERIFY(text.contains("sesión-1"));
    }

    void mosaicShowsOneSessionAtATimeWithNameAndCount() {
        AppController app(scripted(8), settings_.get());
        QSignalSpy arrived(&app, &AppController::photoArrived);
        QVERIFY(app.newSession("Retrato Ana"));
        app.startCamera();
        QTRY_COMPARE_WITH_TIMEOUT(arrived.count(), 8, 5000);
        app.closeSession();
        QTRY_VERIFY_WITH_TIMEOUT(app.mosaic().size() == 1, 3000);

        const QVariantMap group = app.mosaic().first().toMap();
        QCOMPARE(group.value("name").toString(), QString("Retrato Ana"));
        QCOMPARE(group.value("photoCount").toInt(), 8);
        // Seis fotos de la misma sesión: el mosaico es de 2 × 3.
        QCOMPARE(group.value("sources").toStringList().size(), 6);
        // A pantalla completa, todas las de la muestra.
        QCOMPARE(app.mosaicWall().first().toMap().value("sources").toStringList().size(), 8);
    }

    void opensAWindowsSessionAndKeepsSyncJsonUpToDate() {
        // Una sesión hecha en Windows: session.json sin «id» y su sync.json.
        const QString root = dir_.filePath(QTest::currentTestFunction());
        const QString folder = root + "/2026-11-27 Prueba";
        QVERIFY(QDir().mkpath(folder + "/photos"));
        QVERIFY(QDir().mkpath(folder + "/.tetherstudio"));
        QVERIFY(QFile::copy(QStringLiteral(TETHERSTUDIO_TEST_DATA "/windows-session.json"),
                            folder + "/session.json"));
        QVERIFY(QFile::copy(QStringLiteral(TETHERSTUDIO_TEST_DATA "/windows-sync.json"),
                            folder + "/.tetherstudio/sync.json"));
        QFile::setPermissions(folder + "/session.json", QFile::ReadOwner | QFile::WriteOwner);
        QFile::setPermissions(folder + "/.tetherstudio/sync.json",
                              QFile::ReadOwner | QFile::WriteOwner);

        AppController app(scripted(0), settings_.get());
        QVERIFY(app.openSession(folder));
        QCOMPARE(app.photos()->total(), 4);
        app.photos()->setSelectionModule(true);
        app.photos()->setFilter(PhotoModel::All);
        app.photos()->rate(0, 5);
        QVERIFY(app.flush());

        QFile m(folder + "/session.json");
        QVERIFY(m.open(QIODevice::ReadOnly));
        const QByteArray manifest = m.readAll();
        const QJsonObject saved = QJsonDocument::fromJson(manifest).object();
        // El id es el que calculó Windows (sessionId de sync.json).
        QCOMPARE(saved.value("id").toString(), QString("9d5e66dc-9482-5c04-b00f-928cbe6fc669"));
        QCOMPARE(saved.value("ratings").toObject().value("DSC09126.JPG").toInt(), 5);

        auto sync = SyncSidecar::load(folder);
        QVERIFY(sync);
        const QString station = settings_->value("sync/stationId").toString();
        QVERIFY(!station.isEmpty());
        const QJsonArray rating = sync->json()
                                      .value("registers")
                                      .toObject()
                                      .value("fdb36909-1475-4971-bf54-acfb0436408d")
                                      .toObject()
                                      .value("rating")
                                      .toArray();
        QCOMPARE(rating.at(0).toInt(), 5);
        QVERIFY(rating.at(1).toString().endsWith(":" + station));
        QCOMPARE(sync->json().value("lastProjectionHash").toString(),
                 SyncSidecar::hashOf(manifest));
    }

    void deleteEndAndTrashSession() {
        // Solo la primera conexión trae fotos: si al volver la cámara las repitiera, se
        // estarían escribiendo en la carpeta mientras se borra, y Windows no borra
        // archivos abiertos.
        auto connections = std::make_shared<int>(0);
        const auto firstConnectionOnly = [connections](const QString& source) {
            return scripted(++*connections == 1 ? 3 : 0)(source);
        };
        AppController app(firstConnectionOnly, settings_.get());
        app.setUseTrash(false);  // las pruebas no llenan la papelera del usuario
        QSignalSpy arrived(&app, &AppController::photoArrived);
        QVERIFY(app.newSession("Borrar"));
        app.startCamera();
        QTRY_COMPARE_WITH_TIMEOUT(arrived.count(), 3, 5000);
        const QString folder = app.sessionFolder();
        app.photos()->togglePicked(1);

        QVERIFY(app.deletePhoto("DSC2.JPG"));
        QVERIFY(!QFileInfo::exists(folder + "/photos/DSC2.JPG"));
        QCOMPARE(app.photos()->rowCount(), 2);
        QVERIFY(!app.deletePhoto("DSC2.JPG"));  // ya no está

        // «Terminar sesión»: guarda, cierra y suelta la cámara.
        app.endSession();
        QVERIFY(!app.sessionOpen());
        QTRY_COMPARE_WITH_TIMEOUT(app.cameraState(), QString("disconnected"), 3000);

        // Al reabrir, la foto borrada no vuelve; al abrir otra sesión, la cámara vuelve.
        QVERIFY(app.openSession(folder));
        QCOMPARE(app.photos()->total(), 2);
        QTRY_COMPARE_WITH_TIMEOUT(app.cameraState(), QString("connected"), 3000);
        QVERIFY2(app.trashSession(), qPrintable(app.message() + " · " + app.hint()));
        QVERIFY(!QFileInfo::exists(folder));
        QVERIFY(!app.sessionOpen());
    }

    void endingASessionThatCannotBeSavedAsksAndCanForce() {
        TETHERSTUDIO_SKIP_WITHOUT_UNIX_PERMISSIONS();
        AppController app(scripted(1), settings_.get());
        QSignalSpy failed(&app, &AppController::endSessionFailed);
        QSignalSpy arrived(&app, &AppController::photoArrived);
        QVERIFY(app.newSession("Bloqueada"));
        app.startCamera();
        QVERIFY(arrived.wait(5000));
        const QString folder = app.sessionFolder();
        // Como «Acceso controlado a carpetas» en Windows: la carpeta deja de aceptar escrituras.
        QFile::setPermissions(folder, QFileDevice::ReadOwner | QFileDevice::ExeOwner);
        app.photos()->setRating(0, 3);  // queda pendiente de guardar

        app.endSession();
        QVERIFY(app.sessionOpen());  // no se cierra sola sin avisar
        QCOMPARE(failed.count(), 1);
        QVERIFY(!failed.first().first().toString().isEmpty());

        app.endSession(true);  // «Terminar sin guardar»
        QFile::setPermissions(
            folder, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
        QVERIFY(!app.sessionOpen());
        QTRY_COMPARE_WITH_TIMEOUT(app.cameraState(), QString("disconnected"), 3000);
    }

    void aBlockedSaveIsWarnedOnceWithWhatToCheck() {
        TETHERSTUDIO_SKIP_WITHOUT_UNIX_PERMISSIONS();
        AppController app(scripted(0), settings_.get());
        QVERIFY(app.newSession("Solo lectura"));
        const QString folder = app.sessionFolder();
        const QString photo = folder + "/photos/A.JPG";
        QVERIFY(AtomicFile::write(photo, MockBackend::makeJpeg(1)).has_value());
        app.onPhotoSaved("mock", photo, {});
        int warnings = 0;
        connect(&app, &AppController::messageChanged, this, [&] {
            if (app.message().startsWith("No se puede guardar la sesión")) ++warnings;
        });
        QFile::setPermissions(folder, QFileDevice::ReadOwner | QFileDevice::ExeOwner);
        app.photos()->setRating(0, 3);
        QVERIFY(!app.flush());  // primer fallo: sin aviso, se reintenta
        QCOMPARE(warnings, 0);
        // Reintentos cada 2 s: desde el segundo fallo, un único aviso.
        QTRY_COMPARE_WITH_TIMEOUT(warnings, 1, 5000);
        QTest::qWait(4500);  // dos reintentos más
        QFile::setPermissions(
            folder, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
        QCOMPARE(warnings, 1);
        QVERIFY(app.hint().contains(folder + "/session.json"));
        QVERIFY(app.hint().contains("permisos"));
        QTRY_VERIFY_WITH_TIMEOUT(app.flush(), 3000);  // al desbloquear, se guarda
    }

    void assigningAProfileToTheOpenSessionKeepsOneId() {
        AppController app(scripted(0), settings_.get());
        const QString bodas = app.newProfile("Bodas");
        // Una sesión de la Mac antigua: sin id ni perfil.
        const QString folder = app.sessionsRoot() + "/2025-05-01 Antigua";
        QVERIFY(QDir().mkpath(folder + "/photos"));
        QVERIFY(AtomicFile::write(
                    folder + "/session.json",
                    R"({"name":"Antigua","createdAt":"2025-05-01T10:00:00Z","photos":[]})")
                    .has_value());
        QVERIFY(app.openSession(folder));
        QVERIFY(app.assignProfile(folder, bodas));
        const QString photo = folder + "/photos/A.JPG";
        QVERIFY(AtomicFile::write(photo, MockBackend::makeJpeg(1)).has_value());
        app.onPhotoSaved("mock", photo, {});
        QVERIFY(app.flush());

        QFile m(folder + "/session.json");
        QVERIFY(m.open(QIODevice::ReadOnly));
        const QJsonObject saved = QJsonDocument::fromJson(m.readAll()).object();
        auto sync = SyncSidecar::load(folder);
        QVERIFY(sync);
        // Un solo id: el de la sesión abierta, en session.json y en sync.json.
        QCOMPARE(saved.value("id").toString(), app.opened_->session.id);
        QCOMPARE(sync->json().value("sessionId").toString(), app.opened_->session.id);
        QCOMPARE(app.opened_->session.origin.profileId, bodas);
    }
    void aSaveThatWorksAgainClearsTheBlockedWarning() {
        AppController app(scripted(0), settings_.get());
        QVERIFY(app.newSession("Vuelve"));
        app.saveBlockedWarned_ = true;
        app.saveFailures_ = 3;
        app.setMessage("No se puede guardar la sesión; se sigue reintentando", "Revisa");
        app.dirty_ = true;
        QVERIFY(app.flush());
        QCOMPARE(app.message(), QString());
        QVERIFY(!app.saveBlockedWarned_);  // si vuelve a fallar, se vuelve a avisar
        // Otro aviso en pantalla no se toca.
        app.setMessage("Otro aviso", {});
        app.dirty_ = true;
        QVERIFY(app.flush());
        QCOMPARE(app.message(), QString("Otro aviso"));
    }
    void changesFromAMobileRefreshTheGalleryAndAreAnnounced() {
        // P019: un móvil elige y califica en la sesión abierta; la galería se pone al día
        // sola y en Captura sale «<dispositivo> eligió N y calificó M».
        AppController app(scripted(0), settings_.get());
        QVERIFY(app.newSession("Móvil"));
        const QString photos = app.sessionFolder() + "/photos/";
        for (const QString name : {"A.JPG", "B.JPG", "C.JPG"}) {
            QVERIFY(AtomicFile::write(photos + name, MockBackend::makeJpeg(1)).has_value());
            app.onPhotoSaved("mock", photos + name, {});
        }
        QVERIFY(app.flush());
        auto sidecar = SyncSidecar::load(app.sessionFolder());
        QVERIFY(sidecar);
        const QString sessionId = sidecar->json().value("sessionId").toString();
        QCOMPARE(app.station()->share()->followedSession(), sessionId);

        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        const auto reg = [&](bool picked, int stars, int step = 1) {
            const QString hlc = QStringLiteral("%1:0:movil").arg(now + 1000 * step);
            return QJsonObject{{"picked", QJsonArray{picked, hlc}}, {"rating", QJsonArray{stars, hlc}}};
        };
        const QJsonObject registers{{sidecar->photoId("A.JPG"), reg(true, 4)},
                                    {sidecar->photoId("B.JPG"), reg(true, 0)},
                                    {sidecar->photoId("C.JPG"), reg(false, 2)}};
        PeerDevice device{QUuid::createUuid().toString(QUuid::WithoutBraces),
                          QStringLiteral("Móvil de Ana"), QStringLiteral("client")};
        QSignalSpy notice(&app, &AppController::deviceNoticeChanged);
        app.station()->share()->mergeRemote(sessionId, registers, device);

        QCOMPARE(app.deviceNotice(), QString("Móvil de Ana eligió 2 y calificó 2"));
        QCOMPARE(notice.count(), 1);
        app.photos()->setFilter(PhotoModel::All);
        const auto roleOf = [&](const QString& file, int role) {
            for (int row = 0; row < app.photos()->rowCount(); ++row) {
                const QModelIndex i = app.photos()->index(row);
                if (i.data(PhotoModel::FileRole).toString() == file) return i.data(role);
            }
            return QVariant();
        };
        QCOMPARE(roleOf("A.JPG", PhotoModel::RatingRole).toInt(), 4);
        QCOMPARE(roleOf("C.JPG", PhotoModel::RatingRole).toInt(), 2);
        QVERIFY(roleOf("A.JPG", PhotoModel::PickedRole).toBool());
        QVERIFY(roleOf("B.JPG", PhotoModel::PickedRole).toBool());
        QVERIFY(!roleOf("C.JPG", PhotoModel::PickedRole).toBool());

        // Los cambios de otro puesto (sin dispositivo) no avisan; el aviso se va solo.
        app.station()->share()->mergeRemote(sessionId, QJsonObject{{sidecar->photoId("C.JPG"),
                                                                    reg(false, 5, 2)}});
        QCOMPARE(notice.count(), 1);
        QTRY_VERIFY_WITH_TIMEOUT(app.deviceNotice().isEmpty(), AppController::kDeviceNoticeMs + 2000);
    }

    void aCopiedPhotoKeepsTheIdItBroughtEvenWithPendingChanges() {
        // P085 (C++ A1): la copia continua anota el id en sync.json y luego avisa;
        // guardar lo pendiente antes de añadir la foto no debe borrar ese id.
        AppController app(scripted(0), settings_.get());
        QVERIFY(app.newSession("Copia"));
        const QString folder = app.sessionFolder();
        const QString photos = folder + "/photos/";
        QVERIFY(AtomicFile::write(photos + "A.JPG", MockBackend::makeJpeg(1)).has_value());
        app.onPhotoSaved("mock", photos + "A.JPG", {});
        app.photos()->setRating(0, 3);  // un cambio sin guardar
        QVERIFY(app.dirty_);

        QVERIFY(AtomicFile::write(photos + "B.JPG", MockBackend::makeJpeg(2)).has_value());
        auto sidecar = SyncSidecar::load(folder);
        QVERIFY(sidecar);
        const QString remoteId = "11111111-2222-3333-4444-555555555555";
        QVERIFY(sidecar->merge(QJsonObject(), {{"B.JPG", remoteId}}).has_value());
        QVERIFY(sidecar->save(folder).has_value());

        app.onPhotoCopied(photos + "B.JPG", QDateTime::currentDateTimeUtc(), "Otra");
        auto after = SyncSidecar::load(folder);
        QVERIFY(after);
        QCOMPARE(after->photoId("B.JPG"), remoteId);
        QCOMPARE(app.photos()->total(), 2);
    }
    void aPhotoFromAnotherStationMovesLatestLikeOneFromTheCamera() {
        // P086 (prueba T4): con la cámara en otro puesto, «Última» no seguía las fotos
        // que llegaban por la copia continua.
        AppController app(scripted(0), settings_.get());
        QVERIFY(app.newSession("Otro puesto"));
        const QString photos = app.sessionFolder() + "/photos/";
        QSignalSpy arrived(&app, &AppController::photoArrived);

        QVERIFY(AtomicFile::write(photos + "R1.JPG", MockBackend::makeJpeg(1)).has_value());
        app.onPhotoCopied(photos + "R1.JPG", QDateTime::currentDateTimeUtc(), "Otra");
        QCOMPARE(app.lastFile(), QString("R1.JPG"));
        QCOMPARE(arrived.count(), 1);

        // Repetida: no vuelve a avisar.
        app.onPhotoCopied(photos + "R1.JPG", QDateTime::currentDateTimeUtc(), "Otra");
        QCOMPARE(arrived.count(), 1);
    }
    void theSameCameraWithASpaceInItsNameIsNotTwoCameras() {
        AppController app(scripted(0), settings_.get());
        QVERIFY(app.newSession("Espacio"));
        const QString photos = app.sessionFolder() + "/photos/";
        QVERIFY(AtomicFile::write(photos + "B.JPG", MockBackend::makeJpeg(1)).has_value());
        app.onPhotoSaved("mock", photos + "B.JPG", {});
        app.opened_->session.setCamera("B.JPG", "Cámara A");  // ya limpio, como en el manifiesto
        QVERIFY(AtomicFile::write(photos + "B-2.JPG", MockBackend::makeJpeg(1)).has_value());
        app.opened_->session.addPhoto("B-2.JPG", {});
        app.warnNameClash("B-2.JPG", "Cámara A ");
        QVERIFY(app.message() != QString("Dos cámaras usan el mismo nombre de archivo"));
    }
    void aJumpInNumberingWarnsWhichPhotosStayedOnTheCard() {
        // P056a (hallazgo 3 de P053): tras un corte, lo disparado queda en la tarjeta.
        AppController app(scripted(0), settings_.get());
        QVERIFY(app.newSession("Corte"));
        const QString photos = app.sessionFolder() + "/photos/";
        QSignalSpy changed(&app, &AppController::missingChanged);
        for (const QString name : {"DSC09870.JPG", "DSC09871.JPG", "DSC09885.JPG"}) {
            QVERIFY(AtomicFile::write(photos + name, MockBackend::makeJpeg(1)).has_value());
            app.onPhotoSaved("mock", photos + name, {});
        }
        QCOMPARE(changed.count(), 1);
        QVERIFY(app.missingNotice().contains("Faltan 13 fotos"));
        QVERIFY(app.missingNotice().contains("DSC09872–DSC09884"));
        QCOMPARE(app.opened_->session.missing.size(), 1);
        app.dismissMissing();
        QVERIFY(app.missingNotice().isEmpty());
        QCOMPARE(app.opened_->session.missing.size(), 1);  // lo anotado se queda
    }

    void aSessionStartsWithoutACamera() {
        // CAP-06 (P028): sin cámara ni demostración, «Iniciar» funciona igual.
        settings_->setValue("camera/source", "usb");
        AppController app(unreachable(), settings_.get());
        QVERIFY(!app.demoMode());
        app.startCamera();
        QVERIFY(app.cameraState() != QString("connected"));
        QVERIFY(app.newSession("Sin cámara"));
        QVERIFY(app.sessionOpen());
    }

    void blockedSessionsFolderIsReportedAtStart() {
        TETHERSTUDIO_SKIP_WITHOUT_UNIX_PERMISSIONS();
        const QString root = settings_->value("sessions/root").toString();
        QVERIFY(QDir().mkpath(root));
        QFile::setPermissions(root, QFileDevice::ReadOwner | QFileDevice::ExeOwner);
        AppController app(scripted(0), settings_.get());
        QVERIFY(!app.sessionsRootWritable());
        QVERIFY(app.message().contains(QStringLiteral("No se puede guardar")));
        QVERIFY(app.hint().contains(QStringLiteral("Ajustes")));
        const bool created = app.newSession("No cabe");  // se dice antes de crear nada
        QFile::setPermissions(
            root, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
        QVERIFY(!created);
        QVERIFY(app.newSession("Ya cabe"));  // al desbloquearla se puede seguir
        QVERIFY(app.sessionsRootWritable());
    }

    void sessionWithPicksOpensOnPickedFilter() {
        AppController app(scripted(2), settings_.get());
        QSignalSpy arrived(&app, &AppController::photoArrived);
        QVERIFY(app.newSession("Filtro"));
        app.startCamera();
        QTRY_COMPARE_WITH_TIMEOUT(arrived.count(), 2, 5000);
        const QString folder = app.sessionFolder();
        app.closeSession();
        QVERIFY(app.openSession(folder));
        QCOMPARE(app.photos()->filter(), int(PhotoModel::All));  // sin elegidas: todas
        app.photos()->togglePicked(0);
        app.closeSession();
        QVERIFY(app.openSession(folder));
        QCOMPARE(app.photos()->filter(), int(PhotoModel::Picked));
        QCOMPARE(app.photos()->rowCount(), 1);
    }

    void exportListPhotoAndGroupDelete() {
        AppController app(scripted(3), settings_.get());
        app.setUseTrash(false);
        QSignalSpy arrived(&app, &AppController::photoArrived);
        QVERIFY(app.newSession("Exportar"));
        QTRY_COMPARE_WITH_TIMEOUT(arrived.count(), 3, 5000);
        app.photos()->togglePicked(0);
        QCOMPARE(app.exportText(0, 3, 0), QString("DSC1\n"));  // sin extensión

        // .txt en UTF-8, y la carpeta queda recordada.
        QCOMPARE(app.exportFolder(), app.sessionFolder());
        const QString txt = dir_.filePath("lista ñ.txt");
        QVERIFY(app.saveText(QUrl::fromLocalFile(txt).toString(), "DSC1.ARW\n"));
        QCOMPARE(app.exportFolder(), dir_.path());
        QFile f(txt);
        QVERIFY(f.open(QIODevice::ReadOnly));
        QCOMPARE(f.readAll(), QByteArray("DSC1.ARW\n"));

        // Copia de la foto: nunca sobre sí misma.
        QVERIFY(!app.exportPhoto("DSC1.JPG", app.sessionFolder() + "/photos/DSC1.JPG"));
        QVERIFY(app.exportPhoto("DSC1.JPG", dir_.filePath("copia.jpg")));
        QCOMPARE(QFileInfo(dir_.filePath("copia.jpg")).size(),
                 QFileInfo(app.sessionFolder() + "/photos/DSC1.JPG").size());

        QCOMPARE(app.deletePhotos({"DSC2.JPG", "NOPE.JPG", "DSC3.JPG"}), QStringList{"NOPE.JPG"});
        QCOMPARE(app.photos()->total(), 1);
    }

    void newSessionStartsInSessionModuleFollowingLatest() {
        AppController app(scripted(0), settings_.get());
        app.setFollowLatest(false);
        app.photos()->setSelectionModule(true);
        app.photos()->setFilter(PhotoModel::Picked);
        QVERIFY(app.newSession("Nueva"));
        QVERIFY(app.followLatest());
        QVERIFY(!app.photos()->selectionModule());
        QCOMPARE(app.photos()->filter(), int(PhotoModel::All));
    }

    void firstPhotoOfANewSessionIsAnnouncedOnce() {
        AppController app(scripted(3), settings_.get());
        QSignalSpy first(&app, &AppController::firstPhotoArrived);
        QSignalSpy arrived(&app, &AppController::photoArrived);
        QVERIFY(app.newSession("Estreno"));
        app.startCamera();
        QTRY_COMPARE_WITH_TIMEOUT(arrived.count(), 3, 5000);
        QCOMPARE(first.count(), 1);
        QCOMPARE(first.at(0).at(0).toInt(), 0);  // la fila de esa primera foto
    }

    void aReopenedSessionDoesNotAnnounceAFirstPhoto() {
        AppController app(scripted(2), settings_.get());
        QSignalSpy first(&app, &AppController::firstPhotoArrived);
        QSignalSpy arrived(&app, &AppController::photoArrived);
        QVERIFY(app.newSession("Sin fotos aún"));
        const QString folder = app.sessionFolder();
        app.closeSession();  // antes de que llegue ninguna
        QVERIFY(app.openSession(folder));
        app.startCamera();
        QTRY_COMPARE_WITH_TIMEOUT(arrived.count(), 2, 5000);
        QCOMPARE(first.count(), 0);
    }

    void eachPhotoKeepsTheCameraThatTookIt() {
        // Dos cámaras simuladas, cada una con su prefijo.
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
        QVERIFY(app.newSession("Uno"));
        app.startCamera();
        QVERIFY(app.cameraDeck()->connectCamera("wifi:10.0.0.7"));
        QTRY_COMPARE_WITH_TIMEOUT(arrived.count(), 4, 5000);
        const QString first = app.cameraDeck()->displayName("mock");
        const QString second = app.cameraDeck()->displayName("wifi:10.0.0.7");
        QVERIFY(!first.isEmpty() && !second.isEmpty() && first != second);
        const auto cameraOf = [&app](const QString& file) {
            const Photo* p = app.opened_->session.photo(file);
            return p ? p->camera : QStringLiteral("(no está)");
        };
        QCOMPARE(cameraOf("AAA1.JPG"), first);
        QCOMPARE(cameraOf("BBB2.JPG"), second);

        // Tras cambiar de sesión: la nueva anota la suya y la que llega tarde
        // a la sesión ya cerrada se anota en esa, también con su cámara.
        const QString oldFolder = app.sessionFolder();
        QVERIFY(app.newSession("Dos"));
        const QString late = oldFolder + "/photos/BBB3.JPG";
        const QString fresh = app.sessionFolder() + "/photos/AAA3.JPG";
        QVERIFY(AtomicFile::write(late, MockBackend::makeJpeg(3)).has_value());
        QVERIFY(AtomicFile::write(fresh, MockBackend::makeJpeg(4)).has_value());
        app.onPhotoSaved("wifi:10.0.0.7", late, {});
        app.onPhotoSaved("mock", fresh, {});
        QCOMPARE(cameraOf("AAA3.JPG"), first);
        QVERIFY(app.openSession(oldFolder));
        QCOMPARE(cameraOf("BBB3.JPG"), second);
        QCOMPARE(cameraOf("AAA2.JPG"), first);  // guardado en disco, no solo en memoria
    }

    void twoCamerasWithTheSameFileNameAreWarnedOnce() {
        AppController app(scripted(0), settings_.get());
        QVERIFY(app.newSession("Nombres"));
        const QString photos = app.sessionFolder() + "/photos/";
        const auto arrive = [&](const QString& source, const QString& file) {
            QVERIFY(AtomicFile::write(photos + file, MockBackend::makeJpeg(1)).has_value());
            app.onPhotoSaved(source, photos + file, {});
        };
        const QString warning = "Dos cámaras usan el mismo nombre de archivo";
        int warnings = 0;
        connect(&app, &AppController::messageChanged, this, [&] {
            if (app.message() == warning) ++warnings;
        });

        // La misma cámara repite número (p. ej. contador reiniciado): no se avisa.
        arrive("mock", "DSC1.JPG");
        arrive("mock", "DSC1-2.JPG");
        QCOMPARE(warnings, 0);

        // Otra cámara con el mismo nombre: se avisa una sola vez por sesión.
        arrive("wifi:10.0.0.7", "DSC1-3.JPG");
        QCOMPARE(warnings, 1);
        QCOMPARE(app.hint(), QString("Cambia el prefijo en el menú de una de ellas"));
        arrive("mock", "DSC2.JPG");
        arrive("wifi:10.0.0.7", "DSC2-2.JPG");
        QCOMPARE(warnings, 1);

        // En otra sesión vuelve a avisar (antes se quita el aviso de la pantalla).
        app.setMessage({}, {});
        QVERIFY(app.newSession("Otra"));
        const QString other = app.sessionFolder() + "/photos/";
        for (const auto& [source, file] :
             {std::pair{"mock", "A.JPG"}, {"wifi:10.0.0.7", "A-2.JPG"}}) {
            QVERIFY(AtomicFile::write(other + file, MockBackend::makeJpeg(1)).has_value());
            app.onPhotoSaved(source, other + file, {});
        }
        QCOMPARE(warnings, 2);
    }
    void handingOffClosesHereOnlyWhenTheOtherStationAnswers() {
        const auto freePort = [] {
            QTcpServer probe;
            probe.listen(QHostAddress::LocalHost, 0);
            return probe.serverPort();
        };
        AppController app(scripted(0), settings_.get());
        app.station()->setName("Puesto A");
        QVERIFY(app.newSession("Ana"));
        app.startCamera();
        QTRY_COMPARE(app.cameraState(), QString("connected"));
        const QString id = app.opened_->session.id;

        // Puesto B, con la misma clave, en el bucle local.
        QTemporaryDir dirB;
        QSettings settingsB(dirB.filePath("b.ini"), QSettings::IniFormat);
        StationController b(&settingsB);
        b.setName("Puesto B");
        b.setStore(SessionStore(dirB.filePath("sesiones")));
        QVERIFY(b.pasteKey(app.station()->studioKey()));
        const quint16 portA = freePort();
        const quint16 portB = freePort();
        app.station()->useLocalTest(portA, {portB});
        b.useLocalTest(portB, {portA});
        app.station()->setSharing(true);
        b.setSharing(true);
        const auto bOnline = [&app] {
            const QVariantList peers = app.station()->peers();
            return !peers.isEmpty() && peers.first().toMap().value("online").toBool();
        };
        QTRY_VERIFY_WITH_TIMEOUT(bOnline(), 10'000);
        const QString hostB = app.station()->peers().first().toMap().value("host").toString();
        QSignalSpy handed(app.station()->share(), &ShareController::handedOff);

        // B apagado: la sesión sigue abierta aquí y se avisa.
        b.setSharing(false);
        app.handOffSession(hostB);
        QVERIFY(handed.wait(15'000));
        QVERIFY(!handed.last().at(1).toString().isEmpty());
        QVERIFY(app.sessionOpen());
        QCOMPARE(app.cameraState(), QString("connected"));
        QVERIFY(!app.message().isEmpty());
        QVERIFY(b.handoff().isEmpty());

        // B en línea: se cierra aquí, se suelta la cámara y B la ofrece.
        b.setSharing(true);
        app.station()->refresh();
        QTRY_VERIFY_WITH_TIMEOUT(bOnline(), 10'000);
        app.handOffSession(hostB);
        QVERIFY(handed.wait(15'000));
        QCOMPARE(handed.last().at(1).toString(), QString());
        QTRY_VERIFY(!app.sessionOpen());
        QVERIFY(app.cameraState() != QString("connected"));
        QTRY_COMPARE_WITH_TIMEOUT(b.handoff().value("sessionId").toString(), id, 10'000);
        QTRY_COMPARE_WITH_TIMEOUT(b.handoff().value("from").toString(), QString("Puesto A"), 10'000);
        QTRY_COMPARE_WITH_TIMEOUT(b.handoff().value("name").toString(), QString("Ana"), 10'000);

        // «Abrir» en B trae la sesión y deja de ofrecerla.
        QSignalSpy copied(b.share(), &ShareController::finished);
        b.openHandoff();
        QVERIFY(copied.wait(10'000));
        QCOMPARE(copied.first().at(1).toString(), QString());
        QVERIFY(b.handoff().isEmpty());
    }
};

QTEST_MAIN(TstAppSession)
#include "tst_app_session.moc"

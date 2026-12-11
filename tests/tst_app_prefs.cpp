#include <QJSEngine>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>
#include <QtTest>

#include "AppFixture.h"
#include "app/Channel.h"
#include "app/SessionListModel.h"
#include "core/util/AtomicFile.h"

// Ajustes y perfiles: lo que se recuerda y lo que filtra.
class TstAppPrefs : public QObject, private AppFixture {
    Q_OBJECT

private slots:
    void init() {
        QVERIFY(dir_.isValid());
        resetSettings();
    }

    // QML entrega los arreglos de JavaScript como QJSValue: no deben perderse al guardar.
    void profileValueFromQmlKeepsThePackages() {
        // Arrange
        AppController app(scripted(0), settings_.get());
        QVERIFY(!app.newProfile("Estudio").isEmpty());
        QJSEngine js;
        const QJSValue packages = js.evaluate(
            "[{ name: 'Luz', included: 10, price: 0, extraBase: 0, tiers: [], sessionTypes: [] }]");
        QVERIFY(packages.isArray());

        // Act
        const bool saved = app.setProfileValue("packages", QVariant::fromValue(packages));

        // Assert
        QVERIFY(saved);
        const QVariantList list = app.deal()->catalog().value("packages").toList();
        QCOMPARE(list.size(), 1);
        QCOMPARE(list.at(0).toMap().value("name").toString(), QString("Luz"));
    }

    void settingsPersistAndPinning() {
        {
            AppController app(scripted(0), settings_.get());
            QSignalSpy changed(&app, &AppController::settingsChanged);
            app.setStudioTitle("  Estudio Norte ");
            app.setReduceMotion(true);
            QCOMPARE(changed.count(), 2);
            QVERIFY(app.newSession("Uno"));
            const QString folder = app.sessionFolder();
            app.closeSession();
            app.togglePinned(folder);
        }
        AppController again(scripted(0), settings_.get());
        QCOMPARE(again.studioTitle(), QString("Estudio Norte"));
        QVERIFY(again.reduceMotion());
        QTRY_COMPARE_WITH_TIMEOUT(again.sessions()->rowCount(), 1, 3000);
        QVERIFY(again.sessions()
                    ->data(again.sessions()->index(0), SessionListModel::PinnedRole)
                    .toBool());
        QVERIFY(!again.displayFont().isEmpty());
        QVERIFY(!again.uiFont().isEmpty());
    }

    void taildropRemembersAValidDeviceAndReportsMissingTool() {
        qputenv("TETHERSTUDIO_TAILSCALE", dir_.filePath("no-existe").toUtf8());
        AppController app(scripted(0), settings_.get());
        TaildropController* drop = app.taildrop();
        QVERIFY(!drop->setDevice("imac;reboot"));
        QVERIFY(drop->device().isEmpty());
        QVERIFY(drop->setDevice("imac-kevin"));
        QCOMPARE(settings_->value("export/taildropDevice").toString(), QString("imac-kevin"));
        settings_->setValue("export/taildropDevice", "mal nombre");  // ajuste dañado
        QVERIFY(drop->device().isEmpty());

        drop->setDevice("imac-kevin");
        drop->send("DSC1.ARW", "Boda");
        // En Windows el «no se pudo arrancar» llega dentro de send(): puede pasar
        // directo a «missing» sin verse «sending».
        QVERIFY(drop->state() == "sending" || drop->state() == "missing");
        QTRY_COMPARE_WITH_TIMEOUT(drop->state(), QString("missing"), 3000);
        drop->listDevices();
        QTRY_COMPARE_WITH_TIMEOUT(drop->state(), QString("missing"), 3000);
        qunsetenv("TETHERSTUDIO_TAILSCALE");
    }

    void galleryModuleIsRemembered() {
        {
            AppController app(scripted(0), settings_.get());
            QVERIFY(!app.photos()->selectionModule());  // la primera vez, «Sesión»
            app.photos()->setSelectionModule(true);
        }
        AppController again(scripted(0), settings_.get());
        QVERIFY(again.photos()->selectionModule());
    }

    void homeListsOnlyTheActiveProfileUnlessAskedForAll() {
        AppController app(scripted(0), settings_.get());
        const QString bodas = app.newProfile("Bodas");
        QVERIFY(app.newSession("De bodas"));
        const QString bodasFolder = app.sessionFolder();
        app.closeSession();
        app.newProfile("Retratos");
        QVERIFY(app.newSession("De retratos"));
        app.closeSession();

        // session.json sabe con qué perfil y en qué equipo se creó.
        QFile manifest(bodasFolder + "/session.json");
        QVERIFY(manifest.open(QIODevice::ReadOnly));
        const QJsonObject o = QJsonDocument::fromJson(manifest.readAll()).object();
        QCOMPARE(o.value("profileId").toString(), bodas);
        QCOMPARE(o.value("createdOn").toObject().value("stationId").toString(),
                 settings_->value("sync/stationId").toString());

        const auto onlyName = [&app] {
            return app.sessions()->rowCount() == 1
                       ? app.sessions()
                             ->data(app.sessions()->index(0), SessionListModel::NameRole)
                             .toString()
                       : QString();
        };
        QTRY_COMPARE_WITH_TIMEOUT(onlyName(), QString("De retratos"), 3000);
        app.selectProfile(bodas);
        QTRY_COMPARE_WITH_TIMEOUT(onlyName(), QString("De bodas"), 3000);
        QVERIFY(!app.showAllProfiles());
        app.setShowAllProfiles(true);
        QTRY_COMPARE_WITH_TIMEOUT(app.sessions()->rowCount(), 2, 3000);
        QVERIFY(settings_->value("sessions/showAllProfiles").toBool());  // es del equipo
        app.setShowAllProfiles(false);
        QTRY_COMPARE_WITH_TIMEOUT(onlyName(), QString("De bodas"), 3000);
    }

    void anOldSessionCanBeGivenAProfile() {
        AppController app(scripted(0), settings_.get());
        const QString bodas = app.newProfile("Bodas");
        const QString retratos = app.newProfile("Retratos");
        // Una sesión de una versión anterior: sin perfil.
        const QString folder = app.sessionsRoot() + "/2025-05-01 Antigua";
        QVERIFY(QDir().mkpath(folder + "/photos"));
        QVERIFY(AtomicFile::write(
                    folder + "/session.json",
                    R"({"name":"Antigua","createdAt":"2025-05-01T10:00:00Z","photos":[]})")
                    .has_value());
        app.refreshSessions();
        const auto profileOfOnly = [&app] {
            return app.sessions()->rowCount() == 1
                       ? app.sessions()
                             ->data(app.sessions()->index(0), SessionListModel::ProfileRole)
                             .toString()
                       : QStringLiteral("(%1 sesiones)").arg(app.sessions()->rowCount());
        };
        QTRY_COMPARE_WITH_TIMEOUT(profileOfOnly(), QString(), 3000);  // se ve con cualquier perfil

        QVERIFY(!app.assignProfile(folder, "no-existe"));
        QVERIFY(app.client()->enable("1234", "1234"));
        app.client()->lock();
        QVERIFY(!app.assignProfile(folder, bodas));  // con el candado puesto, nada
        QCOMPARE(app.client()->unlock("1234"), QString("ok"));

        QVERIFY(app.assignProfile(folder, bodas));
        // Activo «Retratos»: ya no se ve; con «Bodas», sí y con su perfil.
        QTRY_COMPARE_WITH_TIMEOUT(app.sessions()->rowCount(), 0, 3000);
        app.selectProfile(bodas);
        QTRY_COMPARE_WITH_TIMEOUT(profileOfOnly(), bodas, 3000);
        QVERIFY(!app.assignProfile(folder, retratos));  // ya tiene perfil
        QVERIFY(!app.message().isEmpty());
    }

    void defaultSessionsFolderFollowsTheChannel() {
        const QString name = TETHERSTUDIO_DEV ? QStringLiteral("Reveluz Capture Dev")
                                              : QStringLiteral("Reveluz Capture");
        const QString pictures = QStandardPaths::writableLocation(QStandardPaths::PicturesLocation);
        // Sin construir el controlador: no debe crear carpetas en las imágenes reales.
        QCOMPARE(AppController::defaultSessionsRoot(), pictures + QLatin1Char('/') + name);
        QCOMPARE(QString::fromLatin1(channel::kSessionsFolder), name);
    }

    void followLatestIsRemembered() {
        {
            AppController app(scripted(0), settings_.get());
            QVERIFY(app.followLatest());  // por defecto, activo
            app.setFollowLatest(false);
        }
        AppController again(scripted(0), settings_.get());
        QVERIFY(!again.followLatest());
    }

    void prefsKeepTheirTypeWithIniSettings() {
        QSettings ini(dir_.filePath("tipos.ini"), QSettings::IniFormat);
        AppController app(scripted(0), &ini);
        app.setPref("viewerFullscreen", false);
        app.setPref("thumbWidth", 300);
        ini.sync();
        QSettings reread(dir_.filePath("tipos.ini"), QSettings::IniFormat);
        AppController again(scripted(0), &reread);
        QCOMPARE(again.pref("viewerFullscreen", true).metaType().id(), int(QMetaType::Bool));
        QVERIFY(!again.pref("viewerFullscreen", true).toBool());  // «false» no es verdadero
        QCOMPARE(again.pref("thumbWidth", 250).toInt(), 300);
        QCOMPARE(again.fileUrl("/tmp/Boda 100% #1", "lista.txt").toLocalFile(),
                 QString("/tmp/Boda 100% #1/lista.txt"));
    }
};

QTEST_MAIN(TstAppPrefs)
#include "tst_app_prefs.moc"

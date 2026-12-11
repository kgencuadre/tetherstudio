#include <QtTest>

#include "app/Migration.h"
#include "core/session/SessionManifest.h"

using namespace tetherstudio;

class TstMigration : public QObject {
    Q_OBJECT

private slots:
    void copiesSettingsAndMovesTheDefaultFolder() {
        QTemporaryDir dir;
        const QString pictures = dir.filePath("Imagenes");
        QVERIFY(QDir().mkpath(pictures + "/TetherOpen/2026-11-28 lola/photos"));
        QSettings legacy(dir.filePath("old.ini"), QSettings::IniFormat);
        legacy.setValue("studio/title", "Estudio Norte");
        legacy.setValue("camera/source", "wifi:192.168.2.31");
        legacy.setValue("sessions/pinned", QStringList{pictures + "/TetherOpen/2026-11-28 lola"});
        QSettings current(dir.filePath("new.ini"), QSettings::IniFormat);

        const QString note = Migration::fromTetherOpen(legacy, current, pictures);
        QVERIFY(note.contains("ajustes copiados"));
        QVERIFY(note.contains("sesiones movidas"));
        QCOMPARE(current.value("studio/title").toString(), QString("Estudio Norte"));
        QCOMPARE(current.value("camera/source").toString(), QString("wifi:192.168.2.31"));
        QVERIFY(QFileInfo::exists(pictures + "/TetherStudio/2026-11-28 lola/photos"));
        QVERIFY(!QFileInfo::exists(pictures + "/TetherOpen"));
        QCOMPARE(current.value("sessions/pinned").toStringList(),
                 QStringList{pictures + "/TetherStudio/2026-11-28 lola"});

        // Una sola vez: la segunda no hace nada.
        QVERIFY(Migration::fromTetherOpen(legacy, current, pictures).isEmpty());
    }

    void keepsACustomFolderAndNeverOverwrites() {
        QTemporaryDir dir;
        const QString pictures = dir.filePath("Imagenes");
        QVERIFY(QDir().mkpath(pictures + "/TetherOpen"));
        QVERIFY(QDir().mkpath(pictures + "/TetherStudio/ya"));  // ya existe: no se toca
        QSettings legacy(dir.filePath("old.ini"), QSettings::IniFormat);
        QSettings current(dir.filePath("new.ini"), QSettings::IniFormat);
        current.setValue("sessions/root", dir.filePath("Disco externo/Sesiones"));
        Migration::fromTetherOpen(legacy, current, pictures);
        QCOMPARE(current.value("sessions/root").toString(), dir.filePath("Disco externo/Sesiones"));
        QVERIFY(QFileInfo::exists(pictures + "/TetherOpen"));
        QVERIFY(QFileInfo::exists(pictures + "/TetherStudio/ya"));
    }

    void renamesTheTetherStudioFolderToReveluzCapture() {
        QTemporaryDir dir;
        const QString pictures = dir.filePath("Imagenes");
        QVERIFY(QDir().mkpath(pictures + "/TetherStudio/2026-12-01 ana/photos"));
        QSettings current(dir.filePath("new.ini"), QSettings::IniFormat);
        current.setValue("sessions/root", pictures + "/TetherStudio");
        current.setValue("sessions/pinned", QStringList{pictures + "/TetherStudio/2026-12-01 ana"});

        QVERIFY(Migration::toReveluzCapture(current, pictures).contains("sesiones movidas"));
        QVERIFY(QFileInfo::exists(pictures + "/Reveluz Capture/2026-12-01 ana/photos"));
        QVERIFY(!QFileInfo::exists(pictures + "/TetherStudio"));
        QCOMPARE(current.value("sessions/root").toString(), pictures + "/Reveluz Capture");
        QCOMPARE(current.value("sessions/pinned").toStringList(),
                 QStringList{pictures + "/Reveluz Capture/2026-12-01 ana"});
        QVERIFY(Migration::toReveluzCapture(current, pictures).isEmpty());  // una sola vez
    }

    void reveluzMigrationKeepsCustomFoldersAndNeverOverwrites() {
        QTemporaryDir dir;
        const QString pictures = dir.filePath("Imagenes");
        QVERIFY(QDir().mkpath(pictures + "/TetherStudio/vieja"));
        QVERIFY(QDir().mkpath(pictures + "/Reveluz Capture/ya"));  // ya existe: no se toca
        QSettings current(dir.filePath("a.ini"), QSettings::IniFormat);
        Migration::toReveluzCapture(current, pictures);
        QVERIFY(QFileInfo::exists(pictures + "/TetherStudio/vieja"));
        QVERIFY(QFileInfo::exists(pictures + "/Reveluz Capture/ya"));

        QVERIFY(QDir().mkpath(pictures + "/Otra"));
        QSettings custom(dir.filePath("b.ini"), QSettings::IniFormat);
        custom.setValue("sessions/root", dir.filePath("Disco externo/Sesiones"));
        QDir(pictures + "/Reveluz Capture").removeRecursively();
        Migration::toReveluzCapture(custom, pictures);
        QCOMPARE(custom.value("sessions/root").toString(), dir.filePath("Disco externo/Sesiones"));
        QVERIFY(QFileInfo::exists(pictures + "/TetherStudio/vieja"));
    }

    void oldSessionsStillOpen() {
        const auto s = SessionManifest::fromJson(
            R"({"format":"tetheropen.session","version":1,"id":"x","name":"Vieja","photos":[{"file":"A.JPG"}]})");
        QVERIFY2(s, qPrintable(s ? QString() : s.error()));
        QCOMPARE(s->photos().size(), 1);
        // Al guardarla pasa al esquema común con Windows.
        QVERIFY(SessionManifest::toJson(*s).contains("\"schemaVersion\": 2"));
    }
};

QTEST_GUILESS_MAIN(TstMigration)
#include "tst_migration.moc"

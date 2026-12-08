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

#include <QBuffer>
#include <QImage>
#include <QUuid>
#include <QtTest>

#include "app/ProfileFile.h"
#include "app/StudioProfiles.h"

using namespace tetherstudio;

// Archivo .tetherprofile (informe de Windows, J): el perfil completo con la
// imagen de marca en base64; nunca el PIN ni rutas del equipo.
class TstProfileFile : public QObject {
    Q_OBJECT
    QTemporaryDir dir_;

    QString brandPng() {
        QImage img(40, 20, QImage::Format_ARGB32);
        img.fill(Qt::red);
        const QString path = dir_.filePath("marca.png");
        img.save(path);
        return path;
    }

private slots:
    void exportsWithoutPinOrPaths() {
        StudioProfile p;
        p.id = "abc";
        p.name = "Kg.Encuadre";
        p.brandImagePath = brandPng();
        p.pinSalt = "00ff";
        p.pinHash = QString(64, QLatin1Char('a'));
        p.clientMode = true;
        business::Package pack;
        pack.name = "Estándar";
        p.packages = {pack};
        const QByteArray file = ProfileFile::write(p);
        QVERIFY(!file.contains("pinHash"));
        QVERIFY(!file.contains("pinSalt"));
        QVERIFY(!file.contains(dir_.path().toUtf8()));  // sin rutas del equipo
        QVERIFY(file.contains("\"format\": \"tetherstudio-profile\""));
        QVERIFY(file.contains("brandImage"));
    }

    void importWithoutIdCreatesANewProfileWithClientModeOff() {
        QSettings s(dir_.filePath("i.ini"), QSettings::IniFormat);
        StudioProfiles profiles(&s);
        profiles.create("Kg.Encuadre");
        const QString firstId = profiles.activeId();

        StudioProfile p;
        p.name = "Kg.Encuadre";
        p.brandImagePath = brandPng();
        p.accentHex = 0xC27A4A;
        p.clientMode = true;
        auto imported =
            ProfileFile::import(ProfileFile::write(p), &profiles, dir_.filePath("marcas"));
        QVERIFY2(imported, qPrintable(imported ? QString() : imported.error()));
        QCOMPARE(profiles.all().size(), 2);
        QVERIFY(profiles.activeId() != firstId);
        const StudioProfile active = *profiles.active();
        QCOMPARE(active.name, QString("Kg.Encuadre (2)"));  // nunca pisa uno existente
        QCOMPARE(active.accentHex, QRgb(0xC27A4A));
        QVERIFY(!active.clientMode);
        QVERIFY(active.pinHash.isEmpty());
        QVERIFY(QFileInfo(active.brandImagePath).isFile());
        QVERIFY(active.brandImagePath.startsWith(dir_.filePath("marcas")));
    }

    void sameProfileFromAnotherStationIsUpdatedNotDuplicated() {
        // Puesto 1 exporta su perfil; puesto 2 ya lo tenía: se actualiza con el mismo id.
        QSettings s(dir_.filePath("u.ini"), QSettings::IniFormat);
        StudioProfiles profiles(&s);
        const QString id = profiles.create("Kg.Encuadre");
        QVERIFY(profiles.update("pinSalt", "00ff"));
        QVERIFY(profiles.update("pinHash", QString(64, QLatin1Char('a'))));
        QVERIFY(profiles.update("clientMode", true));

        StudioProfile fromOther = *profiles.active();
        fromOther.accentHex = 0xC27A4A;
        fromOther.name = "Kg.Encuadre Estudio";
        auto imported =
            ProfileFile::import(ProfileFile::write(fromOther), &profiles, dir_.filePath("marcas"));
        QVERIFY2(imported, qPrintable(imported ? QString() : imported.error()));
        QCOMPARE(*imported, id);
        QCOMPARE(profiles.all().size(), 1);
        const StudioProfile p = *profiles.active();
        QCOMPARE(p.id, id);
        QCOMPARE(p.accentHex, QRgb(0xC27A4A));
        QCOMPARE(p.name, QString("Kg.Encuadre Estudio"));
        // El PIN y el modo cliente son de este equipo: no cambian.
        QVERIFY(p.clientMode);
        QCOMPARE(p.pinSalt, QString("00ff"));
    }

    void updatingAProfileNeverDeletesALogoOutsideTheBrandFolder() {
        // El logo lo eligió el usuario de su carpeta: al actualizar el perfil sin imagen, sigue
        // ahí.
        QSettings s(dir_.filePath("l.ini"), QSettings::IniFormat);
        StudioProfiles profiles(&s);
        profiles.create("Kg.Encuadre");
        const QString logo = brandPng();
        QVERIFY(profiles.update("brandImagePath", logo));
        StudioProfile fromOther = *profiles.active();
        fromOther.brandImagePath.clear();
        QVERIFY(ProfileFile::import(ProfileFile::write(fromOther), &profiles,
                                    dir_.filePath("no-existe")));
        QVERIFY(QFileInfo::exists(logo));
    }

    void newProfileFromAnotherStationKeepsItsId() {
        QSettings s(dir_.filePath("n.ini"), QSettings::IniFormat);
        StudioProfiles profiles(&s);
        StudioProfile p;
        p.id = "7d1f0c2a-1111-4222-8333-444455556666";
        p.name = "Bodas";
        auto imported =
            ProfileFile::import(ProfileFile::write(p), &profiles, dir_.filePath("marcas"));
        QVERIFY(imported);
        QCOMPARE(*imported, p.id);  // así las sesiones de los dos puestos casan
        // Un id que no es un UUID no se usa: perfil nuevo con id propio.
        StudioProfile bad;
        bad.id = "../../etc";
        bad.name = "Raro";
        auto other =
            ProfileFile::import(ProfileFile::write(bad), &profiles, dir_.filePath("marcas"));
        QVERIFY(other);
        QVERIFY(*other != bad.id);
        QVERIFY(!QUuid::fromString(*other).isNull());
    }

    void rejectsBadFiles() {
        QSettings s(dir_.filePath("r.ini"), QSettings::IniFormat);
        StudioProfiles profiles(&s);
        const QString brands = dir_.filePath("m2");
        QVERIFY(!ProfileFile::import("no es json", &profiles, brands));
        QVERIFY(!ProfileFile::import(R"({"format":"otra-cosa","version":1,"profile":{}})",
                                     &profiles, brands));
        QVERIFY(!ProfileFile::import(
            R"({"format":"tetherstudio-profile","version":99,"profile":{}})", &profiles, brands));
        // Una imagen que no es imagen se descarta, pero el perfil entra.
        const QByteArray fakeImage =
            R"({"format":"tetherstudio-profile","version":1,"profile":{"name":"A\u0007B","titleSize":9999},)"
            R"("brandImage":{"type":"png","data":"bm8gZXMgdW5hIGltYWdlbg=="}})";
        auto r = ProfileFile::import(fakeImage, &profiles, brands);
        QVERIFY(r);
        QCOMPARE(profiles.active()->name, QString("AB"));
        QCOMPARE(profiles.active()->titleSize, StudioProfiles::kMaxTitle);
        QVERIFY(profiles.active()->brandImagePath.isEmpty());
        // Demasiado grande.
        QVERIFY(
            !ProfileFile::import(QByteArray(ProfileFile::kMaxBytes + 1, ' '), &profiles, brands));
    }
};

QTEST_MAIN(TstProfileFile)
#include "tst_profile_file.moc"

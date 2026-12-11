#include <QtTest>

#include "app/AppController.h"
#include "app/AppIcons.h"
#include "app/StudioProfiles.h"
#include "core/camera/MockBackend.h"

using namespace tetherstudio;

class TstStudioProfiles : public QObject {
    Q_OBJECT
    QTemporaryDir dir_;

private slots:
    void createSelectUpdateRemove() {
        QSettings s(dir_.filePath("p1.ini"), QSettings::IniFormat);
        StudioProfiles profiles(&s);
        QVERIFY(profiles.all().isEmpty());
        QVERIFY(!profiles.active());

        const QString id = profiles.create("Kg.Encuadre");
        QCOMPARE(profiles.activeId(), id);
        QVERIFY(profiles.update("accentHex", int(0xC27A4A)));   // cobre
        QVERIFY(!profiles.update("accentHex", int(0x123456)));  // fuera de la paleta
        QVERIFY(profiles.update("titleSize", 500));             // se acota
        QCOMPARE(profiles.active()->titleSize, StudioProfiles::kMaxTitle);
        QVERIFY(profiles.update("titleFont", "sans"));
        QVERIFY(profiles.update("titleFont", "comic"));  // desconocida → serif
        QCOMPARE(profiles.active()->titleFont, QString("serif"));
        QVERIFY(profiles.update("appIcon", 7));
        QVERIFY(!profiles.update("id", "otro"));
        QVERIFY(!profiles.update("noExiste", 1));
        QVERIFY(!profiles.update("brandImagePath", dir_.filePath("no-existe.png")));

        // Se guarda y se relee igual.
        StudioProfiles again(&s);
        QCOMPARE(again.active()->accentHex, QRgb(0xC27A4A));
        QCOMPARE(again.active()->appIcon, 7);

        QVERIFY(profiles.setActive({}));  // «Sin perfil»
        QVERIFY(!profiles.active());
        QVERIFY(!profiles.update("titleSize", 60));
        QVERIFY(!profiles.setActive("inventado"));
        QVERIFY(profiles.remove(id));
        QVERIFY(profiles.all().isEmpty());
    }

    void businessDefaultsAndValidation() {
        QSettings s(dir_.filePath("p-negocio.ini"), QSettings::IniFormat);
        StudioProfiles profiles(&s);
        profiles.create("Estudio");
        const StudioProfile p = *profiles.active();
        QCOMPARE(p.currency, business::Currency::CLP);
        QCOMPARE(p.advances, (QVector<qint64>{10'000, 20'000, 30'000, 40'000, 50'000}));
        QCOMPARE(p.sessionTypes,
                 (QStringList{"Cumpleaños", "Navidad", "Book", "Familia", "Embarazo"}));
        QVERIFY(p.showPrices);
        QVERIFY(!p.makeupEnabled);

        QVERIFY(profiles.update("currency", "USD"));
        QVERIFY(!profiles.update("currency", "BTC"));
        QCOMPARE(profiles.active()->currency, business::Currency::USD);

        const QVariantMap pack{
            {"name", "Estándar"},
            {"included", 5},
            {"price", 50000},
            {"extraPrice", 3000},
            {"tiers", QVariantList{QVariantMap{{"fromExtra", 10}, {"unitPrice", 2500}}}},
            {"sessionTypes", QStringList{"Book"}}};
        QVERIFY(profiles.update("packages", QVariantList{pack}));
        QCOMPARE(profiles.active()->packages.size(), 1);
        QVERIFY(!profiles.active()->packages.first().id.isEmpty());  // id estable
        QCOMPARE(profiles.active()->packages.first().tiers.first().unitPrice,
                 std::optional<qint64>(2500));
        QVERIFY(profiles.update("advances", QVariantList{5000, -3, 7000}));  // negativos fuera
        QCOMPARE(profiles.active()->advances, (QVector<qint64>{5000, 7000}));
        QVERIFY(profiles.update("sessionTypes", QStringList{"Book", "", "Boda"}));
        QCOMPARE(profiles.active()->sessionTypes, (QStringList{"Book", "Boda"}));
        QVERIFY(profiles.update("makeupPrice", 15000));
        QCOMPARE(profiles.active()->mosaicPlacement, QString("auto"));
        QCOMPARE(profiles.active()->mosaicPercent, 35);
        QVERIFY(profiles.update("mosaicPlacement", "top"));
        QVERIFY(profiles.update("mosaicPlacement", "diagonal"));  // desconocida → auto
        QCOMPARE(profiles.active()->mosaicPlacement, QString("auto"));
        QVERIFY(profiles.update("mosaicPercent", 80));  // se acota a 50
        QCOMPARE(profiles.active()->mosaicPercent, 50);
        QVERIFY(profiles.update("showPrices", false));

        // Sobrevive a guardar y leer.
        StudioProfiles again(&s);
        QCOMPARE(again.active()->packages.first().name, QString("Estándar"));
        QCOMPARE(again.active()->makeupPrice, 15000);
        QVERIFY(!again.active()->showPrices);
    }

    void damagedSettingsAreIgnored() {
        QSettings s(dir_.filePath("p2.ini"), QSettings::IniFormat);
        s.setValue("studio/profiles", "esto no es JSON");
        StudioProfiles profiles(&s);
        QVERIFY(profiles.all().isEmpty());
        s.setValue("studio/profiles",
                   R"([{"id":"a","name":"X","accentHex":16711680,"appIcon":99}, 5])");
        QCOMPARE(profiles.all().size(), 1);
        QCOMPARE(profiles.all().first().accentHex, QRgb(0xC9A24B));  // rojo no vale: oro
        QCOMPARE(profiles.all().first().appIcon, 10);
    }

    void controllerUsesTheActiveProfile() {
        QSettings s(dir_.filePath("p3.ini"), QSettings::IniFormat);
        AppController app([](const QString&) { return std::make_unique<MockBackend>(); }, &s);
        QCOMPARE(app.studioTitle(), QString("Reveluz Capture by Kg.Encuadre"));  // sin perfil
        QCOMPARE(app.accentColor(), QColor(0xC9A24B));
        QVERIFY(!app.newProfile("Estudio Norte").isEmpty());
        QCOMPARE(app.studioTitle(), QString("Estudio Norte"));
        QVERIFY(app.setProfileValue("accentHex", int(0x6B93C4)));
        QCOMPARE(app.accentColor(), QColor(0x6B93C4));
        app.setStudioTitle("Estudio Sur");  // con perfil, renombra el perfil
        QCOMPARE(app.profiles().first().toMap().value("name").toString(), QString("Estudio Sur"));
        app.setRotateMosaic(false);
        QVERIFY(!app.rotateMosaic());
        app.selectProfile({});
        QVERIFY(app.rotateMosaic());  // sin perfil, el valor del equipo
        QCOMPARE(app.accentColor(), QColor(0xC9A24B));
        QCOMPARE(app.accentPalette().size(), 5);
    }

    void tenDistinctIcons() {
        QSet<QByteArray> seen;
        for (int i = 1; i <= AppIcons::kCount; ++i) {
            const QImage img = AppIcons::draw(i, 64);
            QCOMPARE(img.size(), QSize(64, 64));
            seen.insert(
                QByteArray(reinterpret_cast<const char*>(img.constBits()), img.sizeInBytes()));
        }
        QCOMPARE(seen.size(), AppIcons::kCount);
    }
};

QTEST_MAIN(TstStudioProfiles)
#include "tst_studio_profiles.moc"

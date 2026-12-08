#include <QtTest>
#include <memory>

#include "app/MosaicPlan.h"
#include "app/MosaicSettings.h"
#include "app/PhotoModel.h"

using namespace tetherstudio;

namespace {

QStringList files(const QString& prefix, int count) {
    QStringList out;
    for (int i = 0; i < count; ++i) out << QStringLiteral("/%1/%2.JPG").arg(prefix).arg(i);
    return out;
}

SessionSummary session(const QString& name, int starred, int picked, int sample = 0) {
    SessionSummary s;
    s.name = name;
    s.photoCount = starred + picked + sample;
    s.starredFiles = files(name + "-e", starred);
    s.unratedPickedFiles = files(name + "-s", picked);
    s.sampleFiles = files(name + "-m", sample);
    return s;
}

/// «nombre:clase:fotos» de cada turno, en orden.
QStringList summary(const QVariantList& slides) {
    QStringList out;
    for (const QVariant& v : slides) {
        const QVariantMap m = v.toMap();
        out << QStringLiteral("%1:%2:%3")
                   .arg(m.value("name").toString(), m.value("kind").toString())
                   .arg(m.value("sources").toStringList().size());
    }
    return out;
}

}  // namespace

// Qué enseña el mosaico de Inicio, en qué orden y con qué aspecto.
class TstMosaic : public QObject {
    Q_OBJECT

private slots:
    void starredGoFirstThenPickedWithoutStars() {
        const auto slides = mosaic::plan({session("Ana", 0, 2), session("Boda", 3, 1)});
        QCOMPARE(summary(slides), (QStringList{"Boda:stars:3", "Ana:picked:2", "Boda:picked:1"}));
    }

    // Cada turno cambia de sesión mientras quede otra por enseñar.
    void sessionsTakeTurnsAndEveryStarredPhotoIsShown() {
        const auto slides = mosaic::plan({session("Ana", 14, 0), session("Boda", 7, 6)});
        QCOMPARE(summary(slides), (QStringList{"Ana:stars:6", "Boda:stars:6", "Ana:stars:6",
                                               "Boda:stars:1", "Ana:stars:2", "Boda:picked:6"}));
        QCOMPARE(slides.at(2).toMap().value("sources").toStringList().first(),
                 PhotoModel::sourceFor("/Ana-e/6.JPG"));
    }

    void withoutStarsOrPicksShowsRecentSessions() {
        QVector<SessionSummary> all;
        for (int i = 0; i < 12; ++i) all << session(QStringLiteral("S%1").arg(i), 0, 0, 4);
        const auto slides = mosaic::plan(all);
        QCOMPARE(slides.size(), mosaic::kRecentSessions);
        QCOMPARE(summary(slides).first(), QString("S0:recent:4"));
    }

    // A pantalla completa caben más: cada turno lleva hasta kWallTiles fotos.
    void wallTakesMorePhotosPerTurn() {
        const auto slides = mosaic::plan({session("Ana", 50, 0), session("Boda", 3, 0)},
                                         mosaic::kWallTiles);
        QCOMPARE(summary(slides), (QStringList{"Ana:stars:36", "Boda:stars:3", "Ana:stars:14"}));
    }

    // Sin marcas, el turno normal reparte sus 6 fotos por toda la muestra.
    void recentTurnSpreadsOverTheSample() {
        const auto slides = mosaic::plan({session("Ana", 0, 0, 36)});
        const QStringList sources = slides.first().toMap().value("sources").toStringList();
        QCOMPARE(sources.size(), int(mosaic::kTiles));
        QCOMPARE(sources.at(1), PhotoModel::sourceFor("/Ana-m/6.JPG"));
        const auto wall = mosaic::plan({session("Ana", 0, 0, 36)}, mosaic::kWallTiles);
        QCOMPARE(summary(wall), QStringList{"Ana:recent:36"});
    }

    void marksHideTheUnmarkedSessions() {
        const auto slides = mosaic::plan({session("Ana", 0, 0, 6), session("Boda", 1, 0, 6)});
        QCOMPARE(summary(slides), QStringList{"Boda:stars:1"});
    }

    void damagedAndEmptySessionsAreSkipped() {
        auto broken = session("Rota", 3, 0);
        broken.error = "dañada";
        QVERIFY(mosaic::plan({broken, session("Vacía", 0, 0)}).isEmpty());
        QVERIFY(mosaic::plan({}).isEmpty());
    }

    void settingsHaveDefaultsAndAreRemembered() {
        QTemporaryDir dir;
        QSettings s(dir.filePath("m.ini"), QSettings::IniFormat);
        MosaicSettings look(&s);
        QVERIFY(look.motion());
        QCOMPARE(look.style(), QString("mixed"));
        QCOMPARE(look.gap(), 8);
        QCOMPARE(look.margin(), 32);
        QCOMPARE(look.rounding(), 4);
        QSignalSpy changed(&look, &MosaicSettings::changed);
        look.setMotion(false);
        look.setStyle("flip");
        look.setGap(20);
        look.setGap(20);  // sin cambio: no avisa
        QCOMPARE(changed.count(), 3);
        MosaicSettings again(&s);
        QVERIFY(!again.motion());
        QCOMPARE(again.style(), QString("flip"));
        QCOMPARE(again.gap(), 20);
    }

    void settingsRejectValuesOutOfRange() {
        QTemporaryDir dir;
        QSettings s(dir.filePath("m.ini"), QSettings::IniFormat);
        MosaicSettings look(&s);
        look.setGap(900);
        QCOMPARE(look.gap(), MosaicSettings::kMaxGap);
        look.setMargin(-5);
        QCOMPARE(look.margin(), 0);
        look.setRounding(101);
        QCOMPARE(look.rounding(), MosaicSettings::kMaxRounding);
        look.setStyle("explotar");
        QCOMPARE(look.style(), QString("mixed"));
        s.setValue("ui/mosaicStyle", "roto");  // ajuste dañado
        s.setValue("ui/mosaicGap", "mucho");
        QCOMPARE(look.style(), QString("mixed"));
        QCOMPARE(look.gap(), 8);
    }

    void presetsSetSpacingAndCornersTogether() {
        QTemporaryDir dir;
        QSettings s(dir.filePath("m.ini"), QSettings::IniFormat);
        MosaicSettings look(&s);
        QCOMPARE(look.preset(), QString("classic"));
        for (const QString& id : {"joined", "open", "round", "classic"}) {
            look.applyPreset(id);
            QCOMPARE(look.preset(), id);
        }
        look.applyPreset("joined");
        QCOMPARE(look.gap(), 0);
        QCOMPARE(look.rounding(), 0);
        look.setGap(3);
        QVERIFY(look.preset().isEmpty());  // a medida
        look.applyPreset("nada");
        QCOMPARE(look.gap(), 3);
    }
};

QTEST_MAIN(TstMosaic)
#include "tst_mosaic.moc"

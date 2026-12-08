#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQmlExtensionPlugin>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QStyleHints>
#include <QTcpServer>
#include <QWheelEvent>
#include <QtTest>
#include <memory>

#include "app/AppController.h"
#include "app/AppIcons.h"
#include "app/DealController.h"
#include "app/MosaicSettings.h"
#include "app/PhotoImageProvider.h"
#include "app/PhotoModel.h"
#include "app/SessionListModel.h"
#include "app/StationController.h"
#include "core/camera/MockBackend.h"
#include "core/session/SessionStore.h"

Q_IMPORT_QML_PLUGIN(TetherStudioPlugin)

using namespace tetherstudio;

namespace {

QList<QQuickItem*> itemsUnder(QQuickItem* root) {
    QList<QQuickItem*> all;
    for (QQuickItem* child : root->childItems()) all << child << itemsUnder(child);
    return all;
}

QQuickItem* visibleWithText(QQuickItem* root, const QString& text) {
    for (QQuickItem* item : itemsUnder(root))
        if (item->isVisible() && item->inherits("QQuickAbstractButton") &&
            item->property("text").toString() == text)
            return item;
    return nullptr;
}

QList<QQuickItem*> tiles(QQuickItem* mosaic) {
    QList<QQuickItem*> out;
    for (QQuickItem* i : itemsUnder(mosaic))
        if (i->objectName() == "mosaicTile") out << i;
    std::sort(out.begin(), out.end(), [](QQuickItem* a, QQuickItem* b) {
        return a->property("index").toInt() < b->property("index").toInt();
    });
    return out;
}

/// Lo que se pulsa, se escribe o se arrastra.
bool isControl(QQuickItem* i) {
    for (const char* type : {"QQuickAbstractButton", "QQuickTextInput", "QQuickTextEdit",
                             "QQuickSlider", "QQuickComboBox", "QQuickSpinBox"})
        if (i->inherits(type)) return true;
    return QByteArray(i->metaObject()->className()).startsWith("KeyTap");
}

bool isInside(QQuickItem* item, QQuickItem* parent) {
    for (; item; item = item->parentItem())
        if (item == parent) return true;
    return false;
}

QString describe(QQuickItem* i) {
    return QString("%1 «%2» %3")
        .arg(i->metaObject()->className(), i->property("text").toString(), i->objectName());
}

QPoint centre(QQuickItem* i) { return i->mapToScene({i->width() / 2, i->height() / 2}).toPoint(); }

/// La interfaz entera sin pantalla, con teclas y clics de verdad.
struct Ui {
    QTemporaryDir dir;
    std::unique_ptr<QSettings> settings;
    std::unique_ptr<AppController> app;
    std::unique_ptr<QQmlApplicationEngine> engine;
    QQuickWindow* window = nullptr;
    QStringList warnings;

    Ui() {
        QQuickStyle::setStyle("Basic");
        settings = std::make_unique<QSettings>(dir.filePath("s.ini"), QSettings::IniFormat);
        settings->setValue("sessions/root", dir.filePath("sesiones"));
        app = std::make_unique<AppController>(
            [](const QString&) {
                auto mock = std::make_unique<MockBackend>();
                mock->script(
                    {MockBackend::Step::photo("A.JPG"), MockBackend::Step::photo("B.JPG")});
                return mock;
            },
            settings.get());
    }

    void sessionWithPhotos() {
        QVERIFY(app->newSession("Prueba"));
        QSignalSpy arrived(app.get(), &AppController::photoArrived);
        app->startCamera();
        QTRY_COMPARE_WITH_TIMEOUT(arrived.count(), 2, 5000);
    }

    /// Sesión ya hecha, con dos fotos y las marcas dadas, en la carpeta «viejas».
    void markedSession(const QString& name, const char* marks) {
        const QString folder = dir.filePath("viejas/2025-05-01 " + name);
        QVERIFY(QDir().mkpath(folder));
        QImage photo(60, 40, QImage::Format_RGB32);
        photo.fill(Qt::red);
        QVERIFY(photo.save(folder + "/A.JPG"));
        QVERIFY(photo.save(folder + "/B.JPG"));
        QFile manifest(folder + "/session.json");
        QVERIFY(manifest.open(QIODevice::WriteOnly));
        manifest.write(QStringLiteral(R"({"name":"%1","createdAt":"2025-05-01T10:00:00Z",
                                          "photos":["A.JPG","B.JPG"],%2})")
                           .arg(name, QString::fromUtf8(marks))
                           .toUtf8());
    }

    void load(const QString& page = {}) {
        engine = std::make_unique<QQmlApplicationEngine>();
        QObject::connect(engine.get(), &QQmlEngine::warnings, engine.get(),
                         [this](const QList<QQmlError>& list) {
                             for (const auto& w : list) warnings << w.toString();
                         });
        engine->addImageProvider("photo", new PhotoImageProvider);
        engine->addImageProvider("appicon", new tetherstudio::AppIcons::Provider);
        engine->rootContext()->setContextProperty("App", app.get());
        engine->rootContext()->setContextProperty("startPage", page);
        engine->rootContext()->setContextProperty("benchMode", false);
        engine->loadFromModule("TetherStudio", "Main");
        QCOMPARE(engine->rootObjects().size(), 1);
        window = qobject_cast<QQuickWindow*>(engine->rootObjects().first());
        QVERIFY(window);
        window->requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(window));
        QTest::qWait(600);
    }

    QQuickItem* item(const char* name) const { return window->findChild<QQuickItem*>(name); }
    void key(Qt::Key k, Qt::KeyboardModifiers m = Qt::NoModifier) {
        QTest::keyClick(window, k, m);
        QTest::qWait(80);
    }
    QQuickItem* focused() const { return window->activeFocusItem(); }
    /// Recorre con Tab y devuelve los controles de `root` a los que no se llega.
    /// `outside` recoge los focos que se escapan de `root`.
    QStringList unreachableByTab(QQuickItem* root, QStringList* outside = nullptr) {
        QList<QQuickItem*> controls;
        for (QQuickItem* i : itemsUnder(root))
            if (i->isVisible() && i->isEnabled() && i->width() > 0 && isControl(i)) controls << i;
        QList<QQuickItem*> seen;
        for (int n = 0; n < 160; ++n) {
            QTest::keyClick(window, Qt::Key_Tab);
            QCoreApplication::processEvents();
            QQuickItem* f = focused();
            if (!f) continue;
            seen << f;
            if (outside && !isInside(f, root)) *outside << describe(f);
        }
        QStringList missing;
        for (QQuickItem* c : std::as_const(controls)) {
            const bool hit = std::any_of(seen.cbegin(), seen.cend(),
                                         [c](QQuickItem* f) { return isInside(f, c); });
            if (!hit) missing << describe(c);
        }
        return missing;
    }
    void click(QQuickItem* i) {
        QTest::mouseClick(window, Qt::LeftButton, {}, centre(i));
        QTest::qWait(250);
    }
};

}  // namespace

// Lo que el dueño usa a mano: Ajustes, visor, exportar y todo sin ratón.
class TstQmlUsage : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() {
        // Como la app (y como Windows): Tab pasa por todos los controles.
        QGuiApplication::styleHints()->setTabFocusBehavior(Qt::TabFocusAllControls);
    }

    void addsAPackageEvenWithoutAProfile_data() {
        QTest::addColumn<bool>("withProfile");
        QTest::newRow("con perfil") << true;
        QTest::newRow("sin perfil") << false;
    }
    void addsAPackageEvenWithoutAProfile() {
        QFETCH(bool, withProfile);
        Ui ui;
        if (withProfile) ui.app->newProfile("Estudio");
        ui.load("settings-packages");
        auto* add = visibleWithText(ui.window->contentItem(), "+ Añadir paquete");
        QVERIFY(add);
        ui.click(add);
        QCOMPARE(ui.app->deal()->catalog().value("packages").toList().size(), 1);
        QVERIFY(!ui.app->activeProfileId().isEmpty());
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join('\n')));
    }

    void viewerClosesWithEscapeAndSpaceInSessionModule_data() {
        QTest::addColumn<QString>("how");
        QTest::addColumn<int>("key");
        for (const char* how : {"espacio", "doble clic", "tras borrar y cancelar", "tras exportar",
                                "tras tab", "pantalla completa", "primera foto"})
            for (const auto& [name, k] :
                 {std::pair{"Esc", Qt::Key_Escape}, std::pair{"Espacio", Qt::Key_Space}})
                QTest::addRow("%s · %s", how, name) << QString(how) << int(k);
    }
    void viewerClosesWithEscapeAndSpaceInSessionModule() {
        QFETCH(QString, how);
        QFETCH(int, key);
        Ui ui;
        const bool first = how == "primera foto";
        if (!first) ui.sessionWithPhotos();
        ui.app->photos()->setSelectionModule(false);
        ui.load();
        if (first) ui.sessionWithPhotos();  // llega con la interfaz ya puesta
        auto* viewer = ui.item("viewer");
        QVERIFY(viewer);
        if (how == "doble clic") {
            auto* grid = ui.item("galleryGrid");
            const QPoint cell = grid->mapToScene({120, 90}).toPoint();
            QTest::mouseDClick(ui.window, Qt::LeftButton, {}, cell);
        } else if (!first) {
            ui.key(Qt::Key_Space);
        }
        QTRY_VERIFY(viewer->isVisible());
        QTest::qWait(300);
        if (how == "tras borrar y cancelar") {
            ui.key(Qt::Key_Delete);
            QTest::qWait(300);
            ui.key(Qt::Key_Escape);  // cierra solo la pregunta
            QTest::qWait(300);
            QVERIFY(viewer->isVisible());
        } else if (how == "tras exportar") {
            ui.key(Qt::Key_E, Qt::ControlModifier);
            QTest::qWait(400);
            ui.key(Qt::Key_Escape);
            QTest::qWait(400);
            QVERIFY(viewer->isVisible());
        } else if (how == "tras tab") {
            ui.key(Qt::Key_Tab);
            ui.key(Qt::Key_Tab);
        } else if (how == "pantalla completa") {
            ui.key(Qt::Key_F);
            QTest::qWait(500);
        }
        ui.key(Qt::Key(key));
        QTRY_VERIFY2(!viewer->isVisible(), "el visor no se cerró");
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join('\n')));
    }
    void editingAPackageKeepsTheKeyboardWhereItWas() {
        Ui ui;
        ui.load("settings-packages");
        auto* add = visibleWithText(ui.window->contentItem(), "+ Añadir paquete");
        QVERIFY(add);
        add->forceActiveFocus(Qt::TabFocusReason);
        ui.key(Qt::Key_Return);  // sin ratón
        // El paquete nuevo recibe el teclado: se escribe su nombre directamente.
        QTRY_VERIFY(ui.focused() && ui.focused()->objectName() == "packageName");
        QTest::keyClick(ui.window, Qt::Key_A, Qt::ControlModifier);
        for (const Qt::Key k : {Qt::Key_L, Qt::Key_U, Qt::Key_Z}) QTest::keyClick(ui.window, k);
        ui.key(Qt::Key_Tab);  // guarda y pasa al campo siguiente
        QTest::qWait(300);
        const auto packages = ui.app->deal()->catalog().value("packages").toList();
        QCOMPARE(packages.at(0).toMap().value("name").toString(), QString("luz"));
        QVERIFY2(
            ui.focused() && ui.focused()->objectName() != "packageName" && isControl(ui.focused()),
            "el foco se perdió al guardar");
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join('\n')));
    }

    void showsThePhotosOfOldSessionsOnHome() {
        Ui ui;
        const QString folder = ui.dir.filePath("TetherSession/Boda");
        QVERIFY(QDir().mkpath(folder));
        QImage photo(60, 40, QImage::Format_RGB32);
        photo.fill(Qt::red);
        QVERIFY(photo.save(folder + "/A.JPG"));
        QFile manifest(folder + "/session.json");
        QVERIFY(manifest.open(QIODevice::WriteOnly));
        manifest.write(R"({"name":"Boda","createdAt":"2025-05-01T10:00:00Z",
                           "photos":["A.JPG"],"selected":["A.JPG"]})");
        manifest.close();
        // Con un perfil activo, que antes la escondía.
        ui.app->newProfile("Estudio");
        ui.app->setOlderSessionRoots({ui.dir.filePath("TetherSession")});
        QTRY_COMPARE(ui.app->sessions()->rowCount(), 1);
        ui.load();
        const auto loadedImages = [&ui] {
            int n = 0;
            for (QQuickItem* i : itemsUnder(ui.window->contentItem()))
                if (i->isVisible() && i->inherits("QQuickImage") &&
                    i->property("status").toInt() == 1 &&
                    i->property("source").toUrl().scheme() == "image")
                    ++n;
            return n;
        };
        QTRY_VERIFY(loadedImages() >= 2);  // la elegida en el mosaico y en la tarjeta
        // Al abrirla se ven y lo que se marca queda en su session.json.
        QVERIFY(ui.app->openSession(folder));
        ui.app->photos()->togglePicked(0);
        ui.app->endSession();
        QVERIFY(manifest.open(QIODevice::ReadOnly));
        const auto json = QJsonDocument::fromJson(manifest.readAll()).object();
        QCOMPARE(json.value("selected").toArray().size(), 0);
        QVERIFY(!QFileInfo::exists(folder + "/photos"));
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join('\n')));
    }

    // Cada tesela carga píxeles de sobra para su tamaño en pantalla, también con
    // fotos verticales y con el acercamiento del movimiento: nunca se estira una
    // versión reducida. Si la original es menor, se usa entera.
    void mosaicIsSharp_data() {
        QTest::addColumn<QSize>("original");
        QTest::newRow("vertical grande") << QSize(2400, 3600);
        QTest::newRow("apaisada grande") << QSize(3600, 2400);
        QTest::newRow("menor que la tesela") << QSize(300, 200);
    }
    void mosaicIsSharp() {
        QFETCH(QSize, original);
        Ui ui;
        ui.markedSession("Boda", R"("ratings":{"A.JPG":3})");
        QImage photo(original, QImage::Format_RGB32);
        photo.fill(Qt::red);
        QVERIFY(photo.save(ui.dir.filePath("viejas/2025-05-01 Boda/A.JPG")));
        ui.app->setOlderSessionRoots({ui.dir.filePath("viejas")});
        QTRY_COMPARE(ui.app->mosaic().size(), 1);
        ui.app->mosaicLook()->setStyle("pan");
        ui.load();
        auto* mosaic = ui.item("homeMosaic");
        QVERIFY(mosaic);
        QQuickItem* tile = tiles(mosaic).first();
        const auto loaded = [tile] {
            for (QQuickItem* i : itemsUnder(tile))
                if (i->inherits("QQuickImage") && i->property("status").toInt() == 1) return i;
            return static_cast<QQuickItem*>(nullptr);
        };
        QTRY_VERIFY(loaded());
        QQuickItem* image = loaded();
        // El recorrido de lado a lado amplía la foto un 22 %.
        const qreal dpr = ui.window->effectiveDevicePixelRatio();
        const qreal needed = std::max(tile->width() * dpr * 1.22 / original.width(),
                                      tile->height() * dpr * 1.22 / original.height());
        const qreal scale = std::min<qreal>(1, needed);
        // implicitWidth va en puntos: los píxeles cargados son eso por la densidad.
        const qreal pixels = image->implicitWidth() * dpr;
        QVERIFY2(pixels >= std::floor(original.width() * scale) - 1,
                 qPrintable(QString("tesela %1 × %2, cargada %3 × %4")
                                .arg(tile->width())
                                .arg(tile->height())
                                .arg(image->implicitWidth())
                                .arg(image->implicitHeight())));
        QVERIFY(pixels <= original.width() + 1);
        QCOMPARE(ui.warnings, QStringList());
    }

    // El mosaico cambia de sesión cada 5 s, empezando por las estrellas, y se mueve.
    void mosaicTakesTurnsAndMoves_data() {
        QTest::addColumn<QString>("style");
        for (const char* style : {"zoom", "pan", "slide", "flip", "mixed"})
            QTest::newRow(style) << QString(style);
    }
    void mosaicTakesTurnsAndMoves() {
        QFETCH(QString, style);
        Ui ui;
        ui.markedSession("Ana", R"("selected":["A.JPG","B.JPG"])");
        ui.markedSession("Boda", R"("ratings":{"A.JPG":5})");
        ui.app->setOlderSessionRoots({ui.dir.filePath("viejas")});
        QTRY_COMPARE(ui.app->mosaic().size(), 2);
        ui.app->mosaicLook()->setStyle(style);
        ui.load();
        auto* mosaic = ui.item("homeMosaic");
        QVERIFY(mosaic);
        QCOMPARE(mosaic->property("interval").toInt(), 5000);
        QCOMPARE(mosaic->property("shown").toMap().value("name").toString(), QString("Boda"));
        QCOMPARE(tiles(mosaic).size(), 1);  // una estrella: una foto a todo el mosaico
        mosaic->setProperty("interval", 400);
        QTRY_COMPARE(mosaic->property("shown").toMap().value("name").toString(), QString("Ana"));
        QTRY_COMPARE(tiles(mosaic).size(), 2);
        QQuickItem* tile = tiles(mosaic).first();
        const double before = tile->property("drift").toDouble();
        QTRY_VERIFY(!qFuzzyCompare(tile->property("drift").toDouble(), before));
        QTRY_COMPARE(mosaic->property("shown").toMap().value("name").toString(), QString("Boda"));
        QTRY_COMPARE(tiles(mosaic).size(), 1);
        if (style != "mixed") QCOMPARE(tiles(mosaic).first()->property("effect").toString(), style);
        QTest::qWait(900);  // varias transiciones seguidas, sin avisos
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join('\n')));
    }

    // El botón del mosaico lo pone a pantalla completa con todas las fotos que
    // quepan; Esc y el botón de volver lo quitan.
    void mosaicExpandsToFullScreenWithMorePhotos() {
        Ui ui;
        const QString folder = ui.dir.filePath("viejas/2025-05-01 Boda");
        QVERIFY(QDir().mkpath(folder));
        QImage photo(60, 40, QImage::Format_RGB32);
        photo.fill(Qt::red);
        QStringList names;
        for (int i = 0; i < 20; ++i) {
            names << QStringLiteral("\"P%1.JPG\"").arg(i);
            QVERIFY(photo.save(folder + QStringLiteral("/P%1.JPG").arg(i)));
        }
        QFile manifest(folder + "/session.json");
        QVERIFY(manifest.open(QIODevice::WriteOnly));
        manifest.write(QStringLiteral(R"({"name":"Boda","createdAt":"2025-05-01T10:00:00Z",
                                          "photos":[%1],"selected":[%1]})")
                           .arg(names.join(','))
                           .toUtf8());
        manifest.close();
        ui.app->setOlderSessionRoots({ui.dir.filePath("viejas")});
        QTRY_COMPARE(ui.app->mosaic().size(), 4);  // 20 fotos en turnos de 6
        ui.load();
        auto* wall = ui.item("mosaicWall");
        QVERIFY(wall);
        QVERIFY(!wall->isVisible());
        const auto* home = ui.item("homeMosaic");
        QCOMPARE(tiles(const_cast<QQuickItem*>(home)).size(), 6);

        for (int round = 0; round < 2; ++round) {
            QQuickItem* expand = nullptr;
            for (QQuickItem* i : itemsUnder(const_cast<QQuickItem*>(home)))
                if (i->objectName() == "mosaicExpand") expand = i;
            QVERIFY(expand && expand->isVisible());
            ui.click(expand);
            QTRY_VERIFY(wall->isVisible());
            QTRY_COMPARE(ui.window->visibility(), QWindow::FullScreen);
            auto* big = ui.item("wallMosaic");
            QVERIFY(big);
            // macOS agranda la ventana mientras anima la entrada a pantalla completa.
            QTRY_VERIFY(wall->property("capacity").toInt() > 6);
            const int capacity = wall->property("capacity").toInt();
            QTRY_COMPARE(tiles(big).size(), std::min(20, capacity));
            if (round == 0) {
                ui.key(Qt::Key_Escape);
            } else {
                QQuickItem* back = nullptr;
                for (QQuickItem* i : itemsUnder(big))
                    if (i->objectName() == "mosaicExpand") back = i;
                QVERIFY(back);
                ui.click(back);
            }
            QTRY_VERIFY(!wall->isVisible());
            // Aunque se salga mientras macOS anima la entrada.
            QTRY_VERIFY_WITH_TIMEOUT(ui.window->visibility() != QWindow::FullScreen, 5000);
        }
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join('\n')));
    }

    void mosaicStandsStillWhenMotionIsOff_data() {
        QTest::addColumn<bool>("reduce");
        QTest::newRow("interruptor apagado") << false;
        QTest::newRow("reducir movimiento") << true;
    }
    void mosaicStandsStillWhenMotionIsOff() {
        QFETCH(bool, reduce);
        Ui ui;
        ui.markedSession("Boda", R"("ratings":{"A.JPG":5,"B.JPG":4})");
        ui.app->setOlderSessionRoots({ui.dir.filePath("viejas")});
        QTRY_COMPARE(ui.app->mosaic().size(), 1);
        ui.load();
        auto* mosaic = ui.item("homeMosaic");
        QVERIFY(mosaic);
        if (reduce)
            ui.app->setReduceMotion(true);
        else
            ui.app->mosaicLook()->setMotion(false);
        QQuickItem* tile = tiles(mosaic).first();
        QCOMPARE(tile->property("effect").toString(), QString("none"));
        const double before = tile->property("drift").toDouble();
        QTest::qWait(300);
        QCOMPARE(tile->property("drift").toDouble(), before);
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join('\n')));
    }

    // P062: el nombre y el color del equipo se editan en Ajustes y se ven en Inicio.
    // Las sesiones de los otros puestos no alargan el inicio: un botón abre su pantalla,
    // con buscador, y Esc vuelve.
    void studioSessionsOpenInTheirOwnScreen() {
        Ui ui;
        const auto freePort = [] {
            QTcpServer probe;
            probe.listen(QHostAddress::LocalHost, 0);
            return probe.serverPort();
        };
        QTemporaryDir otherDir;
        QSettings otherSettings(otherDir.filePath("b.ini"), QSettings::IniFormat);
        StationController other(&otherSettings);
        other.setName("Puesto B");
        QVERIFY(other.pasteKey(ui.app->station()->studioKey()));
        SessionStore store(otherDir.filePath("sesiones"));
        QVERIFY(store.create("Boda Ana", QDateTime::currentDateTimeUtc()));
        QVERIFY(store.create("Book Luis", QDateTime::currentDateTimeUtc()));
        other.setStore(store);
        const quint16 mine = freePort();
        const quint16 theirs = freePort();
        ui.app->station()->useLocalTest(mine, {theirs});
        other.useLocalTest(theirs, {mine});
        other.setSharing(true);
        ui.app->station()->setSharing(true);
        ui.load();

        QQuickItem* button = ui.item("studioOpen");
        QVERIFY(button);
        QTRY_VERIFY_WITH_TIMEOUT(button->isVisible(), 10'000);
        QCOMPARE(button->property("text").toString(), QString("Del estudio · 2"));
        const QString shots = qEnvironmentVariable("TETHERSTUDIO_SHOTS");
        if (!shots.isEmpty()) QVERIFY(ui.window->grabWindow().save(shots + "/studio-inicio.png"));
        QQuickItem* page = ui.item("studioSessions");
        QVERIFY(!page->isVisible());
        ui.click(button);
        QTRY_VERIFY(page->isVisible());
        QQuickItem* list = ui.item("studioList");
        QTRY_COMPARE(list->property("count").toInt(), 2);
        if (!shots.isEmpty()) QVERIFY(ui.window->grabWindow().save(shots + "/studio-lista.png"));
        // El buscador tiene el foco: se escribe y filtra.
        for (const char c : QByteArray("luis")) QTest::keyClick(ui.window, c);
        QTRY_COMPARE(list->property("count").toInt(), 1);
        ui.key(Qt::Key_Escape);
        QTRY_VERIFY(!page->isVisible());
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join('\n')));
    }

    void stationNameAndColorShowInTheHomeHeader() {
        Ui ui;
        ui.app->station()->setName("Puesto Ventana");
        ui.app->station()->setColor("#3fa34d");
        ui.load();
        QQuickItem* badge = ui.item("stationBadge");
        QVERIFY(badge);
        QTRY_VERIFY(badge->isVisible());
        QCOMPARE(badge->property("text").toString(), QString("Puesto Ventana"));
        QCOMPARE(badge->property("dotColor").value<QColor>(), QColor("#3fa34d"));
        ui.app->station()->setName("Puesto Puerta");
        QCOMPARE(badge->property("text").toString(), QString("Puesto Puerta"));
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join('\n')));
    }

    void mosaicSpacingMarginAndCornersFollowTheSettings() {
        Ui ui;
        ui.markedSession("Boda", R"("ratings":{"A.JPG":5,"B.JPG":4})");
        ui.app->setOlderSessionRoots({ui.dir.filePath("viejas")});
        QTRY_COMPARE(ui.app->mosaic().size(), 1);
        ui.load();
        auto* mosaic = ui.item("homeMosaic");
        QVERIFY(mosaic);
        auto* look = ui.app->mosaicLook();
        const auto space = [&mosaic] {
            const auto t = tiles(mosaic);
            // Lado a lado o una sobre otra, según la forma del mosaico.
            const double across = t.at(1)->x() - t.at(0)->x() - t.at(0)->width();
            return across >= 0 ? across : t.at(1)->y() - t.at(0)->y() - t.at(0)->height();
        };
        QCOMPARE(tiles(mosaic).size(), 2);
        QCOMPARE(space(), 8.0);
        QCOMPARE(mosaic->x(), 32.0);
        look->setGap(24);
        look->setMargin(0);
        look->setRounding(100);
        QCOMPARE(space(), 24.0);
        QCOMPARE(mosaic->x(), 0.0);
        QQuickItem* tile = tiles(mosaic).first();
        QCOMPARE(tile->property("cornerRadius").toInt(),
                 qRound(std::min(tile->width(), tile->height()) / 2));
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join('\n')));
    }

    void exportSelectsAndClearsEveryCategory() {
        Ui ui;
        ui.sessionWithPhotos();
        ui.app->photos()->setSelectionModule(true);
        ui.app->photos()->togglePicked(0);
        ui.app->photos()->rate(1, 4);
        ui.load("export");
        auto* exporter = ui.window->findChild<QObject*>("exporter");
        QVERIFY(exporter);
        auto* all = ui.window->findChild<QQuickItem*>("exportSelectAll");
        auto* none = ui.window->findChild<QQuickItem*>("exportClearAll");
        QVERIFY(all && none);
        // Con la ventana al mínimo todo cabe y la lista sigue a la vista.
        ui.window->resize(ui.window->minimumSize());
        QTest::qWait(500);
        auto* list = ui.window->findChild<QQuickItem*>("exportList");
        QVERIFY(list);
        if (const QString shots = qEnvironmentVariable("TETHERSTUDIO_SHOTS"); !shots.isEmpty())
            QVERIFY(ui.window->grabWindow().save(shots + "/export-minimo.png"));
        QVERIFY2(list->height() >= 40, qPrintable(QString("lista de %1 px").arg(list->height())));
        ui.window->resize(1440, 900);
        QTest::qWait(500);
        ui.click(all);
        QCOMPARE(exporter->property("picked").toBool(), true);
        QCOMPARE(exporter->property("stars").toList().size(), 5);
        QVERIFY(exporter->property("lastGenerated").toString().contains("B.ARW"));
        QVERIFY(!all->isEnabled());
        ui.click(none);
        QCOMPARE(exporter->property("picked").toBool(), false);
        QCOMPARE(exporter->property("stars").toList().size(), 0);
        QVERIFY(!exporter->property("lastGenerated").toString().contains(".ARW"));
        QVERIFY(!none->isEnabled());
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join('\n')));
    }

    void galleryButtonsWorkFromTheKeyboard() {
        Ui ui;
        ui.sessionWithPhotos();
        ui.app->photos()->setSelectionModule(false);
        ui.load();
        auto* gallery = ui.item("gallery");
        auto* grid = ui.item("galleryGrid");
        auto* info = ui.item("sessionInfo");
        QVERIFY(gallery && grid && info);
        for (const Qt::Key k : {Qt::Key_Space, Qt::Key_Return}) {
            const bool before = gallery->property("infoOpen").toBool();
            info->forceActiveFocus(Qt::TabFocusReason);
            ui.key(k);
            QCOMPARE(gallery->property("infoOpen").toBool(), !before);
            QVERIFY(!ui.item("viewer")->isVisible());  // Espacio fue del botón
        }
        ui.key(Qt::Key_Escape);  // el teclado vuelve a las fotos
        QTRY_VERIFY(grid->hasActiveFocus());
        // Varias sin ratón: S marca la actual y Mayús + flecha extiende.
        ui.key(Qt::Key_Home);
        ui.key(Qt::Key_S);
        QCOMPARE(ui.app->photos()->selectedCount(), 1);
        ui.key(Qt::Key_Right, Qt::ShiftModifier);
        QCOMPARE(ui.app->photos()->selectedCount(), 2);
        ui.key(Qt::Key_Escape);
        QCOMPARE(ui.app->photos()->selectedCount(), 0);
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join('\n')));
    }

    void galleryShortcutsKeepWorking() {
        Ui ui;
        ui.sessionWithPhotos();
        ui.app->photos()->setSelectionModule(false);
        ui.load();
        auto* gallery = ui.item("gallery");
        auto* grid = ui.item("galleryGrid");
        QVERIFY(gallery && grid);
        const auto current = [grid] { return grid->property("currentIndex").toInt(); };
        const auto rating = [grid] {
            return grid->property("currentItem").value<QQuickItem*>()->property("rating").toInt();
        };
        ui.key(Qt::Key_Home);
        QCOMPARE(current(), 0);
        ui.key(Qt::Key_Right);
        QCOMPARE(current(), 1);
        ui.key(Qt::Key_Left);
        QCOMPARE(current(), 0);
        ui.key(Qt::Key_End);
        QCOMPARE(current(), 1);
        ui.key(Qt::Key_3);  // en «Sesión» no se valora
        QCOMPARE(rating(), 0);
        ui.key(Qt::Key_I);
        QCOMPARE(gallery->property("infoOpen").toBool(), true);
        ui.key(Qt::Key_Escape);
        QCOMPARE(gallery->property("infoOpen").toBool(), false);
        ui.key(Qt::Key_M);
        QCOMPARE(ui.app->photos()->selectionModule(), true);
        for (const Qt::Key k : {Qt::Key_1, Qt::Key_2, Qt::Key_3, Qt::Key_4, Qt::Key_5}) {
            ui.key(k);
            QCOMPARE(rating(), int(k - Qt::Key_0));
        }
        ui.key(Qt::Key_A, Qt::ControlModifier);
        QCOMPARE(ui.app->photos()->selectedCount(), 2);
        ui.key(Qt::Key_Escape);
        QCOMPARE(ui.app->photos()->selectedCount(), 0);
        ui.key(Qt::Key_M);
        QCOMPARE(ui.app->photos()->selectionModule(), false);
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join('\n')));
    }

    void galleryClicksSelectLikeBefore() {
        Ui ui;
        ui.sessionWithPhotos();
        ui.app->photos()->setSelectionModule(false);
        ui.load();
        auto* grid = ui.item("galleryGrid");
        QVERIFY(grid);
        QList<QQuickItem*> cells;
        for (QQuickItem* i : itemsUnder(grid))
            if (i->isVisible() && QByteArray(i->metaObject()->className()).startsWith("PhotoCell"))
                cells << i;
        QCOMPARE(cells.size(), 2);
        std::sort(cells.begin(), cells.end(),
                  [](QQuickItem* a, QQuickItem* b) { return a->x() < b->x(); });
        const auto click = [&ui](QQuickItem* cell, Qt::KeyboardModifiers m) {
            QTest::mouseClick(ui.window, Qt::LeftButton, m, centre(cell));
            QTest::qWait(QGuiApplication::styleHints()->mouseDoubleClickInterval() + 100);
        };
        click(cells.at(0), Qt::NoModifier);
        QCOMPARE(grid->property("currentIndex").toInt(), 0);
        QCOMPARE(ui.app->photos()->selectedCount(), 0);
        click(cells.at(1), Qt::ShiftModifier);  // desde la actual hasta esta
        QCOMPARE(ui.app->photos()->selectedCount(), 2);
        click(cells.at(0), Qt::ControlModifier);  // quita una
        QCOMPARE(ui.app->photos()->selectedCount(), 1);
        click(cells.at(1), Qt::NoModifier);  // un clic normal termina la selección
        QCOMPARE(ui.app->photos()->selectedCount(), 0);
        QCOMPARE(grid->property("currentIndex").toInt(), 1);
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join('\n')));
    }

    // «Última» solo se apaga con su botón o con U: moverse a otra foto, en el visor
    // o en la galería, la deja encendida y la siguiente foto vuelve a mostrarse sola.
    void followLatestStaysOnWhileBrowsing() {
        Ui ui;
        ui.sessionWithPhotos();
        ui.app->photos()->setSelectionModule(false);
        ui.app->setFollowLatest(true);
        ui.load();
        auto* viewer = ui.item("viewer");
        QVERIFY(viewer);
        ui.key(Qt::Key_Left);  // en la galería
        QVERIFY(ui.app->followLatest());
        ui.key(Qt::Key_Space);
        QTRY_VERIFY(viewer->isVisible());
        ui.key(Qt::Key_End);
        ui.key(Qt::Key_Left);  // en el visor
        QCOMPARE(viewer->property("row").toInt(), 0);
        QVERIFY(ui.app->followLatest());
        ui.key(Qt::Key_U);  // solo así se apaga
        QVERIFY(!ui.app->followLatest());
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join('\n')));
    }

    void viewerZoomsDragsAndSwipes() {
        Ui ui;
        ui.sessionWithPhotos();
        ui.app->photos()->setSelectionModule(false);
        ui.load();
        ui.window->resize(1440, 900);
        QTest::qWait(500);
        auto* viewer = ui.item("viewer");
        QVERIFY(viewer);
        ui.key(Qt::Key_Space);  // como a mano: el teclado queda en el visor
        QTRY_VERIFY(viewer->isVisible());
        QTest::qWait(300);
        const auto value = [viewer](const char* name) { return viewer->property(name).toDouble(); };
        const auto drag = [&ui](QPoint from, QPoint to) {
            QTest::mousePress(ui.window, Qt::LeftButton, {}, from);
            for (int i = 1; i <= 10; ++i)
                QTest::mouseMove(ui.window, from + (to - from) * i / 10, 20);
            QTest::mouseRelease(ui.window, Qt::LeftButton, {}, to, 20);
            QTest::qWait(600);
        };
        ui.key(Qt::Key_End);
        const int last = viewer->property("row").toInt();
        QCOMPARE(last, 1);
        // Doble clic a la derecha y abajo del centro: ese punto se queda donde está.
        QTest::mouseDClick(ui.window, Qt::LeftButton, {}, {920, 500});
        QTRY_COMPARE(value("zoom"), 2.5);
        QVERIFY(value("panX") < 0);
        QVERIFY(value("panY") < 0);
        QTest::qWait(600);
        const double before = value("panX");
        drag({700, 450}, {800, 450});
        QVERIFY(value("panX") > before);
        QCOMPARE(viewer->property("row").toInt(), last);  // con zoom, arrastrar no cambia de foto
        ui.key(Qt::Key_Left, Qt::ShiftModifier);
        QVERIFY(value("zoom") > 1);
        ui.key(Qt::Key_0);
        QCOMPARE(value("zoom"), 1.0);
        QCOMPARE(value("panX"), 0.0);
        ui.key(Qt::Key_Plus, Qt::ShiftModifier);
        QCOMPARE(value("zoom"), 1.5);
        ui.key(Qt::Key_Minus);
        QCOMPARE(value("zoom"), 1.0);
        const QPointF at(720, 450);
        QWheelEvent wheel(at, ui.window->mapToGlobal(at), {}, {0, 240}, Qt::NoButton,
                          Qt::NoModifier, Qt::NoScrollPhase, false);
        QCoreApplication::sendEvent(ui.window, &wheel);
        QTRY_VERIFY(value("zoom") > 1.3);
        ui.key(Qt::Key_0);
        drag({600, 450}, {900, 450});  // sin zoom: deslizar pasa a la anterior (CAP-44)
        // Fallo anterior a V0.2: al soltar, «translation» del DragHandler ya vale 0
        // (el recorrido queda en «persistentTranslation»). Quitar al arreglarlo.
        QEXPECT_FAIL("", "CAP-44: deslizar no cambia de foto con Qt 6.12", Continue);
        QCOMPARE(viewer->property("row").toInt(), 0);
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join('\n')));
    }

    void menusWorkFromTheKeyboard() {
        Ui ui;
        ui.app->newProfile("Uno");
        ui.app->newProfile("Dos");
        ui.load();
        auto* switcher = ui.item("profileSwitcher");
        QVERIFY(switcher);
        switcher->forceActiveFocus(Qt::TabFocusReason);
        ui.key(Qt::Key_Return);
        QTest::qWait(300);
        ui.key(Qt::Key_Down);  // «Sin perfil»
        ui.key(Qt::Key_Return);
        QTRY_VERIFY(ui.app->activeProfileId().isEmpty());
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join('\n')));
    }

    void everyControlIsReachableWithTab_data() {
        QTest::addColumn<QString>("screen");
        for (const char* s :
             {"home", "gallery", "gallery-info", "gallery-selection", "gallery-select",
              "settings-profile", "settings-home", "settings-types", "settings-packages",
              "settings-advances", "settings-gallery", "settings-client", "settings-camera",
              "settings-station", "settings-advanced", "export", "deal", "confirm", "compare", "viewer"})
            QTest::newRow(s) << QString(s);
    }
    void everyControlIsReachableWithTab() {
        QFETCH(QString, screen);
        Ui ui;
        ui.app->newProfile("Estudio");
        ui.app->setProfileValue("makeupEnabled", true);
        ui.app->setProfileValue(
            "packages", QVariantList{QVariantMap{
                            {"name", "Libre"},
                            {"included", 1},
                            {"extraBase", 3000},
                            {"tiers", QVariantList{QVariantMap{
                                          {"from", 3}, {"percent", false}, {"value", 2000}}}}}});
        const bool settingsPage = screen.startsWith("settings");
        if (screen == "home") {
            QVERIFY(ui.app->newSession("Anterior"));
            ui.app->endSession();
        } else if (!settingsPage) {
            ui.sessionWithPhotos();
            ui.app->photos()->setSelectionModule(screen == "gallery-selection" ||
                                                 screen == "export" || screen == "deal" ||
                                                 screen == "compare");
        }
        ui.load(settingsPage || screen == "export" || screen == "viewer" ||
                        screen == "gallery-info" || screen == "gallery-select"
                    ? screen
                : screen == "compare" ? QString("gallery-compare")
                                      : QString());
        QQuickItem* root = ui.window->contentItem();
        QObject* popup = nullptr;
        if (settingsPage) {
            root = ui.item("settings");
        } else if (screen == "viewer") {
            root = ui.item("viewer");
        } else if (screen == "compare") {
            root = ui.item("compareView");
        } else if (screen == "export") {
            popup = ui.window->findChild<QObject*>("exporter");
        } else if (screen == "deal") {
            popup = ui.window->findChild<QObject*>("dealSheet");
            QVERIFY(popup);
            QVERIFY(QMetaObject::invokeMethod(popup, "open"));
        } else if (screen == "confirm") {
            ui.key(Qt::Key_Delete);
            popup = ui.window->findChild<QObject*>("confirm");
        }
        if (popup) {
            QTRY_VERIFY(popup->property("opened").toBool());
            root = popup->property("contentItem").value<QQuickItem*>();
        }
        QVERIFY(root);
        QTest::qWait(300);
        QStringList outside;
        const QStringList missing = ui.unreachableByTab(root, &outside);
        QVERIFY2(missing.isEmpty(), qPrintable("Sin llegar con Tab:\n" + missing.join('\n')));
        outside.removeDuplicates();
        QVERIFY2(outside.isEmpty(), qPrintable("El foco se escapa:\n" + outside.join('\n')));
        QVERIFY2(ui.warnings.isEmpty(), qPrintable(ui.warnings.join('\n')));
    }
};

QTEST_MAIN(TstQmlUsage)
#include "tst_qml_usage.moc"

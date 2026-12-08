#include <QColor>
#include <QFont>
#include <QImage>
#include <QJsonArray>
#include <QJsonObject>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQmlExtensionPlugin>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTcpServer>
#include <QtTest>

#include "app/AppController.h"
#include "app/AppIcons.h"
#include "app/DealController.h"
#include "app/PhotoImageProvider.h"
#include "app/StationController.h"
#include "core/camera/MockBackend.h"
#include "core/session/SyncSidecar.h"
#include "core/util/AtomicFile.h"

Q_IMPORT_QML_PLUGIN(TetherStudioPlugin)

using namespace tetherstudio;

namespace {

// Todo lo que cuelga visualmente de un elemento (incluidos los delegados, que no
// siempre son hijos QObject).
QList<QQuickItem*> itemsUnder(QQuickItem* root) {
    QList<QQuickItem*> all;
    for (QQuickItem* child : root->childItems()) {
        all << child << itemsUnder(child);
    }
    return all;
}

bool showsText(QQuickItem* root, const QString& text) {
    for (QQuickItem* item : itemsUnder(root))
        if (item->isVisible() && item->property("text").toString() == text) return true;
    return false;
}

bool showsTextWith(QQuickItem* root, const QString& start) {
    for (QQuickItem* item : itemsUnder(root))
        if (item->isVisible() && item->property("text").toString().startsWith(start)) return true;
    return false;
}

// Mínimo cómodo para el dedo.
constexpr qreal kTouchHeight = 44;

// Botones visibles que se quedan cortos para el dedo, o vacío si todos llegan.
QStringList smallButtons(QQuickItem* root) {
    QStringList small;
    for (QQuickItem* item : itemsUnder(root)) {
        if (!item->isVisible() || !item->inherits("QQuickAbstractButton")) continue;
        if (item->width() <= 0 || item->height() >= kTouchHeight) continue;
        if (item->property("heading").toBool()) continue;  // rótulo de un menú: no se pulsa
        small << QString("%1 px: %2").arg(item->height()).arg(item->property("text").toString());
    }
    return small;
}

// Lo que se sale por la derecha de la ventana.
bool fitsWidth(QQuickItem* item, const QQuickWindow* window) {
    return item->mapToScene({item->width(), 0}).x() <= window->width() + 0.5 &&
           item->mapToScene({0, 0}).x() >= -0.5;
}

// Contraste (WCAG) entre el texto de un campo y su fondo.
qreal luminance(const QColor& c) {
    const auto linear = [](qreal v) {
        return v <= 0.03928 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4);
    };
    return 0.2126 * linear(c.redF()) + 0.7152 * linear(c.greenF()) + 0.0722 * linear(c.blueF());
}
qreal contrast(const QColor& a, const QColor& b) {
    const qreal x = luminance(a), y = luminance(b);
    return (std::max(x, y) + 0.05) / (std::min(x, y) + 0.05);
}

// Campos de texto visibles que no se leen, o vacío si todos se leen. Se mide
// sobre el campo ya pintado: su fondo (una esquina interior) contra su texto.
QStringList unreadableFields(QQuickWindow* window) {
    QStringList bad;
    const QImage shot = window->grabWindow();
    const qreal dpr = shot.devicePixelRatio();
    for (QQuickItem* item : itemsUnder(window->contentItem())) {
        if (!item->isVisible() || !item->inherits("QQuickTextInput")) continue;
        if (!item->isEnabled()) continue;  // detrás de Ajustes o de un panel: no se ve
        const QPointF at = item->mapToScene({4, item->height() / 2}) * dpr;
        if (!shot.rect().contains(at.toPoint())) continue;
        const QColor back = shot.pixelColor(at.toPoint());
        const QColor text = item->property("color").value<QColor>();
        if (contrast(text, back) < 4.5)
            bad << QString("%1 sobre %2: «%3»")
                       .arg(text.name(), back.name(), item->property("text").toString());
    }
    return bad;
}

QPointF sceneAt(QQuickItem* item) { return item->mapToScene({0, 0}); }

}  // namespace

// Carga la interfaz completa sin pantalla y falla ante cualquier aviso de QML
// (propiedades inexistentes, tipos sin resolver, enlaces rotos).
class TstQmlSmoke : public QObject {
    Q_OBJECT

private slots:
    void loadsEveryPageWithoutWarnings_data() {
        QTest::addColumn<QString>("page");
        QTest::newRow("home") << "home";
        // Cada página de Ajustes, con un perfil que tiene un paquete con tramos.
        for (const char* id : {"profile", "home", "types", "packages", "advances", "gallery",
                               "client", "camera", "advanced"})
            QTest::newRow(qPrintable(QString("settings-") + id)) << QString("settings-") + id;
        QTest::newRow("gallery-compare") << "gallery-compare";
        QTest::newRow("home-profile") << "home-profile";  // Inicio con tipos y paquetes
        QTest::newRow("home-camera-ip") << "home-camera-ip";
        QTest::newRow("home-camera-found") << "home-camera-found";  // cámaras en la red
        QTest::newRow("home-combo") << "home-combo";                // lista desplegada
        QTest::newRow("gallery-camera-menu") << "gallery-camera-menu";
        QTest::newRow("home-camera-options") << "home-camera-options";
        QTest::newRow("home-version") << "home-version";  // otro puesto con una más nueva
        QTest::newRow("home-assign") << "home-assign";  // sesión antigua sin perfil, menú abierto
        QTest::newRow("gallery-first-photo") << "gallery-first-photo";
        QTest::newRow("settings-client-on") << "settings-client";  // con PIN
        QTest::newRow("gallery-locked") << "gallery-locked";
        QTest::newRow("gallery-lock-ready") << "gallery-lock-ready";  // con PIN, sin candado
        QTest::newRow("gallery") << "gallery";
        QTest::newRow("gallery-cameras") << "gallery-cameras";  // dos prefijos, menú abierto
        QTest::newRow("gallery-clock") << "gallery-clock";  // cámara 30 s adelantada
        QTest::newRow("gallery-power") << "gallery-power";  // batería baja, tarjeta casi llena
        QTest::newRow("gallery-missing") << "gallery-missing";  // fotos en la tarjeta
        QTest::newRow("gallery-device") << "gallery-device";  // un móvil eligió y calificó
        QTest::newRow("settings-station-mobile") << "settings-station-mobile";  // QR para el móvil
        QTest::newRow("gallery-info") << "gallery-info";
        QTest::newRow("gallery-selection") << "gallery-selection";  // con paquete
        QTest::newRow("gallery-select") << "gallery-select";        // varias marcadas
        QTest::newRow("viewer") << "viewer";
        QTest::newRow("export") << "export";
        QTest::newRow("studio") << "studio";  // sesiones del estudio, sin puestos
    }

    void loadsEveryPageWithoutWarnings() {
        QFETCH(QString, page);
        QQuickStyle::setStyle("Basic");
        QTemporaryDir dir;
        QSettings settings(dir.filePath("s.ini"), QSettings::IniFormat);
        settings.setValue("sessions/root", dir.filePath("sesiones"));

        AppController app(
            [page](const QString&) {
                auto mock = std::make_unique<MockBackend>();
                if (page == "gallery-clock") mock->setClockOffset(30);
                if (page == "gallery-power") mock->setPower({12, 40});
                // P056a: un salto en la numeración saca el aviso de fotos en la tarjeta.
                if (page == "gallery-cameras")
                    mock->script({MockBackend::Step::photo("AAA00001.JPG"),
                                  MockBackend::Step::photo("BBB00001.JPG")});
                else if (page == "gallery-missing")
                    mock->script({MockBackend::Step::photo("DSC09871.JPG"),
                                  MockBackend::Step::photo("DSC09885.JPG")});
                else
                    mock->script(
                        {MockBackend::Step::photo("A.JPG"), MockBackend::Step::photo("B.JPG")});
                return mock;
            },
            &settings);
        if (page.startsWith("settings") || page == "home-profile" || page == "home-combo" ||
            page == "gallery-selection") {
            app.newProfile("Estudio");
            app.setProfileValue("makeupEnabled", true);
            app.setProfileValue(
                "packages",
                QVariantList{QVariantMap{
                    {"name", "Estándar"},
                    {"included", 5},
                    {"price", 50000},
                    {"extraPrice", 3000},
                    {"tiers", QVariantList{QVariantMap{{"fromExtra", 10}, {"unitPrice", 2500}},
                                           QVariantMap{{"fromExtra", 20}, {"percentOff", 30}}}},
                    {"sessionTypes", QStringList{"Book"}}}});
        }
        if (QString(QTest::currentDataTag()) == "settings-client-on" || page == "gallery-locked" ||
            page == "gallery-lock-ready") {
            if (app.activeProfileId().isEmpty()) app.newProfile("Estudio");
            QVERIFY(app.client()->enable("1234", "1234"));
        }
        if (page == "home-camera-options") app.startCamera();  // una fila que desplegar
        // P084e: otro puesto del estudio, en este mismo equipo, con la versión 1.2.0.
        // La versión es de todo el proceso: vuelve a la de antes al acabar, captura incluida.
        const auto restoreVersion = qScopeGuard(
            [v = QCoreApplication::applicationVersion()] { QCoreApplication::setApplicationVersion(v); });
        std::unique_ptr<QSettings> otherSettings;
        std::unique_ptr<StationController> other;
        if (page == "home-version") {
            const auto freePort = [] {
                QTcpServer probe;
                probe.listen(QHostAddress::LocalHost, 0);
                return probe.serverPort();
            };
            otherSettings = std::make_unique<QSettings>(dir.filePath("b.ini"), QSettings::IniFormat);
            QCoreApplication::setApplicationVersion("1.2.0");
            other = std::make_unique<StationController>(otherSettings.get());
            other->setName("Puesto B");
            QCoreApplication::setApplicationVersion("1.1.0");
            QVERIFY(other->pasteKey(app.station()->studioKey()));
            const quint16 mine = freePort();
            const quint16 theirs = freePort();
            app.station()->useLocalTest(mine, {theirs});
            other->useLocalTest(theirs, {mine});
            other->setSharing(true);
            app.station()->setSharing(true);
            QTRY_VERIFY(!app.station()->versionNotice().isEmpty());
        }
        if (page == "settings-station-mobile") {
            // Selección P020: compartiendo, el código para conectar un móvil.
            const auto freePort = [] {
                QTcpServer probe;
                probe.listen(QHostAddress::LocalHost, 0);
                return probe.serverPort();
            };
            app.station()->useLocalTest(freePort(), {});
            app.station()->setSharing(true);
            QTRY_COMPARE(app.station()->shareState(), QString("on"));
        }
        if (page == "home-assign") {
            app.newProfile("Bodas");
            app.newProfile("Retratos");
            app.setShowAllProfiles(true);
            const QString old = app.sessionsRoot() + "/2025-05-01 Antigua";
            QVERIFY(QDir().mkpath(old + "/photos"));
            QVERIFY(AtomicFile::write(
                        old + "/session.json",
                        R"({"name":"Antigua","createdAt":"2025-05-01T10:00:00Z","photos":[]})")
                        .has_value());
            app.refreshSessions();
            QTRY_COMPARE(app.sessions()->rowCount(), 1);
        }
        if (page == "gallery-first-photo") {
            // Abre la cámara: las fotos llegan con la interfaz ya puesta.
            QVERIFY(app.newSession("Estreno"));
        } else if (!page.startsWith("home") && !page.startsWith("settings")) {
            QVERIFY(app.newSession("Prueba"));
            QSignalSpy arrived(&app, &AppController::photoArrived);
            app.startCamera();
            QTRY_COMPARE_WITH_TIMEOUT(arrived.count(), 2, 5000);
            app.photos()->togglePicked(0);
            if (page == "gallery-locked") app.client()->lock();
            if (page == "gallery-selection") {
                QVERIFY(app.deal()->apply({{"type", "Book"}, {"package", "Estándar"}}));
                app.photos()->setSelectionModule(true);
            }
        }

        QQmlApplicationEngine engine;
        QStringList warnings;
        connect(&engine, &QQmlEngine::warnings, this, [&warnings](const QList<QQmlError>& list) {
            for (const auto& w : list) warnings << w.toString();
        });
        engine.addImageProvider("photo", new PhotoImageProvider);
        engine.addImageProvider("appicon", new tetherstudio::AppIcons::Provider);
        engine.rootContext()->setContextProperty("App", &app);
        engine.rootContext()->setContextProperty("startPage", page);
        engine.rootContext()->setContextProperty("benchMode", false);
        engine.loadFromModule("TetherStudio", "Main");
        QCOMPARE(engine.rootObjects().size(), 1);
        auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
        QVERIFY(window);
        QTest::qWait(600);  // deja cargar imágenes y transiciones
        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));

        // Pantalla táctil: ningún botón por debajo de 44 px.
        const QStringList small = smallButtons(window->contentItem());
        QVERIFY2(small.isEmpty(), qPrintable("Botones pequeños:\n" + small.join('\n')));

        const QStringList faint = unreadableFields(window);
        QVERIFY2(faint.isEmpty(), qPrintable("Campos ilegibles:\n" + faint.join('\n')));

        if (page == "gallery-selection") {
            // El panel de filtro va arriba de las fotos, con la cuenta del paquete a
            // su derecha; todo cabe también con la ventana al mínimo.
            auto* filters = window->findChild<QQuickItem*>("galleryFilters");
            auto* deal = window->findChild<QQuickItem*>("dealPill");
            auto* grid = window->findChild<QQuickItem*>("galleryGrid");
            auto* gallery = window->findChild<QQuickItem*>("gallery");
            QVERIFY(filters && deal && grid && gallery);
            for (const QSize size : {window->size(), window->minimumSize()}) {
                window->resize(size);
                QTest::qWait(400);
                QVERIFY(filters->isVisible() && deal->isVisible());
                const QPointF filtersAt = filters->mapToScene({0, 0});
                const QPointF dealAt = deal->mapToScene({0, 0});
                QVERIFY(filtersAt.y() + filters->height() <= grid->mapToScene({0, 0}).y());
                QVERIFY(dealAt.x() >= filtersAt.x() + filters->width());
                QVERIFY(qAbs((dealAt.y() + deal->height() / 2) -
                             (filtersAt.y() + filters->height() / 2)) <= 1);
                for (QQuickItem* item : itemsUnder(gallery)) {
                    if (!item->isVisible() || !item->inherits("QQuickAbstractButton")) continue;
                    QVERIFY2(fitsWidth(item, window),
                             qPrintable("Se sale: " + item->property("text").toString()));
                }
                QVERIFY(fitsWidth(deal, window));
                // La cápsula del paquete se lee entera, sin «…».
                for (QQuickItem* item : itemsUnder(deal)) {
                    if (!item->isVisible() || !item->inherits("QQuickText")) continue;
                    const QString text = item->property("text").toString();
                    QVERIFY2(!item->property("truncated").toBool(), qPrintable("Cortado: " + text));
                    QVERIFY2(item->width() + 0.5 >= item->implicitWidth(),
                             qPrintable("Apretado: " + text));
                }
                if (const QString shots = qEnvironmentVariable("TETHERSTUDIO_SHOTS");
                    !shots.isEmpty())
                    QVERIFY(window->grabWindow().save(
                        shots + QString("/seleccion-%1.png").arg(size.width())));
            }
            QVERIFY(showsText(deal, "ESTÁNDAR"));
            QVERIFY(showsText(deal, "1 / 5"));
            // Ventana ancha: lo que queda y, con precios a la vista, lo que falta.
            window->resize(1440, 900);
            QTRY_VERIFY(showsTextWith(deal, "quedan 4 · Falta "));
            auto* slider = window->findChild<QQuickItem*>("thumbSlider");
            QVERIFY(slider && slider->isVisible());  // también en «Selección»
            QVERIFY(fitsWidth(deal, window) && fitsWidth(slider, window));
            // Cambiar de módulo no mueve nada: selector, cámaras, deslizador,
            // «Seleccionar varias» y la hoja de fotos quedan donde estaban.
            for (const QSize size : {QSize(1440, 900), window->minimumSize()}) {
                window->resize(size);
                QList<QPointF> before;
                for (const bool selection : {true, false}) {
                    app.photos()->setSelectionModule(selection);
                    QTest::qWait(400);
                    QList<QPointF> now;
                    for (const char* name : {"galleryModules", "galleryCameras", "thumbSlider",
                                             "gallerySelectMany", "galleryGrid"}) {
                        auto* item = window->findChild<QQuickItem*>(name);
                        QVERIFY2(item && item->isVisible(), name);
                        QVERIFY2(fitsWidth(item, window), name);
                        now << sceneAt(item);
                    }
                    if (selection)
                        before = now;
                    else
                        for (int i = 0; i < now.size(); ++i)
                            QVERIFY2((now[i] - before[i]).manhattanLength() <= 1,
                                     qPrintable(QString("se movió el n.º %1").arg(i)));
                }
            }
            app.photos()->setSelectionModule(true);
            window->resize(1440, 900);
            QTest::qWait(400);
            // «Abrir en grande» ya no está: la barra espaciadora abre el visor.
            QVERIFY(!showsTextWith(gallery, "Abrir en grande"));
            app.setProfileValue("showPrices", false);
            QTRY_VERIFY(showsText(deal, "quedan 4"));
            // Botones en cápsula; «Elegida» dice cómo está la foto actual.
            auto* exportButton = window->findChild<QQuickItem*>("galleryExport");
            QVERIFY(exportButton);
            auto* background = exportButton->property("background").value<QQuickItem*>();
            QVERIFY(background);
            QCOMPARE(background->property("radius").toDouble(), background->height() / 2);
            QVERIFY(QMetaObject::invokeMethod(gallery, "select", Q_ARG(QVariant, 0)));
            QTRY_VERIFY(showsText(gallery, "Elegida ✓"));
            app.photos()->setSelectionModule(false);
            QTRY_VERIFY(!filters->isVisible() && !deal->isVisible());
        }

        if (page == "home-camera-found") {
            // Una emparejada y otra nueva se anuncian: salen en la lista y ya no se
            // dice «buscando».
            // Sin depender de la red: una cámara real en la red local no cuenta.
            app.networkDiscovery()->stop();
            app.networkDiscovery()->expire(QDateTime::currentDateTimeUtc().addDays(1));
            auto* searching = window->findChild<QQuickItem*>("cameraSearching");
            QTRY_VERIFY(searching && searching->isVisible());
            app.cameraDeck()->knownCameras().remember("wifi:10.9.9.1", "ILCE-7C");
            for (const char* ip : {"10.9.9.1", "10.9.9.2"}) {
                app.networkDiscovery()->ingest(ip, {"ImagingDevice/1.0", {}, {}, {}},
                                               QDateTime::currentDateTimeUtc());
                app.networkDiscovery()->describe(ip, {"ILCE-7RM4", "Sony", {}, {}});
            }
            QTRY_VERIFY(!searching->isVisible());
        }

        if (page == "home-combo") {
            auto* combo = window->findChild<QObject*>("sessionType");
            QVERIFY(combo);
            auto* popup = combo->property("popup").value<QObject*>();
            QVERIFY(popup);
            QVERIFY(QMetaObject::invokeMethod(popup, "open"));
            QTRY_VERIFY(popup->property("opened").toBool());
        }

        if (page == "home-assign") {
            QQuickItem* assign = nullptr;
            QTRY_VERIFY([&] {
                for (QQuickItem* item : itemsUnder(window->contentItem()))
                    if (item->objectName() == "assignProfile" && item->isVisible()) assign = item;
                return assign != nullptr;
            }());
            QVERIFY(QMetaObject::invokeMethod(assign, "openMenu"));
        }

        if (page == "gallery-cameras") {
            // P084c: el menú de cámaras sale con dos prefijos y filtra.
            auto* filter = window->findChild<QQuickItem*>("galleryCameraFilter");
            QVERIFY(filter && filter->isVisible());
            auto* gallery = window->findChild<QObject*>("gallery");
            QVERIFY(gallery);
            QVERIFY(QMetaObject::invokeMethod(gallery, "setCameraFilter", Q_ARG(QVariant, "BBB")));
            QCOMPARE(app.photos()->rowCount(), 1);
            QTRY_COMPARE(filter->property("text").toString(), QString("Fotos de: BBB"));
            QVERIFY(QMetaObject::invokeMethod(filter, "clicked"));
        }

        if (page == "home-version") {
            QQuickItem* notice = nullptr;
            for (QQuickItem* item : itemsUnder(window->contentItem()))
                if (item->objectName() == "homeVersionNotice" && item->isVisible()) notice = item;
            QVERIFY(notice);
            QCOMPARE(notice->property("text").toString(),
                     QString("Puesto B tiene la versión 1.2.0 · este puesto tiene la 1.1.0"));
        }

        if (page == "gallery-power") {
            // P084d: batería y disparos restantes en la píldora, en aviso.
            QString battery, shots;
            QTRY_VERIFY([&] {
                for (QQuickItem* item : itemsUnder(window->contentItem())) {
                    if (!item->isVisible()) continue;
                    if (item->objectName() == "cameraBattery") battery = item->property("text").toString();
                    if (item->objectName() == "cameraShotsLeft") shots = item->property("text").toString();
                }
                return !battery.isEmpty() && !shots.isEmpty();
            }());
            QCOMPARE(battery, QString("Batería 12 %"));
            QCOMPARE(shots, QString("40 fotos"));
        }

        if (page == "gallery-clock") {
            // P084b: el aviso de hora va en la píldora de la cámara.
            QQuickItem* skew = nullptr;
            QTRY_VERIFY([&] {
                for (QQuickItem* item : itemsUnder(window->contentItem()))
                    if (item->objectName() == "cameraClockSkew" && item->isVisible()) skew = item;
                return skew != nullptr;
            }());
            QVERIFY(skew->property("text").toString().startsWith("Hora de la cámara: +"));
        }

        if (page == "gallery-device") {
            // P019 de Selección: lo que un móvil eligió y calificó se avisa encima de Captura.
            QVERIFY(app.flush());
            const auto sidecar = SyncSidecar::load(app.sessionFolder());
            QVERIFY(sidecar);
            const QString hlc =
                QStringLiteral("%1:0:movil").arg(QDateTime::currentMSecsSinceEpoch() + 1000);
            const QJsonObject marks{{"picked", QJsonArray{true, hlc}}, {"rating", QJsonArray{5, hlc}}};
            app.station()->share()->mergeRemote(
                sidecar->json().value("sessionId").toString(),
                QJsonObject{{sidecar->photoId("A.JPG"), marks}, {sidecar->photoId("B.JPG"), marks}},
                {QStringLiteral("6f1c2a3b-4d5e-4f60-8a71-92b3c4d5e6f7"), QStringLiteral("Móvil de Ana"),
                 QStringLiteral("client")});
            auto* device = window->findChild<QQuickItem*>("deviceAlert");
            QTRY_VERIFY(device && device->isVisible());
            QCOMPARE(app.deviceNotice(), QString("Móvil de Ana eligió 2 y calificó 2"));
        }

        if (page == "settings-station-mobile") {
            auto* qr = window->findChild<QQuickItem*>("mobileQr");
            auto* text = window->findChild<QQuickItem*>("mobileLinkText");
            QTRY_VERIFY(qr && qr->isVisible() && qr->width() > 0);
            QVERIFY(text && text->isVisible());
            QCOMPARE(text->property("text").toString(), app.station()->mobileLink());
            QVERIFY(text->property("text").toString().startsWith("tetherseleccion://conectar?v=1&"));
            // Para la captura: el código entero a la vista.
            for (QQuickItem* up = qr->parentItem(); up; up = up->parentItem()) {
                if (!up->inherits("QQuickFlickable")) continue;
                const qreal bottom = qr->mapToItem(up->property("contentItem").value<QQuickItem*>(),
                                                   QPointF(0, qr->height())).y();
                up->setProperty("contentY", qMax(0.0, bottom - up->height() + 40));
                break;
            }
            QTest::qWait(200);
        }

        if (page == "gallery-camera-menu") {
            auto* add = window->findChild<QObject*>("addCamera");
            QVERIFY(add);
            QVERIFY(QMetaObject::invokeMethod(add, "openMenu"));
        }

        QTest::qWait(300);
        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
        // Para revisar la interfaz a ojo: TETHERSTUDIO_SHOTS=<carpeta>.
        if (const QString shots = qEnvironmentVariable("TETHERSTUDIO_SHOTS"); !shots.isEmpty())
            QVERIFY(window->grabWindow().save(
                shots + "/" + QString::fromLatin1(QTest::currentDataTag()) + ".png"));

        if (page == "home") {
            // «Iniciar» va al lado del nombre, en la misma fila.
            auto* name = window->findChild<QQuickItem*>("sessionName");
            auto* start = window->findChild<QQuickItem*>("sessionStart");
            QVERIFY(name && start);
            QCOMPARE(start->property("text").toString(), QString("Iniciar"));
            const QPointF nameAt = name->mapToScene({0, 0});
            const QPointF startAt = start->mapToScene({0, 0});
            QVERIFY(startAt.x() >= nameAt.x() + name->width());
            QCOMPARE(qRound(startAt.y()), qRound(nameAt.y()));
        }

        if (page == "home-profile") {
            // El menú de perfiles se despliega sin avisos.
            auto* switcher = window->findChild<QObject*>("profileSwitcher");
            QVERIFY(switcher);
            QVERIFY(QMetaObject::invokeMethod(switcher, "clicked"));
            QTest::qWait(300);
            QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
        }

        if (page == "gallery-first-photo") {
            // La primera foto de una sesión nueva sale sola en grande, con «Última».
            auto* viewer = window->findChild<QObject*>("viewer");
            QVERIFY(viewer);
            QTRY_VERIFY_WITH_TIMEOUT(viewer->property("visible").toBool(), 5000);
            QVERIFY(app.followLatest());
            QTRY_COMPARE_WITH_TIMEOUT(viewer->property("row").toInt(), 1, 5000);  // la última
            QTest::qWait(300);
            QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
        }

        if (page == "gallery-lock-ready") {
            // El candado del modo cliente es de «Selección»: en «Sesión» no está,
            // ni el botón ni la tecla L.
            auto* lock = window->findChild<QQuickItem*>("galleryLock");
            auto* gallery = window->findChild<QObject*>("gallery");
            QVERIFY(lock && gallery);
            QVERIFY(!lock->isVisible());
            QVERIFY(QMetaObject::invokeMethod(gallery, "toggleLock"));
            QVERIFY(!app.client()->locked());
            app.photos()->setSelectionModule(true);
            QTRY_VERIFY(lock->isVisible());
            window->resize(window->minimumSize());
            QTest::qWait(400);
            QVERIFY(fitsWidth(lock, window));
            // Icono dibujado, no un emoji: el emoji no cabía y salían «…».
            QCOMPARE(lock->property("symbol").toString(), QString("unlock"));
            QVERIFY(lock->property("text").toString().isEmpty());
            QVERIFY(QMetaObject::invokeMethod(lock, "clicked"));
            QTRY_VERIFY(app.client()->locked());
            QCOMPARE(lock->property("symbol").toString(), QString("lock"));
            QCOMPARE(lock->property("text").toString(), QString("Modo cliente"));
        }

        if (page == "gallery-locked") {
            // Con el candado no se cierra la ventana.
            QVERIFY(app.client()->locked());
            QVERIFY(!window->close());  // onClosing la rechaza y abre el teclado del PIN
            QVERIFY(window->isVisible());
        }

        if (page == "gallery-missing") {
            auto* missing = window->findChild<QQuickItem*>("missingAlert");
            QVERIFY(missing && missing->isVisible());
            QVERIFY(app.missingNotice().contains("DSC09872–DSC09884"));
        }
        if (page == "gallery") {
            // Deslizador continuo (CAP-20): ancho deseado de celda, de 140 a 560 px;
            // las columnas salen del espacio y las celdas llenan la fila.
            auto* gallery = window->findChild<QObject*>("gallery");
            auto* galleryItem = qobject_cast<QQuickItem*>(gallery);
            auto* slider = window->findChild<QQuickItem*>("thumbSlider");
            auto* grid = window->findChild<QQuickItem*>("galleryGrid");
            QVERIFY(galleryItem && slider && grid);
            QCOMPARE(slider->property("from").toInt(), 140);
            QCOMPARE(slider->property("to").toInt(), 560);
            QCOMPARE(slider->property("value").toInt(), 250);
            const auto columns = [gallery] { return gallery->property("columns").toInt(); };
            const auto width = [gallery] { return gallery->property("gridWidth").toDouble(); };
            for (const int size : {140, 300, 560}) {
                QVERIFY(QMetaObject::invokeMethod(gallery, "setCellSize", Q_ARG(QVariant, size)));
                QCOMPARE(slider->property("value").toInt(), size);
                QCOMPARE(columns(), std::max(1, int(width() / size)));
                const double cell = grid->property("cellWidth").toDouble();
                QVERIFY(cell * columns() <= width());
                QVERIFY(width() - cell * columns() < 1);
            }
            QVERIFY(QMetaObject::invokeMethod(gallery, "setCellSize", Q_ARG(QVariant, 9000)));
            QCOMPARE(gallery->property("cellSize").toInt(), 560);
            QVERIFY(QMetaObject::invokeMethod(gallery, "setCellSize", Q_ARG(QVariant, 1)));
            QCOMPARE(gallery->property("cellSize").toInt(), 140);
            QCOMPARE(app.pref("gallery/cellSize", 250).toInt(), 140);
            // Ctrl + rueda y Ctrl +/−: cada paso se nota, una columna más o menos.
            QVERIFY(QMetaObject::invokeMethod(gallery, "setCellSize", Q_ARG(QVariant, 250)));
            const int before = columns();
            QVERIFY(QMetaObject::invokeMethod(gallery, "stepColumns", Q_ARG(QVariant, -1)));
            QCOMPARE(columns(), before - 1);
            QVERIFY(QMetaObject::invokeMethod(gallery, "stepColumns", Q_ARG(QVariant, 1)));
            QCOMPARE(columns(), before);
            // Cabecera de «Sesión»: arriba los módulos; debajo, «Última»,
            // información, papelera y terminar en una sola fila; los tres últimos,
            // redondos.
            auto* modules = window->findChild<QQuickItem*>("galleryModules");
            QVERIFY(modules && modules->isVisible());
            QList<QQuickItem*> head;
            for (const char* name : {"sessionLast", "sessionInfo", "sessionTrash", "sessionEnd"}) {
                auto* item = window->findChild<QQuickItem*>(name);
                QVERIFY2(item && item->isVisible(), name);
                head << item;
            }
            const auto middle = [](QQuickItem* i) {
                return i->mapToScene({0, i->height() / 2}).y();
            };
            for (const QSize size : {window->size(), window->minimumSize()}) {
                window->resize(size);
                QTest::qWait(400);
                QVERIFY(middle(head[0]) > middle(modules));
                QVERIFY(fitsWidth(modules, window));
                for (int i = 1; i < head.size(); ++i) {
                    QVERIFY(qAbs(middle(head[i]) - middle(head[0])) <= 1);
                    QVERIFY(head[i]->mapToScene({0, 0}).x() >=
                            head[i - 1]->mapToScene({head[i - 1]->width(), 0}).x());
                    QVERIFY(fitsWidth(head[i], window));
                }
                QVERIFY(slider->isVisible() && fitsWidth(slider, window));
            }
            for (int i = 1; i < head.size(); ++i) QCOMPARE(head[i]->width(), head[i]->height());
            window->resize(1440, 900);
            QTest::qWait(400);

            // El interruptor de pantalla completa ya no está: el botón vive en el visor.
            QVERIFY(!showsText(galleryItem, "Pantalla completa"));

            // Con una confirmación abierta, los atajos de la galería se apagan: Intro
            // cancela el diálogo y no elige ni califica la foto de detrás.
            QVERIFY(gallery->property("keysActive").toBool());

            // «Selección», donde se marca, tiene a la vista «Exportar y enviar», que
            // abre la ventana; también con la ventana en su tamaño mínimo.
            auto* button = window->findChild<QQuickItem*>("galleryExport");
            auto* exporter = window->findChild<QObject*>("exporter");
            QVERIFY(button && exporter);
            app.photos()->setSelectionModule(false);
            QTRY_VERIFY(!button->isVisible());
            app.photos()->setSelectionModule(true);
            window->resize(window->minimumSize());
            QTRY_VERIFY(button->isVisible());
            QTest::qWait(400);  // la fila se recoloca en el siguiente fotograma
            // Ajustes solo se abre desde Inicio.
            QVERIFY(!gallery->findChild<QQuickItem*>("gallerySettings"));
            const qreal right = button->mapToScene({button->width(), 0}).x();
            QVERIFY2(right <= window->width(), "«Exportar y enviar» se sale de la ventana");
            QVERIFY(QMetaObject::invokeMethod(button, "clicked"));
            QTRY_VERIFY(exporter->property("opened").toBool());
            QVERIFY(QMetaObject::invokeMethod(exporter, "close"));
            QTRY_VERIFY(!exporter->property("visible").toBool());
            QVERIFY(QMetaObject::invokeMethod(window, "confirmDelete",
                                              Q_ARG(QVariant, app.photos()->fileAt(0))));
            QTRY_VERIFY(!gallery->property("keysActive").toBool());
        }

        if (page == "gallery-info") {
            // Exportar vive en «Exportar y enviar», no en el panel de información.
            auto* gallery = window->findChild<QQuickItem*>("gallery");
            QVERIFY(gallery);
            QVERIFY(showsText(gallery, "Información"));
            QVERIFY(!showsText(gallery, "Exportar selección"));
            // Panel como el de la foto: miniatura, datos y dos botones a la vista, sin
            // estrellas ni «Seleccionar» (en «Sesión» no se elige).
            auto* panel = window->findChild<QQuickItem*>("infoPanel");
            QVERIFY(panel);
            for (const char* label : {"Exposición", "Distancia focal", "Lente", "Tamaño"})
                QVERIFY2(showsText(panel, label), label);
            QVERIFY(!showsText(panel, "Seleccionar"));
            QVERIFY(!showsText(panel, "☆"));
            for (const char* name : {"infoReveal", "infoDelete"}) {
                auto* button = window->findChild<QQuickItem*>(name);
                QVERIFY(button && button->isVisible());
                QVERIFY2(button->mapToScene({0, button->height()}).y() <= window->height() - 80,
                         name);
            }
            // «Eliminar foto» está en el panel; con el panel cerrado, en la barra.
            auto* barDelete = window->findChild<QQuickItem*>("galleryDelete");
            QVERIFY(barDelete);
            QVERIFY(!barDelete->isVisible());
            gallery->setProperty("infoOpen", false);
            QTRY_VERIFY(barDelete->isVisible());
            gallery->setProperty("infoOpen", true);
            QTRY_VERIFY(!barDelete->isVisible());
            // Eliminar desde el panel pide confirmación.
            auto* remove = window->findChild<QObject*>("infoDelete");
            QVERIFY(QMetaObject::invokeMethod(remove, "clicked"));
            QTRY_VERIFY(!gallery->property("keysActive").toBool());
        }

        if (page == "viewer") {
            // La tira (de donde leen Elegir y las estrellas) debe estar en la foto que se ve.
            auto* viewer = window->findChild<QObject*>("viewer");
            auto* strip = viewer ? viewer->findChild<QObject*>("viewerStrip") : nullptr;
            QVERIFY(viewer && strip);
            QVERIFY(viewer->property("visible").toBool());
            QCOMPARE(strip->property("currentIndex").toInt(), viewer->property("row").toInt());
            QVERIFY(viewer->property("row").toInt() > 0);

            // Las letras del visor se leen desde donde se mira la foto: 15 px o más,
            // también en «Selección» y con la ventana en su tamaño mínimo.
            auto* view = qobject_cast<QQuickItem*>(viewer);
            auto* stripItem = qobject_cast<QQuickItem*>(strip);
            QVERIFY(view && stripItem);
            for (const bool selection : {false, true}) {
                app.photos()->setSelectionModule(selection);
                window->resize(selection ? window->minimumSize() : window->size());
                QTest::qWait(400);
                for (QQuickItem* item : itemsUnder(view)) {
                    if (!item->isVisible() || !item->inherits("QQuickText")) continue;
                    if (stripItem->isAncestorOf(item)) continue;  // la insignia «✓» de la tira
                    const QString text = item->property("text").toString();
                    if (text.isEmpty()) continue;
                    const int size = item->property("font").value<QFont>().pixelSize();
                    QVERIFY2(size >= 15, qPrintable(QString("%1 px: %2").arg(size).arg(text)));
                    const qreal right = item->mapToScene({item->width(), 0}).x();
                    QVERIFY2(right <= window->width() + 0.5,
                             qPrintable("Se sale de la ventana: " + text));
                }
                // La foto ocupa todo el visor; las barras van encima, como una
                // máscara translúcida.
                auto* stage = view->findChild<QQuickItem*>("viewerStage");
                QVERIFY(stage);
                QCOMPARE(stage->width(), view->width());
                QCOMPARE(stage->height(), view->height());
                for (const char* name : {"viewerTopShade", "viewerBottomShade"}) {
                    auto* shade = view->findChild<QQuickItem*>(name);
                    QVERIFY2(shade && shade->isVisible(), name);
                    QVERIFY2(shade->property("strength").toDouble() <= 0.7, name);
                }
                auto* title = view->findChild<QQuickItem*>("viewerTitle");
                QVERIFY(title);
                QVERIFY2(!title->property("truncated").toBool(),
                         "El nombre de la foto sale cortado habiendo sitio");
                auto* close = view->findChild<QQuickItem*>("viewerClose");
                QVERIFY(close);
                QVERIFY(close->mapToScene({close->width(), 0}).x() <= window->width());
                if (const QString shots = qEnvironmentVariable("TETHERSTUDIO_SHOTS");
                    selection && !shots.isEmpty())
                    QVERIFY(window->grabWindow().save(shots + "/viewer-selection.png"));
            }
            // Con la tira y los botones encima de la foto, tocar ahí sigue haciendo
            // lo suyo y no hace zoom por debajo; en la foto, el doble clic sí.
            window->resize(1440, 900);
            QTest::qWait(400);
            const auto zoom = [viewer] { return viewer->property("zoom").toDouble(); };
            const auto centre = [](QQuickItem* i) {
                return i->mapToScene({i->width() / 2, i->height() / 2}).toPoint();
            };
            const QPoint emptyStrip =
                stripItem->mapToScene({stripItem->width() - 40, stripItem->height() / 2}).toPoint();
            QTest::mouseDClick(window, Qt::LeftButton, {}, emptyStrip);
            QTest::qWait(300);
            QCOMPARE(zoom(), 1.0);
            const int last = viewer->property("row").toInt();
            const QPoint firstThumb =
                stripItem->mapToScene({48, stripItem->height() / 2}).toPoint();
            QTest::qWait(500);  // que no cuente como segundo clic
            QTest::mouseClick(window, Qt::LeftButton, {}, firstThumb);
            QTRY_COMPARE(viewer->property("row").toInt(), 0);
            QVERIFY(last != 0);
            QTest::qWait(500);
            QTest::mouseDClick(window, Qt::LeftButton, {}, {720, 450});
            QTRY_COMPARE(zoom(), 2.5);
            auto* close = view->findChild<QQuickItem*>("viewerClose");
            QTest::qWait(500);
            QTest::mouseClick(window, Qt::LeftButton, {}, centre(close));
            QTRY_VERIFY(!view->isVisible());
            QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
        }
    }
};

QTEST_MAIN(TstQmlSmoke)
#include "tst_qml_smoke.moc"

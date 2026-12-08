// tetherstudio-demo: sesión completa sin interfaz (puerta F1).
//
//   tetherstudio-demo --source mock|usb|folder:DIR --root DIR [--seconds N] [--capture K]
//   tetherstudio-demo --verify CARPETA_DE_SESIÓN   (revisa que no falte ni sobre nada)
//
// Crea una sesión, recibe fotos del origen elegido, las guarda en la sesión,
// actualiza session.json con cada llegada y al final marca y exporta la selección.

#include <QCommandLineParser>
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QTextStream>
#include <QTimer>
#include <memory>

#include "core/camera/CameraWorker.h"
#include "core/camera/FolderBackend.h"
#include "core/camera/GphotoBackend.h"
#include "core/camera/MockBackend.h"
#include "core/export/SelectionExport.h"
#include "core/session/SessionCheck.h"
#include "core/session/SessionStore.h"

using namespace tetherstudio;

namespace {

QTextStream& out() {
    static QTextStream s(stdout);
    return s;
}

std::unique_ptr<CameraBackend> makeBackend(const QString& source) {
    if (source == QLatin1String("usb")) return std::make_unique<GphotoBackend>();
    if (source.startsWith(QLatin1String("folder:")))
        return std::make_unique<FolderBackend>(source.mid(7));
    auto mock = std::make_unique<MockBackend>();
    mock->setAutoInterval(700);
    return mock;
}

}  // namespace

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("tetherstudio-demo"));

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Sesión de tethering sin interfaz."));
    parser.addHelpOption();
    parser.addOption({"source", "mock, usb o folder:DIR", "origen", "mock"});
    parser.addOption({"root", "carpeta de sesiones", "dir", QDir::homePath() + "/TetherStudio"});
    parser.addOption({"name", "nombre de la sesión", "nombre", "Demo"});
    parser.addOption({"seconds", "duración", "n", "10"});
    parser.addOption({"capture", "disparos desde el ordenador", "k", "0"});
    parser.addOption({"verify", "revisa una sesión y sale (0 = correcta)", "carpeta"});
    parser.process(app);

    if (parser.isSet("verify")) {
        const QString folder = parser.value("verify");
        const auto loaded = SessionStore(QFileInfo(folder).absolutePath()).load(folder, false);
        if (!loaded) {
            out() << "ERROR: " << loaded.error() << Qt::endl;
            return 2;
        }
        const CheckReport r = SessionCheck::run(*loaded);
        out() << loaded->session.name << " · " << loaded->session.photos().size() << " fotos · "
              << r.summary() << Qt::endl;
        for (const QString& f : r.missing) out() << "  sin archivo: " << f << Qt::endl;
        for (const QString& f : r.orphans) out() << "  sin anotar: " << f << Qt::endl;
        for (const QString& f : r.partials) out() << "  a medio escribir: " << f << Qt::endl;
        for (const QStringList& g : r.duplicates)
            out() << "  repetidas: " << g.join(", ") << Qt::endl;
        return r.ok() ? 0 : 5;
    }

    SessionStore store(parser.value("root"));
    auto opened = store.create(parser.value("name"), QDateTime::currentDateTime());
    if (!opened) {
        out() << "No se pudo crear la sesión: " << opened.error() << Qt::endl;
        return 1;
    }
    auto session = std::make_shared<OpenedSession>(std::move(*opened));
    out() << "Sesión: " << session->folder << Qt::endl;

    CameraController camera(makeBackend(parser.value("source")));
    camera.setDestination(session->photosDir());

    QObject::connect(&camera, &CameraController::connected, [](const QString& m, const QString& p) {
        out() << "Conectada: " << m << " · " << p << Qt::endl;
    });
    QObject::connect(&camera, &CameraController::disconnected,
                     [] { out() << "Cámara desconectada; reintentando…" << Qt::endl; });
    QObject::connect(&camera, &CameraController::errorOccurred,
                     [](const QString& message, const QString& hint, int) {
                         out() << "Aviso: " << message << (hint.isEmpty() ? "" : " · ") << hint
                               << Qt::endl;
                     });
    QObject::connect(&camera, &CameraController::photoSaved,
                     [&store, session](const QString& path, const QString&, const QDateTime& t) {
                         const QString file = QFileInfo(path).fileName();
                         if (!session->session.addPhoto(file, t)) {
                             out() << "AVISO: " << file << " no entró en la sesión" << Qt::endl;
                             return;
                         }
                         if (auto saved = store.save(*session); !saved)
                             out() << "No se guardó session.json: " << saved.error() << Qt::endl;
                         out() << "Foto " << session->session.photos().size() << ": " << file
                               << Qt::endl;
                     });

    const int captures = parser.value("capture").toInt();
    // Solo en la primera conexión: una reconexión no repite los disparos.
    QObject::connect(&camera, &CameraController::connected,
                     [&camera, captures, fired = false]() mutable {
                         if (fired) return;
                         fired = true;
                         for (int i = 0; i < captures; ++i) camera.capture();
                     });

    camera.start();
    QTimer::singleShot(parser.value("seconds").toInt() * 1000, &app, &QCoreApplication::quit);
    app.exec();
    camera.stop();
    // Entrega los photoSaved que quedaron en cola al parar: sin esto se pierden del manifiesto.
    QCoreApplication::processEvents();

    // Simula al cliente: elige las fotos impares y valora con 5 la primera.
    auto& s = session->session;
    for (qsizetype i = 0; i < s.photos().size(); i += 2) s.setPicked(s.photos().at(i).file, true);
    if (!s.photos().isEmpty()) s.setRating(s.photos().first().file, 5);
    if (auto saved = store.save(*session); !saved) {
        out() << "ERROR: " << saved.error() << Qt::endl;
        return 4;
    }

    SelectionExport::Options o;
    o.filter = PhotoFilter::Picked;
    o.extension = SelectionExport::Extension::Arw;
    out() << "\nFotos: " << s.photos().size() << " · elegidas: " << s.pickedCount()
          << " · valoradas: " << s.ratedCount() << "\nExportación (ARW):\n"
          << SelectionExport::build(s, o) << Qt::flush;

    const auto reloaded = store.load(session->folder);
    if (!reloaded || reloaded->session.photos().size() != s.photos().size()) {
        out() << "ERROR: session.json no coincide al releer" << Qt::endl;
        return 2;
    }
    out() << "session.json releído: OK" << Qt::endl;
    return s.photos().isEmpty() ? 3 : 0;
}

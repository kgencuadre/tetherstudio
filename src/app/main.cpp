// TetherStudio: app de tethering para estudios sobre libgphoto2 (LGPL) y Qt 6.

#include <QCommandLineParser>
#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQmlError>
#include <QQmlExtensionPlugin>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QStandardPaths>
#include <QStyleHints>
#include <QTemporaryDir>
#include <QTextStream>
#include <QTimer>

#include "app/AppController.h"
#include "app/AppIcons.h"
#include "app/Bench.h"
#include "app/Channel.h"
#include "app/Migration.h"
#include "app/PhotoImageProvider.h"
#include "core/camera/GphotoBackend.h"
#include "core/util/CrashLog.h"
#include "core/util/Log.h"

#if defined(Q_OS_WIN)
#include <windows.h>
#endif

Q_IMPORT_QML_PLUGIN(TetherStudioPlugin)

using namespace tetherstudio;

namespace {

void loadBundledFonts() {
    // Cormorant Garamond e Inter (SIL OFL) si están en el paquete; si no, del sistema.
    QDirIterator it(QStringLiteral(":/fonts"), {QStringLiteral("*.ttf"), QStringLiteral("*.otf")},
                    QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) QFontDatabase::addApplicationFont(it.next());
}

constexpr int kMaxShownErrors = 6;

/// La app no pudo abrir su ventana. En Windows (app sin consola) se avisa con un
/// cuadro: si no, se cerraría sin decir nada. Siempre queda en el registro.
void reportStartupFailure(const QStringList& errors, const QString& logPath) {
    QString text = QStringLiteral("Reveluz Capture no pudo abrir su ventana.\n\n");
    text += errors.mid(0, kMaxShownErrors).join(QLatin1Char('\n'));
    if (errors.size() > kMaxShownErrors)
        text += QStringLiteral("\n(y %1 más)").arg(errors.size() - kMaxShownErrors);
    text += QStringLiteral("\n\nRegistro: %1").arg(QDir::toNativeSeparators(logPath));
    qCCritical(lcApp).noquote() << text;
#if defined(Q_OS_WIN)
    MessageBoxW(nullptr, reinterpret_cast<const wchar_t*>(text.utf16()), L"Reveluz Capture",
                MB_OK | MB_ICONERROR);
#endif
}

}  // namespace

int main(int argc, char* argv[]) {
    QGuiApplication app(argc, argv);
    QGuiApplication::setOrganizationName(QStringLiteral("TetherStudio"));
    QGuiApplication::setApplicationName(QString::fromLatin1(tetherstudio::channel::kAppName));
    QGuiApplication::setApplicationVersion(QStringLiteral(TETHERSTUDIO_VERSION));
    QQuickStyle::setStyle(QStringLiteral("Basic"));  // controles propios, sin estilo nativo
    // Sin ratón: Tab pasa por todos los controles, sin depender del ajuste del sistema.
    QGuiApplication::styleHints()->setTabFocusBehavior(Qt::TabFocusAllControls);
    loadBundledFonts();
    // Registro de diagnóstico en ~/Library/Application Support/TetherStudio/logs (macOS).
    const QString logPath = tetherstudio::Log::install(
        QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) +
        QStringLiteral("/logs"));
    qCInfo(lcApp) << "Reveluz Capture" << TETHERSTUDIO_VERSION << "arranca; registro en" << logPath;
    tetherstudio::CrashLog::install(QFileInfo(logPath).absolutePath());
    // Antes de cualquier llamada a libgphoto2: en el paquete, sus controladores van dentro.
    tetherstudio::GphotoBackend::useBundledDrivers(QCoreApplication::applicationDirPath());
    tetherstudio::GphotoBackend::useBundledTranslations(QCoreApplication::applicationDirPath());
    qCInfo(lcApp).noquote() << "libgphoto2" << tetherstudio::GphotoBackend::libraryVersion() << "·"
                            << tetherstudio::GphotoBackend::driverSummary();

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Tethering para estudios"));
    parser.addHelpOption();
    parser.addVersionOption();
    parser.addOption({QStringLiteral("source"),
                      QStringLiteral("Origen de fotos: usb, mock o folder:<ruta> (no se guarda)."),
                      QStringLiteral("origen")});
    parser.addOption({QStringLiteral("root"), QStringLiteral("Carpeta de sesiones (no se guarda)."),
                      QStringLiteral("carpeta")});
    parser.addOption({QStringLiteral("open"), QStringLiteral("Abre esta sesión al arrancar."),
                      QStringLiteral("carpeta")});
    parser.addOption({QStringLiteral("shot"),
                      QStringLiteral("Guarda una captura de la ventana y sale (pruebas)."),
                      QStringLiteral("png")});
    parser.addOption({QStringLiteral("shot-delay"),
                      QStringLiteral("Milisegundos antes de la captura (por defecto 2500)."),
                      QStringLiteral("ms"), QStringLiteral("2500")});
    parser.addOption({QStringLiteral("page"),
                      QStringLiteral("Con --shot: home, gallery, viewer, export o settings."),
                      QStringLiteral("página")});
    parser.addOption(
        {QStringLiteral("capture"),
         QStringLiteral("Dispara N veces al conectar la cámara (pruebas con hardware)."),
         QStringLiteral("N")});
    parser.addOption({QStringLiteral("bench"),
                      QStringLiteral("Mide fps y memoria con N fotos generadas y sale."),
                      QStringLiteral("N")});
    parser.addOption({QStringLiteral("check-drivers"),
                      QStringLiteral("Comprueba que libgphoto2 carga sus controladores y sale "
                                     "(0 si hay modelos y puertos).")});
    parser.process(app);

    if (parser.isSet(QStringLiteral("check-drivers"))) {
        // Para el paquete: lo usa la CI al abrir el ZIP o el AppImage en limpio.
        const QString summary = tetherstudio::GphotoBackend::driverSummary();
        QTextStream(stdout) << "libgphoto2 " << tetherstudio::GphotoBackend::libraryVersion()
                            << " · " << summary << Qt::endl;
        const bool loaded = !summary.startsWith(QLatin1String("0 modelos")) &&
                            !summary.endsWith(QLatin1String(" 0 puertos"));
        return loaded ? 0 : 3;
    }

    // Con --root, --source o --bench los ajustes van a un archivo temporal para no
    // tocar los del usuario.
    std::unique_ptr<QSettings> scratch;
    QTemporaryDir scratchDir;
    if (parser.isSet(QStringLiteral("root")) || parser.isSet(QStringLiteral("source")) ||
        parser.isSet(QStringLiteral("bench"))) {
        scratch = std::make_unique<QSettings>(scratchDir.filePath(QStringLiteral("settings.ini")),
                                              QSettings::IniFormat);
    }

    std::unique_ptr<Bench> bench;
    if (parser.isSet(QStringLiteral("bench"))) {
        bench = std::make_unique<Bench>(parser.value(QStringLiteral("bench")).toInt(),
                                        scratchDir.filePath(QStringLiteral("sesiones")));
        if (!bench->prepare()) return 2;
        scratch->setValue(QStringLiteral("sessions/root"), bench->root());
        scratch->setValue(QStringLiteral("camera/source"),
                          QStringLiteral("folder:") + bench->root());
    }
    if (scratch) {
        if (parser.isSet(QStringLiteral("root")))
            scratch->setValue(QStringLiteral("sessions/root"),
                              parser.value(QStringLiteral("root")));
        if (parser.isSet(QStringLiteral("source")))
            scratch->setValue(QStringLiteral("camera/source"),
                              parser.value(QStringLiteral("source")));
    }

    // El canal de desarrollo no migra: renombraría carpetas reales.
    if (!scratch && !tetherstudio::channel::kDev) {
        // Primera vez como TetherStudio: ajustes y sesiones de TetherOpen, sin perder nada.
        QSettings legacy(QStringLiteral("TetherOpen"), QStringLiteral("TetherOpen"));
        QSettings current;
        const QString note = tetherstudio::Migration::fromTetherOpen(
            legacy, current, QStandardPaths::writableLocation(QStandardPaths::PicturesLocation));
        if (!note.isEmpty()) qCInfo(lcApp).noquote() << "migración:" << note;
        // Nombre nuevo (Reveluz Capture): la carpeta de sesiones se renombra, sin perder nada.
        const QString renamed = tetherstudio::Migration::toReveluzCapture(
            current, QStandardPaths::writableLocation(QStandardPaths::PicturesLocation));
        if (!renamed.isEmpty()) qCInfo(lcApp).noquote() << "migración:" << renamed;
    }
    AppController controller(&AppController::defaultBackend, scratch.get());
    // Igual que la migración: las pruebas y el canal de desarrollo no ven las reales.
    if (!scratch && !tetherstudio::channel::kDev)
        controller.setOlderSessionRoots(tetherstudio::Migration::olderSessionRoots(
            QStandardPaths::writableLocation(QStandardPaths::PicturesLocation)));
    QGuiApplication::setWindowIcon(tetherstudio::AppIcons::icon(
        controller.profile().value(QStringLiteral("appIcon"), 1).toInt()));
    if (bench)
        controller.openSession(bench->sessionFolder());
    else if (parser.isSet(QStringLiteral("open")))
        controller.openSession(parser.value(QStringLiteral("open")));
    if (const int shots = parser.value(QStringLiteral("capture")).toInt(); shots > 0) {
        auto fired = std::make_shared<bool>(false);
        QObject::connect(&controller, &AppController::cameraChanged, &controller,
                         [&controller, shots, fired] {
                             if (*fired || controller.cameraState() != QLatin1String("connected"))
                                 return;
                             *fired = true;
                             for (int i = 0; i < shots; ++i) controller.capture();
                         });
    }
    if (bench || parser.isSet(QStringLiteral("source")) || parser.isSet(QStringLiteral("capture")))
        controller.startCamera();  // pruebas y medidas: siempre
    else
        controller.autoStart();

    QQmlApplicationEngine engine;
    engine.addImageProvider(QStringLiteral("photo"), new PhotoImageProvider);
    engine.addImageProvider(QStringLiteral("appicon"), new tetherstudio::AppIcons::Provider);
    engine.rootContext()->setContextProperty(QStringLiteral("App"), &controller);
    engine.rootContext()->setContextProperty(
        QStringLiteral("startPage"),
        bench ? QStringLiteral("gallery") : parser.value(QStringLiteral("page")));
    engine.rootContext()->setContextProperty(QStringLiteral("benchMode"), bool(bench));
    // Los errores de QML se guardan para decirlos si la ventana no llega a abrirse.
    QStringList qmlErrors;
    QObject::connect(&engine, &QQmlApplicationEngine::warnings, &app,
                     [&qmlErrors](const QList<QQmlError>& warnings) {
                         for (const QQmlError& e : warnings) qmlErrors << e.toString();
                     });
    QObject::connect(
        &engine, &QQmlApplicationEngine::objectCreationFailed, &app,
        [&qmlErrors, logPath] {
            reportStartupFailure(qmlErrors, logPath);
            QCoreApplication::exit(1);
        },
        Qt::QueuedConnection);
    engine.loadFromModule("TetherStudio", "Main");
    if (engine.rootObjects().isEmpty()) {
        reportStartupFailure(qmlErrors, logPath);
        return 1;
    }
    auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());

    if (bench && window) bench->attach(window);

    if (parser.isSet(QStringLiteral("shot")) && window) {
        const QString file = parser.value(QStringLiteral("shot"));
        const int delay = std::max(500, parser.value(QStringLiteral("shot-delay")).toInt());
        QTimer::singleShot(delay, window, [window, file] {
            const bool ok = window->grabWindow().save(file);
            QCoreApplication::exit(ok ? 0 : 3);
        });
    }
    return app.exec();
}

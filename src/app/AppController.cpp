#include "app/AppController.h"

#include <QDir>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QUrl>

#include "app/AppControllerKeys.h"
#include "core/camera/FolderBackend.h"
#include "core/camera/GphotoBackend.h"
#include "core/camera/MockBackend.h"

namespace tetherstudio {

using namespace appkeys;

namespace {

QString pickFamily(const QStringList& wanted, const QString& fallback) {
    const QStringList families = QFontDatabase::families();
    for (const QString& w : wanted)
        if (families.contains(w, Qt::CaseInsensitive)) return w;
    return fallback;
}

}  // namespace

AppController::AppController(BackendFactory factory, QSettings* settings, QObject* parent)
    : QObject(parent), factory_(std::move(factory)), settings_(settings) {
    hub_ = std::make_unique<CameraHub>(factory_);
    wireHub();
    if (!settings_) {
        ownSettings_ = std::make_unique<QSettings>();
        settings_ = ownSettings_.get();
    }
    // Antes, «Demostración» era un origen más; ahora es un interruptor aparte.
    if (settings_->value(kKeySource).toString() == QLatin1String("mock")) {
        settings_->setValue(kKeySource, QStringLiteral("usb"));
        settings_->setValue(kKeyDemo, true);
    }
    profiles_ = std::make_unique<StudioProfiles>(settings_);
    createDeck();
    refreshUsbDriver();
    taildrop_ = std::make_unique<TaildropController>(settings_);
    deal_ = std::make_unique<DealController>(profiles_.get(), &photos_);
    connect(deal_.get(), &DealController::edited, this, &AppController::scheduleSave);
    connect(this, &AppController::settingsChanged, deal_.get(), &DealController::profileChanged);
    client_ = std::make_unique<ClientModeController>(profiles_.get(), settings_);
    mosaicLook_ = std::make_unique<MosaicSettings>(settings_);
    station_ = std::make_unique<StationController>(settings_);
    connect(station_.get(), &StationController::changed, this,
            [this] { store_->setStation(station_->stationId(), station_->name()); });
    // Sesión de otro puesto: al terminar la copia se abre aquí (aunque falten fotos,
    // lo copiado se ve y la siguiente vez sigue donde quedó).
    connect(station_->share(), &ShareController::finished, this,
            [this](const QString& folder, const QString& error) {
                refreshSessions();
                if (!folder.isEmpty()) openSession(folder);
                if (!error.isEmpty()) setMessage(tr("No se copió toda la sesión"), error);
            });
    // Perfiles: se ofrecen a los demás puestos y se importan de ellos a pedido.
    station_->setProfiles(profiles_.get(), brandsDir());
    connect(station_->share(), &ShareController::profileImported, this,
            [this](const QString&, const QString& error) {
                if (!error.isEmpty()) return setMessage(tr("No se pudo importar el perfil"), error);
                setMessage({}, {});
                applyAppIcon();
                emit settingsChanged();
                refreshSessions();
            });
    connect(station_->share(), &ShareController::handedOff, this, &AppController::onHandedOff);
    // Copia continua: la sesión abierta se sigue en los puestos que también la tienen.
    connect(station_->share(), &ShareController::photoCopied, this, &AppController::onPhotoCopied);
    station_->share()->setOpenSessionMerge(
        [this](const QJsonObject& registers, const PeerDevice& device) {
            return mergeOpenMarks(registers, device);
        });
    deviceNoticeTimer_.setSingleShot(true);
    deviceNoticeTimer_.setInterval(kDeviceNoticeMs);
    connect(&deviceNoticeTimer_, &QTimer::timeout, this, [this] { setDeviceNotice({}); });
    connect(this, &AppController::sessionChanged, this, [this] {
        if (!opened_)
            station_->share()->stopFollowing();
        else if (station_->share()->followedSession() != opened_->session.id)
            station_->share()->follow(opened_->session.id, opened_->folder);
    });
    // Dos instancias en un equipo para probar:
    // TETHERSTUDIO_STATION_TEST=«puerto:vecino,vecino[:clave]»; con clave, comparte ya.
    if (const QString test = qEnvironmentVariable("TETHERSTUDIO_STATION_TEST"); !test.isEmpty()) {
        const QStringList parts = test.split(QLatin1Char(':'));
        QVector<quint16> neighbors;
        for (const QString& p : parts.value(1).split(QLatin1Char(','), Qt::SkipEmptyParts))
            neighbors << p.toUShort();
        station_->useLocalTest(parts.value(0).toUShort(), neighbors);
        if (parts.size() > 2 && station_->pasteKey(parts.at(2))) station_->setSharing(true);
    }
    // Con el candado puesto el cliente no cambia el paquete.
    deal_->setLockedCheck([this] { return client_->locked(); });
    connect(this, &AppController::settingsChanged, client_.get(),
            &ClientModeController::profileChanged);
    store_ = std::make_unique<SessionStore>(sessionsRoot());
    configureStore();
    checkSessionsRoot();
    connect(&discovery_, &NetworkDiscovery::camerasChanged, this,
            &AppController::networkCamerasChanged);
    discovery_.start();

    saveTimer_.setSingleShot(true);
    connect(&saveTimer_, &QTimer::timeout, this, &AppController::flush);
    connect(&photos_, &PhotoModel::edited, this, &AppController::scheduleSave);
    // El módulo de la galería («Sesión» o «Selección») se recuerda.
    photos_.setSelectionModule(pref(QStringLiteral("gallery/selectionModule"), false).toBool());
    connect(&photos_, &PhotoModel::filterChanged, this, [this] {
        setPref(QStringLiteral("gallery/selectionModule"), photos_.selectionModule());
    });
    // Un cierre por señal del sistema también guarda lo pendiente.
    if (QCoreApplication::instance())
        connect(QCoreApplication::instance(), &QCoreApplication::aboutToQuit, this, [this] {
            flush();
            // Salir con normalidad no es «cerrarse a mitad de conectar»: solo un
            // cierre brusco deja la marca para el próximo arranque (CAP-82).
            settings_->setValue(kKeyConnecting, false);
        });

    displayFont_ = pickFamily({QStringLiteral("Cormorant Garamond"), QStringLiteral("Cormorant")},
                              QStringLiteral("Georgia"));
    uiFont_ = pickFamily({QStringLiteral("Inter")}, QGuiApplication::font().family());

    refreshSessions();
}

AppController::~AppController() {
    // Los photoSaved en cola están en el controlador de cámara, no aquí: se
    // entregan todos antes de destruirlo, también los de cámaras que estaban parando.
    hub_->stopAll();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::MetaCall);
    flush();
}

std::unique_ptr<CameraBackend> AppController::defaultBackend(const QString& source) {
    if (source == QLatin1String("mock")) {
        auto mock = std::make_unique<MockBackend>();
        mock->setAutoInterval(kMockIntervalMs);
        return mock;
    }
    if (source.startsWith(QLatin1String("folder:")))
        return std::make_unique<FolderBackend>(source.mid(7));
    if (source.startsWith(QLatin1String("wifi:")))
        return std::make_unique<GphotoBackend>(GphotoBackend::wifiTarget(source.mid(5)));
    return std::make_unique<GphotoBackend>();
}

QSettings& AppController::settings() { return *settings_; }

QVariant AppController::pref(const QString& key, const QVariant& fallback) const {
    // Con el formato INI (Linux) todo vuelve como texto: «false» sería verdadero en
    // QML. Se convierte al tipo del valor por defecto.
    QVariant v = settings_->value(QStringLiteral("ui/") + key, fallback);
    if (fallback.isValid() && v.metaType() != fallback.metaType()) {
        if (fallback.metaType().id() == QMetaType::Bool) {
            const QString t = v.toString().trimmed().toLower();
            return QVariant(t == QLatin1String("true") || t == QLatin1String("1"));
        }
        if (!v.convert(fallback.metaType())) return fallback;
    }
    return v;
}

QUrl AppController::fileUrl(const QString& dir, const QString& name) const {
    return QUrl::fromLocalFile(name.isEmpty() ? dir : QDir(dir).filePath(name));
}

void AppController::setPref(const QString& key, const QVariant& value) {
    settings().setValue(QStringLiteral("ui/") + key, value);
}

void AppController::setMessage(const QString& message, const QString& hint) {
    if (message == message_ && hint == hint_) return;
    message_ = message;
    hint_ = hint;
    emit messageChanged();
}

}  // namespace tetherstudio

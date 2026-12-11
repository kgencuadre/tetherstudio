// AppController: cámara principal, central, Wi-Fi, deck y avisos de conexión.
#include <QCoreApplication>
#include <QDesktopServices>
#include <QFileInfo>
#include <QHostAddress>
#include <QRegularExpression>

#include "app/AppController.h"
#include "app/AppControllerKeys.h"
#include "core/camera/UsbDriverCheck.h"
#include "core/util/Log.h"

namespace tetherstudio {

using namespace appkeys;

QString AppController::statusSource() const {
    const auto live = [this](const QString& source) {
        const CameraState state = hub_->state(source);
        return state == CameraState::Connected || state == CameraState::Unresponsive;
    };
    if (live(primary_)) return primary_;
    // Sin la principal, cuenta cualquier otra conectada: no se dice «sin cámara».
    const QStringList sources = hub_->sources();
    for (const QString& source : sources)
        if (live(source)) return source;
    return primary_.isEmpty() ? sources.value(0) : primary_;
}

QString AppController::cameraState() const { return cameraStateName(hub_->state(statusSource())); }

QString AppController::cameraModel() const { return cameraLabels_.value(statusSource()); }

QString AppController::cameraSource() const {
    return settings_->value(kKeySource, QStringLiteral("usb")).toString();
}

void AppController::setCameraSource(const QString& source) {
    if (source == cameraSource()) return;
    // Si la principal era la automática, la nueva principal pasa a serlo.
    if (deck_->knownCameras().autoSource() == cameraSource() && KnownCameras::isRealCamera(source))
        deck_->setAuto(source, true);
    settings().setValue(kKeySource, source);
    emit settingsChanged();
    emit networkCamerasChanged();
    if (hasCamera()) attachCamera(effectiveSource());  // cambio de cámara
}

void AppController::startCamera() {
    // Arranca si no hay cámara. Si ya hay una (o una que aún suelta el USB), no la
    // reinicia: los cambios de origen van por attachCamera().
    releasedByUser_ = false;
    if (!primary_.isEmpty()) return;
    if (hub_->isReleasing()) {
        restartPending_ = true;
        return;
    }
    attachCamera(effectiveSource());
}

bool AppController::demoMode() const { return settings_->value(kKeyDemo, false).toBool(); }

void AppController::setDemoMode(bool demo) {
    if (demo == demoMode()) return;
    settings().setValue(kKeyDemo, demo);
    emit settingsChanged();
    updateDestination();
    if (hasCamera()) attachCamera(effectiveSource());  // cambio de cámara
}

QString AppController::effectiveSource() const {
    return demoMode() ? QStringLiteral("mock") : cameraSource();
}

QString AppController::wifiCameraName() const { return settings_->value(kKeyWifiName).toString(); }

QVariantList AppController::networkCameras() const {
    QVariantList out;
    for (const NetworkCamera& c : discovery_.cameras())
        out << QVariantMap{{QStringLiteral("ip"), c.ip},
                           {QStringLiteral("name"), c.name},
                           {QStringLiteral("manufacturer"), c.manufacturer},
                           {QStringLiteral("mac"), c.mac}};
    return out;
}

void AppController::rescanNetwork() {
    discovery_.rescan();
    refreshUsbDriver();
}

namespace {

constexpr char kForceUsbDriverEnv[] = "TETHERSTUDIO_FORCE_USB_DRIVER";

bool detectNeedsUsbDriver() {
    if (qEnvironmentVariableIsSet(kForceUsbDriverEnv)) {
        return qEnvironmentVariable(kForceUsbDriverEnv) == QLatin1String("1");
    }
    return needsWinUsb(listUsbDevices());
}

}  // namespace

void AppController::refreshUsbDriver() {
    const bool needs = detectNeedsUsbDriver();
    if (needs == needsUsbDriver_) return;
    needsUsbDriver_ = needs;
    emit usbDriverChanged();
}

QString AppController::zadigPath() const {
    return QFileInfo(QCoreApplication::applicationDirPath() + QStringLiteral("/zadig.exe"))
        .absoluteFilePath();
}

bool AppController::zadigAvailable() const { return QFileInfo::exists(zadigPath()); }

bool AppController::openZadig() {
    if (!zadigAvailable()) {
        setMessage(QStringLiteral("No se encuentra Zadig junto a Reveluz Capture"),
                   QStringLiteral(
                       "Vuelve a descomprimir el ZIP completo; zadig.exe va en la misma carpeta."));
        return false;
    }
    // Con ShellExecute (QDesktopServices) Windows pide el permiso de administrador.
    if (!QDesktopServices::openUrl(QUrl::fromLocalFile(zadigPath()))) {
        setMessage(QStringLiteral("No se pudo abrir Zadig"), zadigPath());
        return false;
    }
    qCInfo(lcApp) << "Abierto Zadig:" << zadigPath();
    return true;
}

bool AppController::connectIp(const QString& ip) {
    // Cuatro números del 0 al 255: Qt aceptaría «192.168.1» como 192.168.0.1.
    static const QRegularExpression dotted(QStringLiteral("^\\d{1,3}(\\.\\d{1,3}){3}$"));
    const QHostAddress address(ip.trimmed());
    if (!dotted.match(ip.trimmed()).hasMatch() || address.isNull() ||
        address.protocol() != QAbstractSocket::IPv4Protocol) {
        setMessage(
            QStringLiteral("«%1» no es una dirección IP válida").arg(ip.trimmed()),
            QStringLiteral("Escríbela como 192.168.1.31; la muestra la cámara en su menú de red."));
        return false;
    }
    const QString source = QStringLiteral("wifi:") + address.toString();
    // Ya conectada como una cámara más: además se elige para disparar.
    if (hub_->sources().contains(source)) deck_->setShooter(source);
    return deck_->connectManually(source);
}

void AppController::autoStart() {
    // Si la app se cerró a mitad de una conexión, no se reintenta sola (CAP-82).
    const bool interrupted = settings_->value(kKeyConnecting, false).toBool();
    settings().setValue(kKeyConnecting, false);
    const QString automatic = deck_->knownCameras().autoSource();
    if (interrupted) {
        qCInfo(lcCamera) << "sin conexión automática (cierre a mitad de conectar)";
    } else if (demoMode()) {
        startCamera();  // la demostración siempre arranca
    } else if (!automatic.isEmpty()) {
        qCInfo(lcCamera).noquote() << "cámara automática de este puesto:" << automatic;
        connectPrimary(automatic);
    } else {
        qCInfo(lcCamera) << "sin cámara automática en este puesto";
    }
}

void AppController::attachCamera(const QString& source) {
    Q_UNUSED(source)
    if (hub_->isReleasing()) {
        // Otra cámara aún suelta el USB: la nueva arranca cuando termine, con la
        // fuente guardada en ese momento.
        restartPending_ = true;
        return;
    }
    if (!primary_.isEmpty()) {
        releasePrimary();
        restartPending_ = true;
        return;
    }
    primary_ = effectiveSource();
    if (CameraLocator::isWaiting(primary_)) {
        // Su IP cambió y aún no se la ve: se conecta sola cuando aparezca.
        qCInfo(lcCamera).noquote() << "esperando a que la cámara aparezca en la red:" << primary_;
        primary_.clear();
        waitingForCamera_ = true;
        emit cameraChanged();
        return;
    }
    waitingForCamera_ = false;
    updateDestination();
    if (hub_->sources().contains(primary_)) {  // ya conectada: pasa a ser la principal
        emit cameraChanged();
        emit networkCamerasChanged();
        return;
    }
    settings().setValue(kKeyConnecting, true);  // se borra al conectar
    if (Status ok = hub_->connectCamera(primary_); !ok) {
        primary_.clear();
        settings().setValue(kKeyConnecting, false);
        setMessage(QStringLiteral("No se pudo conectar la cámara"), ok.error());
    }
    emit cameraChanged();
}

void AppController::releasePrimary() {
    waitingForCamera_ = false;
    if (primary_.isEmpty()) return;
    const QString old = primary_;
    primary_.clear();
    cameraLabels_.remove(old);
    clearCameraNotice(old);
    // De la vieja solo cuentan las fotos que guarde mientras para y sus errores.
    pendingPhotos_ = 0;
    emit pendingChanged();
    hub_->release(old);
    emit cameraChanged();
    emit networkCamerasChanged();
}

void AppController::wireHub() {
    connect(hub_.get(), &CameraHub::stateChanged, this,
            [this](const QString& source, CameraState state) {
                if (state == CameraState::Connected) clearCameraNotice(source);
                emit cameraChanged();
                if (source.startsWith(QLatin1String("wifi:"))) emit networkCamerasChanged();
            });
    connect(hub_.get(), &CameraHub::connected, this,
            [this](const QString& source, const QString& model, const QString&) {
                // Por Wi-Fi, libgphoto2 solo sabe «PTP/IP Camera»: se usa el nombre de la red.
                const bool wifi = source.startsWith(QLatin1String("wifi:"));
                const QString name =
                    source == primary_ ? wifiCameraName() : deck_->displayName(source);
                cameraLabels_.insert(
                    source, wifi && !name.isEmpty() ? name + QStringLiteral(" · Wi-Fi") : model);
                if (source == primary_) {
                    settings().setValue(kKeyConnecting, false);
                    if (wifi) deck_->knownCameras().remember(source, wifiCameraName());
                }
                if (wifi) tracker_->update();  // ya guardada: aprende su MAC
                clearCameraNotice(source);
                emit cameraChanged();
            });
    connect(hub_.get(), &CameraHub::disconnected, this, [this](const QString& source) {
        cameraLabels_.remove(source);
        emit cameraChanged();
    });
    connect(hub_.get(), &CameraHub::released, this, [this](const QString& source) {
        // Si ya se volvió a conectar, su etiqueta es de la conexión nueva.
        if (!hub_->sources().contains(source)) {
            cameraLabels_.remove(source);
            clearCameraNotice(source);
        }
        emit cameraChanged();
        emit networkCamerasChanged();
    });
    connect(hub_.get(), &CameraHub::errorOccurred, this,
            [this](const QString& source, const QString& message, const QString& hint, int kind) {
                // «No hay cámara» mientras se busca no es un error: el estado ya lo dice.
                if (kind == int(CameraError::Kind::NoCamera) &&
                    hub_->state(source) != CameraState::Connected)
                    return;
                // Con varias cámaras se dice de cuál es el aviso.
                const QString shown =
                    source == primary_ || hub_->sources().size() < 2
                        ? message
                        : QStringLiteral("%1: %2").arg(deck_->displayName(source), message);
                if (kind == int(CameraError::Kind::Link)) cameraNotices_.insert(source, shown);
                setMessage(shown, hint);
            });
    recoveredTimer_.setSingleShot(true);
    recoveredTimer_.setInterval(kRecoveredNoticeMs);
    connect(&recoveredTimer_, &QTimer::timeout, this, &AppController::pendingChanged);
    connect(hub_.get(), &CameraHub::pendingChanged, this, [this](int count) {
        if (count > 0 && pendingPhotos_ == 0) {
            diskMessage_ = message_;
            recoveredTimer_.stop();
        }
        // Al vaciarse la cola se quita solo el aviso de disco, no otros. Si el
        // aviso cambió (p. ej. «no se pudieron guardar» al parar), no se guardaron.
        if (count == 0 && pendingPhotos_ > 0 && message_ == diskMessage_) {
            setMessage({}, {});
            recoveredTimer_.start();
        }
        pendingPhotos_ = count;
        emit pendingChanged();
    });
    connect(hub_.get(), &CameraHub::photoSaved, this,
            [this](const QString& source, const QString& path, const QDateTime& capturedAt) {
                clearCameraNotice(source);  // si llegan fotos, la conexión funciona
                onPhotoSaved(source, path, capturedAt);
            });
    connect(hub_.get(), &CameraHub::allReleased, this, [this] {
        if (!restartPending_) return;
        restartPending_ = false;
        attachCamera(effectiveSource());
    });
}

void AppController::clearCameraNotice(const QString& source) {
    const QString notice = cameraNotices_.take(source);
    if (!notice.isEmpty() && message_ == notice) setMessage({}, {});
}

void AppController::capture() {
    const QString target = deck_->shooter();  // la elegida para disparar, o la principal
    if (target.isEmpty()) return;
    if (!opened_) {
        setMessage(QStringLiteral("Abre una sesión antes de disparar"), {});
        return;
    }
    hub_->capture(target);
}

void AppController::createDeck() {
    CameraDeck::Primary primary{
        [this] { return primary_; }, [this](const QString& source) { connectPrimary(source); },
        [this] {
            releasedByUser_ = true;
            releasePrimary();
        },
        [this] { return networkCameras(); },
        [this](const QString& message, const QString& hint) { setMessage(message, hint); }};
    deck_ = std::make_unique<CameraDeck>(hub_.get(), settings_, std::move(primary));
    // Las listas de cámaras cambian también cuando alguna aparece o se va de la red.
    connect(this, &AppController::networkCamerasChanged, deck_.get(), &CameraDeck::changed);
    connect(this, &AppController::messageChanged, this, &AppController::homeMessageChanged);
    connect(deck_.get(), &CameraDeck::changed, this, &AppController::homeMessageChanged);
    tracker_ = std::make_unique<WifiCameraTracker>(
        &discovery_, &deck_->knownCameras(),
        [this](const QString& from, const QString& to) { onCameraMoved(from, to); });
    // De una sola cámara a «Mis cámaras»: la elegida sigue conectándose sola.
    const auto p = profiles_->active();
    deck_->knownCameras().migrate(
        cameraSource(), p ? p->autoConnect : settings_->value(kKeyAutoConnect, true).toBool());
}

void AppController::connectPrimary(const QString& source) {
    if (source == QLatin1String("mock")) {
        settings().setValue(kKeyDemo, true);
    } else {
        settings().setValue(kKeyDemo, false);
        if (source.startsWith(QLatin1String("wifi:")))
            settings().setValue(kKeyWifiName, deck_->displayName(source));
        settings().setValue(kKeySource, source);
    }
    emit settingsChanged();
    emit networkCamerasChanged();
    updateDestination();
    startCamera();
}

void AppController::onCameraMoved(const QString& from, const QString& to) {
    const auto live = [this](const QString& source) {
        const CameraState state = hub_->state(source);
        return state == CameraState::Connected || state == CameraState::Unresponsive;
    };
    if (cameraSource() == from) {
        // La principal: se sigue con ella en su IP nueva, salvo que ya conteste.
        settings().setValue(kKeySource, to);
        if (primary_ == from && !live(from)) {
            releasePrimary();
            startCamera();
        } else if (waitingForCamera_ && primary_.isEmpty()) {
            startCamera();
        }
        emit settingsChanged();
    } else if (hub_->sources().contains(from) && !live(from)) {
        // Otra cámara conectada a mano: se suelta la IP vieja y se pide la nueva.
        deck_->release(from);
        if (!CameraLocator::isWaiting(to)) deck_->connectManually(to);
    }
    emit networkCamerasChanged();
}

bool AppController::messageAboutLink() const {
    return !message_.isEmpty() && std::find(cameraNotices_.cbegin(), cameraNotices_.cend(),
                                            message_) != cameraNotices_.cend();
}

bool AppController::homeMessageVisible() const {
    if (message_.isEmpty()) return false;
    for (auto it = cameraNotices_.cbegin(); it != cameraNotices_.cend(); ++it)
        if (it.value() == message_) return deck_->isListed(it.key());
    return true;
}

}  // namespace tetherstudio

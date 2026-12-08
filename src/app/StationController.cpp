#include "app/StationController.h"

#include <QColor>
#include <QCoreApplication>
#include <QSysInfo>
#include <QUuid>

#include "core/network/StudioKey.h"
#include "core/network/TailnetPeers.h"

namespace tetherstudio {

namespace {

const QString kKeyStationId = QStringLiteral("sync/stationId");
const QString kKeyName = QStringLiteral("station/name");
const QString kKeyColor = QStringLiteral("station/color");
const QString kDefaultColor = QStringLiteral("#6b93c4");  // «Azul» de la paleta

QString cleanName(const QString& name) { return name.trimmed().left(StationController::kMaxNameLength); }

QString cleanColor(const QString& color) {
    const QColor c = QColor::fromString(color.trimmed());
    return c.isValid() ? c.name(QColor::HexRgb) : QString();
}

}  // namespace

// El id se crea una vez y se guarda enseguida: si cambiara entre arranques, los
// cambios de sync.json parecerían de otro equipo.
StationController::StationController(QSettings* settings, QObject* parent)
    : QObject(parent), settings_(settings) {
    stationId_ = settings_->value(kKeyStationId).toString();
    if (QUuid::fromString(stationId_).isNull()) {
        stationId_ = QUuid::createUuid().toString(QUuid::WithoutBraces);
        settings_->setValue(kKeyStationId, stationId_);
    }
    // La clave también se crea una vez: los otros puestos la pegan desde aquí.
    key_ = StudioKey::load(*settings_);
    if (key_.isEmpty()) {
        (void)StudioKey::save(*settings_, StudioKey::generate());
        key_ = StudioKey::load(*settings_);
    }
    pollTimer_.setInterval(kPollMs);
    connect(&pollTimer_, &QTimer::timeout, this, &StationController::refresh);
    connect(this, &StationController::changed, this, [this] { server_.setStation(selfStation()); });
    server_.setStation(selfStation());
    server_.setPeers([this] { return onlineListings(); });
    // Marcas que otro puesto manda para una sesión que también está aquí.
    connect(&server_, &PeerServer::changesReceived, &share_, &ShareController::mergeRemote);
    connect(this, &StationController::peersChanged, this, &StationController::updateFollowSources);
    connect(&server_, &PeerServer::handoffReceived, this, &StationController::onHandoffReceived);
    // El nombre de la sesión y del puesto salen de los vecinos.
    connect(this, &StationController::peersChanged, this, [this] {
        if (!handoff_.sessionId.isEmpty()) emit handoffChanged();
    });
    // El arranque espera al bucle de eventos: quien crea el controlador elige antes
    // el modo prueba o el almacén.
    QMetaObject::invokeMethod(this, [this] { if (sharing()) refresh(); }, Qt::QueuedConnection);
}

StationController::~StationController() = default;

QString StationController::name() const {
    const QString saved = cleanName(settings_->value(kKeyName).toString());
    return saved.isEmpty() ? QSysInfo::machineHostName() : saved;
}

void StationController::setName(const QString& name) {
    const QString clean = cleanName(name);
    if (clean.isEmpty() || clean == this->name()) return;
    settings_->setValue(kKeyName, clean);
    emit changed();
}

QString StationController::color() const {
    const QString saved = cleanColor(settings_->value(kKeyColor).toString());
    return saved.isEmpty() ? kDefaultColor : saved;
}

void StationController::setColor(const QString& color) {
    const QString clean = cleanColor(color);
    if (clean.isEmpty() || clean == this->color()) return;
    settings_->setValue(kKeyColor, clean);
    emit changed();
}

}  // namespace tetherstudio

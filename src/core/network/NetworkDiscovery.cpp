#include "core/network/NetworkDiscovery.h"

#include <QHostAddress>
#include <QNetworkAccessManager>
#include <QNetworkDatagram>
#include <QNetworkInterface>
#include <QNetworkReply>
#include <QProcess>
#include <QRegularExpression>
#include <QTimer>
#include <QUdpSocket>
#include <QUrl>
#include <algorithm>

#include "core/network/CameraLocator.h"
#include "core/util/Log.h"

#if defined(Q_OS_WIN)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace tetherstudio {

namespace {

const QHostAddress kSsdpGroup(QStringLiteral("239.255.255.250"));
constexpr quint16 kSsdpPort = 1900;
constexpr qint64 kMaxDescriptionBytes = 64 * 1024;
constexpr int kDescriptionTimeoutMs = 3000;
constexpr int kMacLookupTimeoutMs = 3000;

QString xmlField(const QString& xml, const QString& tag) {
    const QRegularExpression re(QStringLiteral("<%1>([^<]*)</%1>").arg(tag));
    const auto m = re.match(xml);
    if (!m.hasMatch()) return {};
    QString v = m.captured(1).trimmed();
    v.replace(QStringLiteral("&amp;"), QStringLiteral("&"));
    v.replace(QStringLiteral("&#39;"), QStringLiteral("'"));
    v.replace(QStringLiteral("&quot;"), QStringLiteral("\""));
    return v.left(80);  // texto de la red: acotado
}

// Redes por las que preguntar: activas, con multidifusión e IPv4, sin la local ni
// los túneles punto a punto (Tailscale, VPN), por donde no hay cámaras.
QList<QNetworkInterface> searchInterfaces() {
    QList<QNetworkInterface> out;
    for (const QNetworkInterface& iface : QNetworkInterface::allInterfaces()) {
        const auto f = iface.flags();
        if (!f.testFlag(QNetworkInterface::IsUp) || !f.testFlag(QNetworkInterface::IsRunning) ||
            !f.testFlag(QNetworkInterface::CanMulticast) ||
            f.testFlag(QNetworkInterface::IsLoopBack) ||
            f.testFlag(QNetworkInterface::IsPointToPoint))
            continue;
        const auto entries = iface.addressEntries();
        if (std::any_of(entries.cbegin(), entries.cend(), [](const QNetworkAddressEntry& e) {
                return e.ip().protocol() == QAbstractSocket::IPv4Protocol;
            }))
            out << iface;
    }
    return out;
}

}  // namespace

NetworkDiscovery::NetworkDiscovery(QObject* parent) : QObject(parent) {}

NetworkDiscovery::~NetworkDiscovery() { stop(); }

NetworkDiscovery::Announcement NetworkDiscovery::parseSsdp(const QByteArray& message) {
    Announcement a;
    const QList<QByteArray> lines = message.split('\n');
    for (qsizetype i = 1; i < lines.size(); ++i) {
        const QByteArray line = lines.at(i).trimmed();
        const qsizetype colon = line.indexOf(':');
        if (colon <= 0) continue;
        const QByteArray key = line.left(colon).trimmed().toUpper();
        const QString value = QString::fromUtf8(line.mid(colon + 1)).trimmed();
        if (key == "SERVER")
            a.server = value;
        else if (key == "ST" || key == "NT")
            a.searchTarget = value;
        else if (key == "LOCATION")
            a.location = value;
        else if (key == "USN")
            a.usn = value;
    }
    return a;
}

bool NetworkDiscovery::looksLikeCamera(const Announcement& a) {
    // «DigitalImaging» es el servicio de cámara que anuncian por UPnP; el SERVER
    // de las cámaras lo repite («…ImagingDevice/1.0»).
    return a.searchTarget.contains(QLatin1String("DigitalImaging"), Qt::CaseInsensitive) ||
           a.server.contains(QLatin1String("ImagingDevice"), Qt::CaseInsensitive);
}

NetworkDiscovery::Description NetworkDiscovery::parseDescription(const QByteArray& xml) {
    const QString text = QString::fromUtf8(xml.left(kMaxDescriptionBytes));
    return {xmlField(text, QStringLiteral("friendlyName")),
            xmlField(text, QStringLiteral("manufacturer")),
            xmlField(text, QStringLiteral("modelName")),
            camera_identity::udnFromUsn(xmlField(text, QStringLiteral("UDN")))};
}

void NetworkDiscovery::ingest(const QString& ip, const Announcement& a, const QDateTime& now) {
    if (!looksLikeCamera(a)) return;
    const bool isNew = !cameras_.contains(ip);
    NetworkCamera& c = cameras_[ip];
    c.ip = ip;
    c.lastSeen = now;
    if (c.name.isEmpty()) c.name = QStringLiteral("Cámara en %1").arg(ip);
    const QString udn = camera_identity::udnFromUsn(a.usn);
    const bool newUdn = !udn.isEmpty() && c.udn != udn;
    if (newUdn) c.udn = udn;
    if (isNew) {
        qCInfo(lcCamera) << "cámara en la red:" << ip << a.server << c.udn;
        emit camerasChanged();
    } else if (newUdn) {
        emit camerasChanged();
    }
    if (!a.location.isEmpty() && described_.value(ip) != a.location)
        fetchDescription(ip, a.location);
}

void NetworkDiscovery::describe(const QString& ip, const Description& d) {
    auto it = cameras_.find(ip);
    if (it == cameras_.end()) return;
    const QString name = d.friendlyName.isEmpty() ? d.modelName : d.friendlyName;
    bool changed = false;
    if (!name.isEmpty() && (it->name != name || it->manufacturer != d.manufacturer)) {
        it->name = name;
        it->manufacturer = d.manufacturer;
        changed = true;
    }
    if (!d.udn.isEmpty() && it->udn != d.udn) {
        it->udn = d.udn;
        changed = true;
    }
    if (changed) emit camerasChanged();
}

void NetworkDiscovery::setMac(const QString& ip, const QString& mac) {
    auto it = cameras_.find(ip);
    const QString clean = camera_identity::normalizeMac(mac);
    if (it == cameras_.end() || clean.isEmpty() || it->mac == clean) return;
    it->mac = clean;
    qCInfo(lcCamera).noquote() << "cámara en" << ip << "con MAC" << clean;
    emit camerasChanged();
}

void NetworkDiscovery::expire(const QDateTime& now, int maxAgeSecs) {
    bool changed = false;
    for (auto it = cameras_.begin(); it != cameras_.end();) {
        if (it->lastSeen.secsTo(now) > maxAgeSecs) {
            described_.remove(it.key());
            it = cameras_.erase(it);
            changed = true;
        } else {
            ++it;
        }
    }
    if (changed) emit camerasChanged();
}

QVector<NetworkCamera> NetworkDiscovery::cameras() const {
    QVector<NetworkCamera> out(cameras_.cbegin(), cameras_.cend());
    std::sort(out.begin(), out.end(),
              [](const NetworkCamera& a, const NetworkCamera& b) { return a.ip < b.ip; });
    return out;
}

void NetworkDiscovery::start() {
    if (running_) return;
    running_ = true;
    if (!http_) http_ = new QNetworkAccessManager(this);

    searchSocket_ = new QUdpSocket(this);
    searchSocket_->bind(QHostAddress::AnyIPv4, 0);
    connect(searchSocket_, &QUdpSocket::readyRead, this, &NetworkDiscovery::readSearchReplies);

    notifySocket_ = new QUdpSocket(this);
    if (notifySocket_->bind(QHostAddress::AnyIPv4, kSsdpPort,
                            QUdpSocket::ShareAddress | QUdpSocket::ReuseAddressHint)) {
        for (const QNetworkInterface& iface : searchInterfaces())
            notifySocket_->joinMulticastGroup(kSsdpGroup, iface);
        connect(notifySocket_, &QUdpSocket::readyRead, this, &NetworkDiscovery::readNotifies);
    } else {
        qCWarning(lcCamera) << "no se pueden escuchar avisos SSDP:" << notifySocket_->errorString();
    }

    timer_ = new QTimer(this);
    connect(timer_, &QTimer::timeout, this, [this] {
        expire(QDateTime::currentDateTimeUtc());
        search();
    });
    timer_->start(kSearchEveryMs);
    search();
}

void NetworkDiscovery::rescan() {
    if (!cameras_.isEmpty()) {
        cameras_.clear();
        described_.clear();
        emit camerasChanged();
    }
    search();
}

void NetworkDiscovery::stop() {
    if (!running_) return;
    running_ = false;
    delete timer_;
    timer_ = nullptr;
    delete searchSocket_;
    searchSocket_ = nullptr;
    delete notifySocket_;
    notifySocket_ = nullptr;
}

void NetworkDiscovery::search() {
    if (!searchSocket_) return;
    static const QByteArray request =
        "M-SEARCH * HTTP/1.1\r\nHOST: 239.255.255.250:1900\r\nMAN: \"ssdp:discover\"\r\n"
        "MX: 2\r\nST: ssdp:all\r\n\r\n";
    // Por cada red del equipo, no solo por la principal: con cable y Wi-Fi a la vez,
    // Tailscale o una VPN, la pregunta salía por otra y la cámara no se enteraba.
    int sent = 0;
    for (const QNetworkInterface& iface : searchInterfaces()) {
        searchSocket_->setMulticastInterface(iface);
        if (searchSocket_->writeDatagram(request, kSsdpGroup, kSsdpPort) > 0) ++sent;
    }
    if (sent == 0) searchSocket_->writeDatagram(request, kSsdpGroup, kSsdpPort);
}

void NetworkDiscovery::readSearchReplies() {
    while (searchSocket_ && searchSocket_->hasPendingDatagrams()) {
        const QNetworkDatagram dg = searchSocket_->receiveDatagram(8192);
        handle(QHostAddress(dg.senderAddress().toIPv4Address()).toString(), dg.data());
    }
}

void NetworkDiscovery::readNotifies() {
    while (notifySocket_ && notifySocket_->hasPendingDatagrams()) {
        const QNetworkDatagram dg = notifySocket_->receiveDatagram(8192);
        if (dg.data().startsWith("NOTIFY"))
            handle(QHostAddress(dg.senderAddress().toIPv4Address()).toString(), dg.data());
    }
}

void NetworkDiscovery::handle(const QString& ip, const QByteArray& data) {
    if (ip.isEmpty() || ip == QLatin1String("0.0.0.0")) return;
    ingest(ip, parseSsdp(data), QDateTime::currentDateTimeUtc());
}

void NetworkDiscovery::fetchDescription(const QString& ip, const QString& location) {
    // Solo se lee la descripción si la sirve el mismo equipo que se anunció.
    const QUrl url(location);
    if (!http_ || url.scheme() != QLatin1String("http") || url.host() != ip) return;  // sin start()
    described_.insert(ip, location);
    QNetworkRequest request(url);
    request.setTransferTimeout(kDescriptionTimeoutMs);
    QNetworkReply* reply = http_->get(request);
    connect(reply, &QNetworkReply::finished, this, [this, reply, ip] {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            described_.remove(ip);  // se reintenta con el próximo anuncio
            return;
        }
        describe(ip, parseDescription(reply->read(kMaxDescriptionBytes)));
        // Tras hablar con ella por HTTP, el sistema ya tiene su MAC en la tabla.
        if (cameras_.contains(ip) && cameras_.value(ip).mac.isEmpty()) lookupMac(ip);
    });
}

void NetworkDiscovery::lookupMac(const QString& ip) {
    if (macLookups_.contains(ip)) return;
    const QStringList command = camera_identity::neighbourCommand(ip);
    macLookups_.insert(ip);
    auto* proc = new QProcess(this);
#if defined(Q_OS_WIN)
    // Sin ventana de consola que aparezca y desaparezca.
    proc->setCreateProcessArgumentsModifier(
        [](QProcess::CreateProcessArguments* args) { args->flags |= CREATE_NO_WINDOW; });
#endif
    QTimer::singleShot(kMacLookupTimeoutMs, proc, [proc] { proc->kill(); });
    connect(proc, &QProcess::finished, this, [this, proc, ip] {
        proc->deleteLater();
        macLookups_.remove(ip);
        const QString mac = camera_identity::macFromNeighbourTable(
            QString::fromLocal8Bit(proc->readAllStandardOutput()), ip);
        if (mac.isEmpty())
            qCInfo(lcCamera).noquote() << "sin MAC para" << ip << "en la tabla del sistema";
        setMac(ip, mac);
    });
    connect(proc, &QProcess::errorOccurred, this, [this, proc, ip](QProcess::ProcessError e) {
        if (e != QProcess::FailedToStart) return;  // el resto llega por finished
        proc->deleteLater();
        macLookups_.remove(ip);
        qCWarning(lcCamera).noquote() << "no se pudo leer la MAC:" << proc->errorString();
    });
    proc->start(command.first(), command.mid(1));
}

}  // namespace tetherstudio

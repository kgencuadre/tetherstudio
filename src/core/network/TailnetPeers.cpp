#include "core/network/TailnetPeers.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QTimer>
#include <algorithm>

#include "core/network/PeerProtocol.h"
#include "core/network/Taildrop.h"
#include "core/network/TailscaleProcess.h"
#include "core/util/Log.h"

namespace tetherstudio {

namespace {

constexpr int kStatusTimeoutMs = 10'000;

/// Primera IPv4 del rango de Tailscale en «TailscaleIPs»; nula si no hay.
QHostAddress tailnetAddressOf(const QJsonObject& node) {
    for (const QJsonValue& ip : node.value(QStringLiteral("TailscaleIPs")).toArray())
        if (const QHostAddress address(ip.toString()); TailnetPeers::isTailnetAddress(address))
            return address;
    return {};
}

QString shortName(const QJsonObject& node) {
    // MagicDNS: «imac-kevin.tail1.ts.net.» → «imac-kevin».
    const QString name =
        node.value(QStringLiteral("DNSName")).toString().section(QLatin1Char('.'), 0, 0);
    return name.isEmpty() ? node.value(QStringLiteral("HostName")).toString() : name;
}

}  // namespace

TailnetPeers::TailnetPeers(QString cli, QObject* parent)
    : QObject(parent), cli_(cli.isEmpty() ? Taildrop::locateCli() : std::move(cli)) {}

TailnetPeers::~TailnetPeers() {
    if (!proc_) return;
    proc_->disconnect(this);
    proc_->kill();
    proc_->waitForFinished(1000);
}

bool TailnetPeers::isTailnetAddress(const QHostAddress& address) {
    return PeerProtocol::isTailnetAddress(address);
}

Result<Tailnet> TailnetPeers::parse(const QByteArray& json) {
    const QJsonDocument doc = QJsonDocument::fromJson(json);
    if (!doc.isObject()) return fail(tr("Tailscale no responde"));
    if (Taildrop::isStopped(json))
        return fail(tr("Tailscale está desconectado: ábrelo y conéctate a la red del estudio"));
    const QJsonObject self = doc.object().value(QStringLiteral("Self")).toObject();
    Tailnet net;
    net.selfAddress = tailnetAddressOf(self);
    if (net.selfAddress.isNull()) return fail(tr("Este equipo no tiene dirección de Tailscale"));
    net.selfName = shortName(self);
    const QJsonObject peers = doc.object().value(QStringLiteral("Peer")).toObject();
    for (auto it = peers.begin(); it != peers.end(); ++it) {
        const QJsonObject p = it.value().toObject();
        Tailnet::Peer peer;
        peer.name = shortName(p);
        peer.address = tailnetAddressOf(p);
        // Un equipo compartido desde otra red no es un puesto: no recibe la clave.
        if (!p.value(QStringLiteral("Online")).toBool() || peer.address.isNull() ||
            p.value(QStringLiteral("ShareeNode")).toBool() || !Taildrop::isValidDevice(peer.name))
            continue;
        peer.label = p.value(QStringLiteral("HostName")).toString();
        if (peer.label.isEmpty()) peer.label = peer.name;
        peer.os = p.value(QStringLiteral("OS")).toString();
        net.peers << peer;
    }
    std::sort(net.peers.begin(), net.peers.end(), [](const auto& a, const auto& b) {
        return a.name.compare(b.name, Qt::CaseInsensitive) < 0;
    });
    return net;
}

void TailnetPeers::finish(Tailnet tailnet, const QString& error) {
    tailnet_ = std::move(tailnet);
    if (!error.isEmpty()) qCWarning(lcApp).noquote() << "Tailnet:" << error;
    emit updated(error);
}

void TailnetPeers::refresh() {
    if (proc_) return;  // ya se está leyendo
    if (cli_.isEmpty()) {
        QTimer::singleShot(0, this, [this] { finish({}, Taildrop::notInstalledMessage()); });
        return;
    }
    QProcess* proc = prepareTailscaleProcess(
        cli_, {QStringLiteral("status"), QStringLiteral("--json")}, kStatusTimeoutMs, this);
    proc_ = proc;
    connect(proc, &QProcess::errorOccurred, this, [this, proc](QProcess::ProcessError e) {
        if (e != QProcess::FailedToStart) return;  // el resto llega por finished
        proc_.clear();
        proc->deleteLater();
        finish({}, Taildrop::notInstalledMessage());
    });
    connect(proc, &QProcess::finished, this, [this, proc](int code, QProcess::ExitStatus status) {
        proc_.clear();
        proc->deleteLater();
        if (status != QProcess::NormalExit || code != 0) {
            finish({}, tr("Tailscale no responde"));
            return;
        }
        auto net = parse(proc->readAllStandardOutput());
        if (!net) {
            finish({}, net.error());
            return;
        }
        finish(std::move(*net), {});
    });
    proc->start();
}

}  // namespace tetherstudio

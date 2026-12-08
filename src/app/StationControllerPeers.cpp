#include <QBuffer>
#include <QCoreApplication>
#include <QLocale>

#include <algorithm>

#include "app/StationController.h"
#include "app/StudioSessionList.h"
#include "core/network/MobileLink.h"
#include "core/network/PeerClient.h"
#include "core/network/StudioKey.h"
#include "core/network/TailnetPeers.h"

// La parte de StationController que comparte con el estudio: el servicio de puesto
// y la consulta periódica a los vecinos.

namespace tetherstudio {

namespace {

const QString kKeySharing = QStringLiteral("studio/share");

}  // namespace

bool StationController::sharing() const { return settings_->value(kKeySharing, false).toBool(); }

void StationController::setSharing(bool on) {
    if (on == sharing()) return;
    settings_->setValue(kKeySharing, on);
    if (on)
        refresh();
    else
        stopSharing();
    emit sharingChanged();
}

bool StationController::pasteKey(const QString& text) {
    if (!StudioKey::isValid(text) || !StudioKey::save(*settings_, text)) return false;
    key_ = StudioKey::load(*settings_);
    // Con otra clave el servicio vuelve a empezar y los vecinos se preguntan de nuevo.
    server_.stop();
    if (sharing()) refresh();
    emit sharingChanged();
    return true;
}

QVariantList StationController::peers() const {
    QVariantList list;
    for (const Neighbor& n : neighbors_) {
        QVariantList sessions;
        for (const PeerSession& s : n.sessions) {
            sessions << QVariantMap{
                {QStringLiteral("id"), s.id},
                {QStringLiteral("name"), s.name},
                {QStringLiteral("date"),
                 QLocale().toString(s.createdAt.toLocalTime().date(), QLocale::ShortFormat)},
                {QStringLiteral("createdAt"), s.createdAt.toString(Qt::ISODate)},
                {QStringLiteral("photoCount"), s.photoCount},
                {QStringLiteral("here"), n.here.contains(s.id)},
            };
        }
        list << QVariantMap{
            {QStringLiteral("sessions"), sessions},
            {QStringLiteral("name"), n.online ? n.station.name : n.host},
            {QStringLiteral("host"), n.host},
            {QStringLiteral("online"), n.online},
            {QStringLiteral("color"), n.online ? n.station.color : QString()},
            {QStringLiteral("detail"), n.detail},
            {QStringLiteral("version"), n.online ? n.station.version : QString()},
        };
    }
    return list;
}

QVector<PeerListing> StationController::onlineListings() const {
    QVector<PeerListing> list;
    for (const Neighbor& n : neighbors_)
        if (n.online)
            list.append({n.station.stationId, n.station.name, n.host, n.address.toString(), n.port,
                         n.station.color});
    return list;
}

QVariantList StationController::studioSessions(const QString& query, const QString& host) const {
    return studioSessionList(peers(), query, host);
}

QString StationController::versionNotice() const {
    const QString mine = QCoreApplication::applicationVersion();
    for (const Neighbor& n : neighbors_)
        if (n.online && matchPeer(mine, n.station) == PeerMatch::TheirsNewer)
            return tr("%1 tiene la versión %2").arg(n.station.name, n.station.version);
    return {};
}

void StationController::setStore(const SessionStore& store) {
    server_.setStore(store);
    share_.setStore(store);
    store_ = store;
}

void StationController::openRemote(const QString& host, const QString& sessionId) {
    const auto n = std::ranges::find_if(neighbors_, [&host](const Neighbor& o) { return o.host == host; });
    if (n == neighbors_.end() || !n->online) {
        // Mismo camino que cualquier otro error: share_ lo entrega más tarde.
        share_.openRemote(QHostAddress(), key_, 0, sessionId);
        return;
    }
    share_.openRemote(n->address, key_, n->port, sessionId);
}

void StationController::importProfile(const QString& host, const QString& profileId) {
    const auto n = std::ranges::find_if(neighbors_, [&host](const Neighbor& o) { return o.host == host; });
    if (n == neighbors_.end() || !n->online) {
        share_.importProfile(QHostAddress(), key_, 0, profileId);
        return;
    }
    share_.importProfile(n->address, key_, n->port, profileId);
}

void StationController::handOff(const QString& host, const QString& sessionId) {
    const auto n = std::ranges::find_if(neighbors_, [&host](const Neighbor& o) { return o.host == host; });
    // Sin vecino, la dirección vacía falla igual que un puesto apagado.
    if (n == neighbors_.end()) return share_.handOff(QHostAddress(), key_, 0, sessionId, stationId_);
    share_.handOff(n->address, key_, n->port, sessionId, stationId_);
}

void StationController::onHandoffReceived(const QString& sessionId, const QString& from) {
    handoff_ = PeerHandoff{sessionId, from};
    emit handoffChanged();
    refresh();  // trae la lista de sesiones del otro puesto, ya con esta cerrada
}

const StationController::Neighbor* StationController::neighborOf(const QString& stationId) const {
    const auto n = std::ranges::find_if(neighbors_, [&stationId](const Neighbor& o) {
        return o.online && o.station.stationId == stationId;
    });
    return n == neighbors_.end() ? nullptr : &*n;
}

QVariantMap StationController::handoff() const {
    if (handoff_.sessionId.isEmpty()) return {};
    QVariantMap map{{QStringLiteral("sessionId"), handoff_.sessionId}};
    const Neighbor* n = neighborOf(handoff_.from);
    if (!n) return map;
    map.insert(QStringLiteral("from"), n->station.name);
    map.insert(QStringLiteral("host"), n->host);
    const auto s = std::ranges::find_if(n->sessions, [this](const PeerSession& o) {
        return o.id == handoff_.sessionId;
    });
    if (s != n->sessions.end()) map.insert(QStringLiteral("name"), s->name);
    return map;
}

void StationController::openHandoff() {
    if (handoff_.sessionId.isEmpty()) return;
    const Neighbor* n = neighborOf(handoff_.from);
    const QString host = n ? n->host : QString();
    const QString sessionId = handoff_.sessionId;
    dismissHandoff();
    openRemote(host, sessionId);
}

void StationController::dismissHandoff() {
    if (handoff_.sessionId.isEmpty()) return;
    handoff_ = {};
    emit handoffChanged();
}

void StationController::useLocalTest(quint16 port, const QVector<quint16>& neighborPorts) {
    localTest_ = LocalTest{port, neighborPorts};
    server_.stop();
}

PeerStation StationController::selfStation() const {
    return {stationId_, name(), color(), QCoreApplication::applicationVersion()};
}

void StationController::setShareState(const QString& state, const QString& detail) {
    if (state == shareState_ && detail == shareDetail_) return;
    shareState_ = state;
    shareDetail_ = detail;
    emit sharingChanged();
}

QString StationController::mobileLink() const {
    if (shareState_ != QStringLiteral("on")) return {};
    MobileLink link;
    link.key = key_;
    if (localTest_) {
        link.host = QStringLiteral("localhost");  // modo prueba: sin Tailscale
    } else if (tailnet_) {
        link.host = tailnet_->tailnet().selfName;
        link.ip = tailnet_->tailnet().selfAddress;
    }
    return link.toUrl();
}

QString StationController::mobileQr() const {
    const QImage qr = MobileLink::qrImage(mobileLink(), kMobileQrScale);
    if (qr.isNull()) return {};
    QByteArray png;
    QBuffer buffer(&png);
    if (!buffer.open(QIODevice::WriteOnly) || !qr.save(&buffer, "PNG")) return {};
    return QStringLiteral("data:image/png;base64,") + QString::fromLatin1(png.toBase64());
}

void StationController::refresh() {
    if (!sharing()) return;
    pollTimer_.start();
    if (localTest_) {
        QVector<Neighbor> neighbors;
        for (quint16 port : localTest_->neighborPorts) {
            Neighbor n;
            n.address = QHostAddress(QHostAddress::LocalHost);
            n.port = port;
            n.host = QStringLiteral("127.0.0.1:%1").arg(port);
            neighbors << n;
        }
        serveAndPoll(QHostAddress(QHostAddress::LocalHost), std::move(neighbors));
        return;
    }
    if (!tailnet_) {
        tailnet_ = std::make_unique<TailnetPeers>();
        connect(tailnet_.get(), &TailnetPeers::updated, this, &StationController::onTailnetUpdated);
    }
    tailnet_->refresh();
}

void StationController::onTailnetUpdated(const QString& error) {
    if (!sharing()) return;
    if (!error.isEmpty()) {
        server_.stop();
        setShareState(QStringLiteral("waiting"), error);
        return;
    }
    QVector<Neighbor> neighbors;
    for (const Tailnet::Peer& peer : tailnet_->tailnet().peers) {
        Neighbor n;
        n.address = peer.address;
        n.host = peer.label.isEmpty() ? peer.name : peer.label;
        neighbors << n;
    }
    serveAndPoll(tailnet_->tailnet().selfAddress, std::move(neighbors));
}

void StationController::serveAndPoll(const QHostAddress& address, QVector<Neighbor> neighbors) {
    const quint16 port = localTest_ ? localTest_->port : PeerServer::kPort;
    if (!server_.isListening() || server_.address() != address || server_.port() != port) {
        server_.stop();
        if (const Status ok = server_.start(address, key_, port); !ok) {
            setShareState(QStringLiteral("error"), ok.error());
            return;
        }
    }
    setShareState(QStringLiteral("on"));
    // Lo que ya se sabía de cada vecino se conserva hasta que conteste de nuevo.
    for (Neighbor& n : neighbors) {
        const auto old = std::ranges::find_if(neighbors_, [&n](const Neighbor& o) {
            return o.address == n.address && o.port == n.port;
        });
        if (old == neighbors_.end()) continue;
        n.online = old->online;
        n.station = old->station;
        n.detail = old->detail;
        n.sessions = old->sessions;
        n.here = old->here;
    }
    neighbors_ = std::move(neighbors);
    ++round_;
    emit peersChanged();
    for (qsizetype i = 0; i < neighbors_.size(); ++i) ask(i);
}

void StationController::ask(qsizetype index) {
    const Neighbor& n = neighbors_.at(index);
    auto* client = new PeerClient(n.address, key_, n.port, this);
    client->setTimeout(kHelloTimeoutMs);
    client->hello([this, client, index, round = round_](Result<PeerStation> hello) {
        answer(index, round, hello);
        if (!hello || matchPeer(QCoreApplication::applicationVersion(), *hello) == PeerMatch::Incompatible) {
            client->deleteLater();
            return;
        }
        client->sessions([this, client, index, round](Result<QVector<PeerSession>> list) {
            client->deleteLater();
            answerSessions(index, round, list);
        });
    });
}

void StationController::answer(qsizetype index, quint64 round, const Result<PeerStation>& hello) {
    if (round != round_ || index >= neighbors_.size()) return;
    Neighbor updated = neighbors_.at(index);
    // Con otro protocolo no se comparte nada, aunque conteste: se dice por qué.
    const bool incompatible =
        hello && matchPeer(QCoreApplication::applicationVersion(), *hello) == PeerMatch::Incompatible;
    updated.online = hello.has_value() && !incompatible;
    updated.station = updated.online ? *hello : PeerStation{};
    updated.detail = !hello ? hello.error()
                     : incompatible
                         ? tr("Habla otra versión del protocolo de puesto (%1; este puesto, %2): "
                              "instala la misma versión de la app en los dos para compartir.")
                               .arg(hello->protocol).arg(kPeerProtocol)
                         : QString();
    if (!updated.online) {
        updated.sessions.clear();
        updated.here.clear();
    }
    neighbors_[index] = std::move(updated);
    emit peersChanged();
}

void StationController::answerSessions(qsizetype index, quint64 round,
                                       const Result<QVector<PeerSession>>& list) {
    // Si la lista falla se queda la anterior: sigue en línea (contestó hello).
    if (round != round_ || index >= neighbors_.size() || !list) return;
    Neighbor updated = neighbors_.at(index);
    updated.sessions = *list;
    updated.here.clear();
    if (store_) {
        for (const SessionSummary& mine : store_->list())
            updated.here.insert(mine.id);
    }
    neighbors_[index] = std::move(updated);
    emit peersChanged();
}

void StationController::updateFollowSources() {
    QVector<ShareController::FollowSource> sources;
    for (const Neighbor& n : neighbors_) {
        if (!n.online) continue;
        QSet<QString> ids;
        for (const PeerSession& s : n.sessions) ids.insert(s.id);
        sources.append({n.address, n.port, std::move(ids)});
    }
    share_.setFollowSources(key_, std::move(sources));
}

void StationController::stopSharing() {
    pollTimer_.stop();
    server_.stop();
    ++round_;
    neighbors_.clear();
    setShareState(QStringLiteral("off"));
    emit peersChanged();
}

}  // namespace tetherstudio

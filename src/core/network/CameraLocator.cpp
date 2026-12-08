#include "core/network/CameraLocator.h"

#include <QRegularExpression>

namespace tetherstudio {

namespace {

const QString kWifiPrefix = QStringLiteral("wifi:");
const QString kWaitingPrefix = QStringLiteral("wifi:@");
constexpr int kMacBytes = 6;

// La IP de un origen «wifi:<ip>»; vacío para USB y para las que se buscan.
QString ipOf(const QString& source) {
    if (!source.startsWith(kWifiPrefix) || CameraLocator::isWaiting(source)) return {};
    return source.mid(kWifiPrefix.size());
}

// La vista más reciente de ese aparato, o nullptr.
const CameraLocator::Seen* newestSighting(const CameraIdentity& id,
                                          const QVector<CameraLocator::Seen>& seen) {
    const CameraLocator::Seen* best = nullptr;
    for (const CameraLocator::Seen& s : seen)
        if (id.sameDevice(s.id) && (!best || s.lastSeen > best->lastSeen)) best = &s;
    return best;
}

}  // namespace

bool CameraIdentity::sameDevice(const CameraIdentity& other) const {
    if (!mac.isEmpty() && !other.mac.isEmpty()) return mac == other.mac;
    return !udn.isEmpty() && udn == other.udn;
}

CameraIdentity CameraIdentity::fromText(const QString& text) {
    return {camera_identity::normalizeMac(text.section(QLatin1Char('|'), 0, 0)),
            text.section(QLatin1Char('|'), 1, 1).trimmed()};
}

namespace camera_identity {

QString normalizeMac(const QString& raw) {
    const QStringList parts = raw.trimmed().split(QRegularExpression(QStringLiteral("[:-]")));
    if (parts.size() != kMacBytes) return {};
    QStringList bytes;
    for (const QString& part : parts) {
        bool ok = false;
        const int value = part.toInt(&ok, 16);
        if (!ok || part.isEmpty() || part.size() > 2 || value < 0 || value > 0xff) return {};
        bytes << QStringLiteral("%1").arg(value, 2, 16, QLatin1Char('0'));
    }
    const QString mac = bytes.join(QLatin1Char(':'));
    if (mac == QLatin1String("00:00:00:00:00:00") || mac == QLatin1String("ff:ff:ff:ff:ff:ff"))
        return {};
    return mac;
}

QString macFromNeighbourTable(const QString& output, const QString& ip) {
    // La IP como palabra entera (o entre paréntesis en macOS): «192.168.1.12» no
    // casa con «192.168.1.128».
    const QRegularExpression ipWord(
        QStringLiteral("(^|[\\s(])%1($|[\\s)])").arg(QRegularExpression::escape(ip)));
    static const QRegularExpression macWord(
        QStringLiteral("\\b([0-9A-Fa-f]{1,2}[:-]){5}[0-9A-Fa-f]{1,2}\\b"));
    for (const QString& line : output.split(QLatin1Char('\n'))) {
        if (!ipWord.match(line).hasMatch()) continue;
        if (const auto m = macWord.match(line); m.hasMatch())
            if (QString mac = normalizeMac(m.captured(0)); !mac.isEmpty()) return mac;
    }
    return {};
}

QString udnFromUsn(const QString& usn) {
    const QString udn = usn.trimmed().section(QStringLiteral("::"), 0, 0);
    return udn.startsWith(QLatin1String("uuid:"), Qt::CaseInsensitive) && udn.size() > 5
               ? udn.left(80)  // texto de la red: acotado
               : QString();
}

QStringList neighbourCommand(const QString& ip) {
#if defined(Q_OS_WIN)
    return {QStringLiteral("arp"), QStringLiteral("-a"), ip};
#elif defined(Q_OS_MACOS)
    return {QStringLiteral("/usr/sbin/arp"), QStringLiteral("-n"), ip};
#else
    return {QStringLiteral("ip"), QStringLiteral("neigh"), QStringLiteral("show"), ip};
#endif
}

}  // namespace camera_identity

namespace CameraLocator {

QString wifiSource(const QString& ip) { return kWifiPrefix + ip; }

QString waitingSource(const CameraIdentity& id) {
    return id.isEmpty() ? QString() : kWaitingPrefix + id.key();
}

bool isWaiting(const QString& source) { return source.startsWith(kWaitingPrefix); }

QVector<Move> moves(const QVector<Known>& known, const QVector<Seen>& seen) {
    QVector<Move> out;
    for (const Known& k : known) {
        if (k.id.isEmpty() || !k.source.startsWith(kWifiPrefix)) continue;
        if (const Seen* where = newestSighting(k.id, seen)) {
            const QString target = wifiSource(where->ip);
            if (target != k.source) out.push_back({k.source, target});
            continue;
        }
        // No se la ve. Si su IP la anuncia otro aparato, esa IP ya no es suya.
        const QString ip = ipOf(k.source);
        const bool taken = std::any_of(seen.cbegin(), seen.cend(), [&](const Seen& s) {
            return s.ip == ip && !s.id.isEmpty() && !k.id.sameDevice(s.id);
        });
        if (!ip.isEmpty() && taken) out.push_back({k.source, waitingSource(k.id)});
    }
    return out;
}

}  // namespace CameraLocator

}  // namespace tetherstudio

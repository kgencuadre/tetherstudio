// tetherstudio-discover: escucha la red local y lista los dispositivos que se
// anuncian como cámaras (F5, investigación Wi-Fi).
//
//   tetherstudio-discover [--seconds N]
//
// Solo usa estándares públicos:
//  - SSDP (UPnP Device Architecture 1.1): pregunta «M-SEARCH ssdp:all» y escucha
//    los avisos NOTIFY. Si el dispositivo da una LOCATION, se lee su descripción
//    UPnP (friendlyName, manufacturer, modelName).
//  - mDNS / DNS-SD (RFC 6762 / 6763): pregunta por «_ptp._tcp.local» (PTP/IP) y
//    por la lista de servicios «_services._dns-sd._udp.local».
// No envía nada más que esas preguntas estándar.

#include <QCommandLineParser>
#include <QCoreApplication>
#include <QHostAddress>
#include <QMap>
#include <QNetworkAccessManager>
#include <QNetworkDatagram>
#include <QNetworkInterface>
#include <QNetworkReply>
#include <QRegularExpression>
#include <QSet>
#include <QTextStream>
#include <QTimer>
#include <QUdpSocket>
#include <QtEndian>

namespace {

QTextStream& out() {
    static QTextStream s(stdout);
    return s;
}

const QHostAddress kSsdpGroup(QStringLiteral("239.255.255.250"));
const QHostAddress kMdnsGroup(QStringLiteral("224.0.0.251"));
constexpr quint16 kSsdpPort = 1900;
constexpr quint16 kMdnsPort = 5353;

struct Device {
    QSet<QString> ssdp;  // ST/NT y SERVER vistos
    QSet<QString> mdns;  // nombres DNS-SD vistos
    QString location;
    QString description;  // friendlyName · manufacturer · modelName
};

QMap<QString, Device> devices;  // por IP

// --- mDNS ------------------------------------------------------------------

QByteArray mdnsQuery(const QList<QByteArray>& names) {
    QByteArray q(12, '\0');
    qToBigEndian<quint16>(quint16(names.size()), q.data() + 4);  // QDCOUNT
    for (const QByteArray& name : names) {
        for (const QByteArray& label : name.split('.')) {
            if (label.isEmpty()) continue;
            q.append(char(label.size()));
            q.append(label);
        }
        q.append('\0');
        q.append("\x00\x0c", 2);  // PTR
        q.append("\x00\x01", 2);  // IN
    }
    return q;
}

// Lee un nombre DNS con compresión (RFC 1035 §4.1.4). Devuelve vacío si es inválido.
QString readName(const QByteArray& m, int& pos, int depth = 0) {
    QStringList labels;
    int p = pos;
    bool jumped = false;
    for (int guard = 0; guard < 128 && p < m.size(); ++guard) {
        const auto len = quint8(m.at(p));
        if (len == 0) {
            if (!jumped) pos = p + 1;
            return labels.join(QLatin1Char('.'));
        }
        if ((len & 0xC0) == 0xC0) {
            if (p + 1 >= m.size() || depth > 8) return {};
            const int target = ((len & 0x3F) << 8) | quint8(m.at(p + 1));
            if (!jumped) pos = p + 2;
            jumped = true;
            int t = target;
            const QString rest = readName(m, t, depth + 1);
            if (!rest.isEmpty()) labels << rest;
            return labels.join(QLatin1Char('.'));
        }
        if (p + 1 + len > m.size()) return {};
        labels << QString::fromUtf8(m.mid(p + 1, len));
        p += 1 + len;
    }
    return {};
}

QStringList parseMdnsNames(const QByteArray& m) {
    QStringList names;
    if (m.size() < 12) return names;
    const int qd = qFromBigEndian<quint16>(m.constData() + 4);
    const int records = qFromBigEndian<quint16>(m.constData() + 6) +
                        qFromBigEndian<quint16>(m.constData() + 8) +
                        qFromBigEndian<quint16>(m.constData() + 10);
    int pos = 12;
    for (int i = 0; i < qd && pos < m.size(); ++i) {
        readName(m, pos);
        pos += 4;
    }
    for (int i = 0; i < records && pos + 10 <= m.size(); ++i) {
        const QString owner = readName(m, pos);
        if (pos + 10 > m.size()) break;
        const quint16 type = qFromBigEndian<quint16>(m.constData() + pos);
        const quint16 rdlen = qFromBigEndian<quint16>(m.constData() + pos + 8);
        const int rdata = pos + 10;
        if (!owner.isEmpty()) names << owner;
        if (type == 12 || type == 33) {  // PTR o SRV: el nombre al que apunta
            int p = type == 33 ? rdata + 6 : rdata;
            const QString target = readName(m, p);
            if (!target.isEmpty()) names << target;
        }
        pos = rdata + rdlen;
    }
    names.removeDuplicates();
    return names;
}

// --- SSDP ------------------------------------------------------------------

QMap<QString, QString> parseHeaders(const QByteArray& msg) {
    QMap<QString, QString> h;
    const QList<QByteArray> lines = msg.split('\n');
    for (int i = 1; i < lines.size(); ++i) {
        const QByteArray line = lines.at(i).trimmed();
        const qsizetype colon = line.indexOf(':');
        if (colon > 0)
            h.insert(QString::fromUtf8(line.left(colon)).toUpper(),
                     QString::fromUtf8(line.mid(colon + 1)).trimmed());
    }
    return h;
}

QString xmlField(const QString& xml, const QString& tag) {
    const QRegularExpression re(QStringLiteral("<%1>([^<]*)</%1>").arg(tag));
    const auto match = re.match(xml);
    return match.hasMatch() ? match.captured(1).trimmed() : QString();
}

QUdpSocket* joinGroup(const QHostAddress& group, quint16 port, QObject* parent) {
    auto* s = new QUdpSocket(parent);
    if (!s->bind(QHostAddress::AnyIPv4, port,
                 QUdpSocket::ShareAddress | QUdpSocket::ReuseAddressHint)) {
        out() << "  (no se pudo escuchar en el puerto " << port << ": " << s->errorString() << ")"
              << Qt::endl;
        return s;
    }
    for (const QNetworkInterface& iface : QNetworkInterface::allInterfaces()) {
        const auto flags = iface.flags();
        if (flags.testFlag(QNetworkInterface::IsUp) &&
            flags.testFlag(QNetworkInterface::CanMulticast) &&
            !flags.testFlag(QNetworkInterface::IsLoopBack))
            s->joinMulticastGroup(group, iface);
    }
    return s;
}

}  // namespace

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    QCommandLineParser parser;
    parser.setApplicationDescription(
        QStringLiteral("Lista cámaras y dispositivos que se anuncian en la red local."));
    parser.addHelpOption();
    parser.addOption({"seconds", "tiempo de escucha", "n", "12"});
    parser.process(app);
    const int seconds = std::max(3, parser.value("seconds").toInt());

    out() << "Escuchando la red " << seconds << " s (SSDP y mDNS)…" << Qt::endl;
    for (const QNetworkInterface& iface : QNetworkInterface::allInterfaces())
        for (const QNetworkAddressEntry& e : iface.addressEntries())
            if (e.ip().protocol() == QAbstractSocket::IPv4Protocol && !e.ip().isLoopback())
                out() << "  interfaz " << iface.humanReadableName() << ": " << e.ip().toString()
                      << Qt::endl;

    QNetworkAccessManager http;
    QSet<QString> fetched;

    auto noteSsdp = [&](const QHostAddress& from, const QByteArray& data) {
        const auto h = parseHeaders(data);
        Device& d = devices[from.toString()];
        for (const QString& key :
             {QStringLiteral("ST"), QStringLiteral("NT"), QStringLiteral("SERVER")})
            if (h.contains(key)) d.ssdp.insert(key + QStringLiteral(": ") + h.value(key));
        const QString location = h.value(QStringLiteral("LOCATION"));
        if (location.isEmpty() || fetched.contains(location)) return;
        // Solo se lee la descripción si está en la misma máquina que anunció (red local).
        const QUrl url(location);
        if (QHostAddress(url.host()) != from) return;
        fetched.insert(location);
        d.location = location;
        QNetworkRequest request(url);
        request.setTransferTimeout(3000);
        QNetworkReply* reply = http.get(request);
        QObject::connect(reply, &QNetworkReply::finished, reply, [reply, ip = from.toString()] {
            const QString xml = QString::fromUtf8(reply->read(64 * 1024));
            reply->deleteLater();
            const QStringList parts = {xmlField(xml, "friendlyName"), xmlField(xml, "manufacturer"),
                                       xmlField(xml, "modelName")};
            devices[ip].description =
                QStringList(parts).filter(QRegularExpression(".")).join(" · ");
        });
    };

    QUdpSocket* ssdpListen = joinGroup(kSsdpGroup, kSsdpPort, &app);
    QUdpSocket* mdns = joinGroup(kMdnsGroup, kMdnsPort, &app);
    auto* ssdpSearch = new QUdpSocket(&app);
    ssdpSearch->bind(QHostAddress::AnyIPv4, 0);

    QObject::connect(ssdpListen, &QUdpSocket::readyRead, [&] {
        while (ssdpListen->hasPendingDatagrams()) {
            const QNetworkDatagram dg = ssdpListen->receiveDatagram(8192);
            if (dg.data().startsWith("NOTIFY")) noteSsdp(dg.senderAddress(), dg.data());
        }
    });
    QObject::connect(ssdpSearch, &QUdpSocket::readyRead, [&] {
        while (ssdpSearch->hasPendingDatagrams()) {
            const QNetworkDatagram dg = ssdpSearch->receiveDatagram(8192);
            noteSsdp(dg.senderAddress(), dg.data());
        }
    });
    QObject::connect(mdns, &QUdpSocket::readyRead, [&] {
        while (mdns->hasPendingDatagrams()) {
            const QNetworkDatagram dg = mdns->receiveDatagram(9000);
            const QByteArray& m = dg.data();
            if (m.size() < 12 || !(quint8(m.at(2)) & 0x80)) continue;  // solo respuestas
            for (const QString& n : parseMdnsNames(m))
                devices[dg.senderAddress().toString()].mdns.insert(n);
        }
    });

    const QByteArray search =
        "M-SEARCH * HTTP/1.1\r\nHOST: 239.255.255.250:1900\r\nMAN: \"ssdp:discover\"\r\n"
        "MX: 2\r\nST: ssdp:all\r\n\r\n";
    const QByteArray query = mdnsQuery({"_ptp._tcp.local", "_services._dns-sd._udp.local"});
    auto ask = [&] {
        ssdpSearch->writeDatagram(search, kSsdpGroup, kSsdpPort);
        mdns->writeDatagram(query, kMdnsGroup, kMdnsPort);
    };
    ask();
    QTimer again;
    QObject::connect(&again, &QTimer::timeout, ask);
    again.start(3000);

    QTimer::singleShot(seconds * 1000, &app, [&] {
        out() << "\n" << devices.size() << " dispositivos respondieron:\n";
        for (auto it = devices.cbegin(); it != devices.cend(); ++it) {
            const Device& d = it.value();
            const bool ptp = std::any_of(d.mdns.cbegin(), d.mdns.cend(),
                                         [](const QString& n) { return n.contains("_ptp._tcp"); });
            out() << "\n● " << it.key() << (ptp ? "   ← anuncia PTP/IP" : "") << "\n";
            if (!d.description.isEmpty()) out() << "    " << d.description << "\n";
            for (const QString& s : d.ssdp) out() << "    ssdp " << s << "\n";
            for (const QString& n : d.mdns) out() << "    mdns " << n << "\n";
        }
        out() << Qt::flush;
        QCoreApplication::quit();
    });
    return app.exec();
}

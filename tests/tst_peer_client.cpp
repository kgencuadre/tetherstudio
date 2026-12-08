#include <QCryptographicHash>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTest>

#include <optional>

#include "core/network/PeerClient.h"
#include "core/network/PeerServer.h"
#include "core/network/StudioKey.h"
#include "core/session/SessionStore.h"

using namespace tetherstudio;

namespace {

constexpr int kWaitMs = 5000;

/// Servidor TCP de mentira: contesta siempre lo mismo, o nada si `answer` está
/// vacío; con `close`, cuelga después de contestar. Guarda la última petición.
class FakePeer : public QObject {
public:
    explicit FakePeer(QByteArray answer, bool close = false) : answer_(std::move(answer)) {
        server_.listen(QHostAddress::LocalHost, 0);
        connect(&server_, &QTcpServer::newConnection, this, [this, close] {
            QTcpSocket* socket = server_.nextPendingConnection();
            connect(socket, &QTcpSocket::readyRead, socket, [this, socket, close] {
                request_ += socket->readAll();
                if (answer_.isEmpty())
                    return;
                socket->write(answer_);
                if (close)
                    socket->disconnectFromHost();
            });
        });
    }
    quint16 port() const { return server_.serverPort(); }
    const QByteArray& request() const { return request_; }

private:
    QTcpServer server_;
    QByteArray answer_;
    QByteArray request_;
};

QByteArray httpOk(const QByteArray& body) {
    return "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nContent-Length: "
           + QByteArray::number(body.size()) + "\r\n\r\n" + body;
}

QByteArray json(const QJsonObject& object) {
    return QJsonDocument(object).toJson(QJsonDocument::Compact);
}

const QString kSessionId = QStringLiteral("6f1c0d2e-0000-4000-8000-000000000001");
const QString kSha = QString(64, QLatin1Char('a'));

QJsonObject goodDetail() {
    return QJsonObject{
        {QStringLiteral("session"), QJsonObject{{QStringLiteral("id"), kSessionId}}},
        {QStringLiteral("sync"), QJsonObject{}},
        {QStringLiteral("files"), QJsonArray{QJsonObject{{QStringLiteral("name"), QStringLiteral("A.JPG")},
                                                         {QStringLiteral("size"), 10},
                                                         {QStringLiteral("sha256"), kSha}}}},
    };
}

/// Mil bytes distintos, para notar cualquier desplazamiento.
QByteArray photoBytes() {
    QByteArray bytes;
    for (int i = 0; i < 1000; ++i)
        bytes.append(static_cast<char>(i % 251));
    return bytes;
}

QString shaOf(const QByteArray& bytes) {
    return QString::fromLatin1(QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex());
}

QByteArray readAll(const QString& path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

bool writeFile(const QString& path, const QByteArray& bytes) {
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size();
}

/// Espera a que la retrollamada guarde el resultado.
template <typename T>
bool waitFor(const std::optional<T>& result) {
    return QTest::qWaitFor([&] { return result.has_value(); }, kWaitMs);
}

}  // namespace

class TestPeerClient : public QObject {
    Q_OBJECT

    QString key_ = StudioKey::generate();

private slots:
    void helloAgainstTheServer() {
        PeerServer server;
        server.setStation({QStringLiteral("puesto-a"), QStringLiteral("Mac del estudio"),
                           QStringLiteral("#3366ff"), QStringLiteral("1.1.0")});
        QVERIFY(server.start(QHostAddress::LocalHost, key_, 0));
        PeerClient client(QHostAddress::LocalHost, key_, server.port());
        std::optional<Result<PeerStation>> result;
        client.hello([&](Result<PeerStation> r) { result = std::move(r); });
        QVERIFY(waitFor(result));
        QVERIFY2(*result, qPrintable(*result ? QString() : result->error()));
        QCOMPARE((*result)->stationId, QStringLiteral("puesto-a"));
        QCOMPARE((*result)->name, QStringLiteral("Mac del estudio"));
        QCOMPARE((*result)->color, QStringLiteral("#3366ff"));
        QCOMPARE((*result)->version, QStringLiteral("1.1.0"));
    }

    void peersAgainstTheServer() {
        PeerServer server;
        server.setStation({QStringLiteral("puesto-a"), QStringLiteral("Recepción"),
                           QStringLiteral("#3366ff"), QStringLiteral("1.1.0")});
        server.setPeers([] {
            return QVector<PeerListing>{{QStringLiteral("puesto-b"), QStringLiteral("Plató"),
                                         QStringLiteral("imac-plato"),
                                         QStringLiteral("100.64.0.9"), 8481,
                                         QStringLiteral("#22aa55")}};
        });
        QVERIFY(server.start(QHostAddress::LocalHost, key_, 0));
        PeerClient client(QHostAddress::LocalHost, key_, server.port());
        std::optional<Result<QVector<PeerListing>>> result;
        client.peers([&](Result<QVector<PeerListing>> r) { result = std::move(r); });
        QVERIFY(waitFor(result));
        QVERIFY2(*result, qPrintable(*result ? QString() : result->error()));
        QCOMPARE((*result)->size(), 2);
        const PeerListing& self = (*result)->at(0);
        QCOMPARE(self.stationId, QStringLiteral("puesto-a"));
        QCOMPARE(self.address, QStringLiteral("127.0.0.1"));
        QCOMPARE(self.port, server.port());
        const PeerListing& other = (*result)->at(1);
        QCOMPARE(other.name, QStringLiteral("Plató"));
        QCOMPARE(other.host, QStringLiteral("imac-plato"));
        QCOMPARE(other.address, QStringLiteral("100.64.0.9"));
        QCOMPARE(other.port, quint16(8481));
        QCOMPARE(other.color, QStringLiteral("#22aa55"));
    }

    void wrongKeyIsAnError() {
        PeerServer server;
        server.setStation({QStringLiteral("puesto-a"), {}, {}, {}});
        QVERIFY(server.start(QHostAddress::LocalHost, key_, 0));
        PeerClient client(QHostAddress::LocalHost, StudioKey::generate(), server.port());
        std::optional<Result<PeerStation>> result;
        client.hello([&](Result<PeerStation> r) { result = std::move(r); });
        QVERIFY(waitFor(result));
        QVERIFY(!*result);
        QVERIFY2(result->error().contains(QStringLiteral("clave")), qPrintable(result->error()));
    }

    void sessionsAndDetailAgainstTheServer() {
        QTemporaryDir root;
        SessionStore store(root.path());
        auto ana = store.create(QStringLiteral("Ana"), QDateTime::currentDateTimeUtc());
        QVERIFY(ana);
        ana->session.addPhoto(QStringLiteral("A.JPG"), QDateTime::currentDateTimeUtc());
        QVERIFY(store.save(*ana));
        QFile file(ana->photoPath(QStringLiteral("A.JPG")));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("foto");
        file.close();
        PeerServer server;
        server.setStore(store);
        QVERIFY(server.start(QHostAddress::LocalHost, key_, 0));
        PeerClient client(QHostAddress::LocalHost, key_, server.port());

        std::optional<Result<QVector<PeerSession>>> list;
        client.sessions([&](Result<QVector<PeerSession>> r) { list = std::move(r); });
        QVERIFY(waitFor(list));
        QVERIFY2(*list, qPrintable(*list ? QString() : list->error()));
        QCOMPARE((*list)->size(), 1);
        QCOMPARE((*list)->at(0).id, ana->session.id);
        QCOMPARE((*list)->at(0).name, QStringLiteral("Ana"));
        QCOMPARE((*list)->at(0).photoCount, 1);

        std::optional<Result<PeerSessionDetail>> detail;
        client.sessionDetail(ana->session.id, [&](Result<PeerSessionDetail> r) { detail = std::move(r); });
        QVERIFY(waitFor(detail));
        QVERIFY2(*detail, qPrintable(*detail ? QString() : detail->error()));
        QCOMPARE((*detail)->session.value(QStringLiteral("id")).toString(), ana->session.id);
        QCOMPARE((*detail)->files.size(), 1);
        QCOMPARE((*detail)->files[0].name, QStringLiteral("A.JPG"));
        QCOMPARE((*detail)->files[0].size, 4);
        QCOMPARE((*detail)->files[0].sha256,
                 QString::fromLatin1(QCryptographicHash::hash("foto", QCryptographicHash::Sha256).toHex()));
    }

    void detailWithABadIdIsNotAsked() {
        PeerClient client(QHostAddress::LocalHost, key_, 1);
        std::optional<Result<PeerSessionDetail>> detail;
        client.sessionDetail(QStringLiteral("../etc"), [&](Result<PeerSessionDetail> r) { detail = std::move(r); });
        QVERIFY(!detail);  // siempre asíncrono
        QVERIFY(waitFor(detail));
        QVERIFY(!*detail);
    }

    void refusesALanAddress() {
        PeerClient client(QHostAddress(QStringLiteral("192.168.1.10")), key_);
        std::optional<Result<PeerStation>> result;
        client.hello([&](Result<PeerStation> r) { result = std::move(r); });
        QVERIFY(waitFor(result));
        QVERIFY(!*result);
    }

    void silentPeerTimesOut() {
        FakePeer peer({});
        PeerClient client(QHostAddress::LocalHost, key_, peer.port());
        client.setTimeout(300);
        std::optional<Result<PeerStation>> result;
        client.hello([&](Result<PeerStation> r) { result = std::move(r); });
        QVERIFY(waitFor(result));
        QVERIFY(!*result);
    }

    void oversizedAnswerIsCut() {
        const QByteArray header = "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nContent-Length: "
                                  + QByteArray::number(PeerClient::kMaxJsonBytes + 1) + "\r\n\r\n{";
        FakePeer peer(header);
        PeerClient client(QHostAddress::LocalHost, key_, peer.port());
        std::optional<Result<PeerStation>> result;
        client.hello([&](Result<PeerStation> r) { result = std::move(r); });
        QVERIFY(waitFor(result));
        QVERIFY(!*result);
    }

    void hostileAnswerFromThePeerIsAnError() {
        FakePeer peer(httpOk("[]"));
        PeerClient client(QHostAddress::LocalHost, key_, peer.port());
        std::optional<Result<PeerStation>> result;
        client.hello([&](Result<PeerStation> r) { result = std::move(r); });
        QVERIFY(waitFor(result));
        QVERIFY(!*result);
    }

    void downloadsVerifiesAndRenames() {
        QTemporaryDir root;
        QTemporaryDir dest;
        SessionStore store(root.path());
        auto ana = store.create(QStringLiteral("Ana"), QDateTime::currentDateTimeUtc());
        QVERIFY(ana);
        const QString name = QStringLiteral("A B#1.JPG");  // espacio y # viajan bien en la URL
        ana->session.addPhoto(name, QDateTime::currentDateTimeUtc());
        QVERIFY(store.save(*ana));
        QVERIFY(writeFile(ana->photoPath(name), photoBytes()));
        PeerServer server;
        server.setStore(store);
        QVERIFY(server.start(QHostAddress::LocalHost, key_, 0));
        PeerClient client(QHostAddress::LocalHost, key_, server.port());

        std::optional<Result<QString>> result;
        client.downloadPhoto(ana->session.id, {name, 1000, shaOf(photoBytes())}, dest.path(),
                             [&](Result<QString> r) { result = std::move(r); });
        QVERIFY(waitFor(result));
        QVERIFY2(*result, qPrintable(*result ? QString() : result->error()));
        QCOMPARE(**result, dest.filePath(name));
        QCOMPARE(readAll(**result), photoBytes());
        QVERIFY(!QFile::exists(dest.filePath(name + QStringLiteral(".part"))));
    }

    void fakeHashIsRefusedAndDiscarded() {
        QTemporaryDir dest;
        const QByteArray bytes = photoBytes();
        FakePeer peer(httpOk(bytes));
        PeerClient client(QHostAddress::LocalHost, key_, peer.port());
        std::optional<Result<QString>> result;
        client.downloadPhoto(kSessionId, {QStringLiteral("A.JPG"), 1000, shaOf("otra cosa")}, dest.path(),
                             [&](Result<QString> r) { result = std::move(r); });
        QVERIFY(waitFor(result));
        QVERIFY(!*result);
        QVERIFY(!QFile::exists(dest.filePath(QStringLiteral("A.JPG"))));
        QVERIFY(!QFile::exists(dest.filePath(QStringLiteral("A.JPG.part"))));
    }

    void cutMidwayKeepsThePartAndResumes() {
        QTemporaryDir dest;
        const QByteArray bytes = photoBytes();
        const PeerFile file{QStringLiteral("A.JPG"), 1000, shaOf(bytes)};
        const QString part = dest.filePath(QStringLiteral("A.JPG.part"));
        {
            // Promete 1000 bytes, manda 500 y cuelga.
            FakePeer peer("HTTP/1.1 200 OK\r\nContent-Length: 1000\r\n\r\n" + bytes.first(500), true);
            PeerClient client(QHostAddress::LocalHost, key_, peer.port());
            std::optional<Result<QString>> result;
            client.downloadPhoto(kSessionId, file, dest.path(), [&](Result<QString> r) { result = std::move(r); });
            QVERIFY(waitFor(result));
            QVERIFY(!*result);
            QCOMPARE(readAll(part), bytes.first(500));
        }
        // El otro puesto solo manda lo que falta.
        FakePeer peer("HTTP/1.1 206 Partial Content\r\nContent-Range: bytes 500-999/1000\r\n"
                      "Content-Length: 500\r\n\r\n" + bytes.sliced(500));
        PeerClient client(QHostAddress::LocalHost, key_, peer.port());
        std::optional<Result<QString>> result;
        client.downloadPhoto(kSessionId, file, dest.path(), [&](Result<QString> r) { result = std::move(r); });
        QVERIFY(waitFor(result));
        QVERIFY2(*result, qPrintable(*result ? QString() : result->error()));
        QVERIFY2(peer.request().contains("Range: bytes=500-"), peer.request().constData());
        QCOMPARE(readAll(**result), bytes);
        QVERIFY(!QFile::exists(part));
    }

    void resumeAtTheWrongOffsetIsRefused() {
        QTemporaryDir dest;
        const QByteArray bytes = photoBytes();
        QVERIFY(writeFile(dest.filePath(QStringLiteral("A.JPG.part")), bytes.first(500)));
        FakePeer peer("HTTP/1.1 206 Partial Content\r\nContent-Range: bytes 400-999/1000\r\n"
                      "Content-Length: 600\r\n\r\n" + bytes.sliced(400));
        PeerClient client(QHostAddress::LocalHost, key_, peer.port());
        std::optional<Result<QString>> result;
        client.downloadPhoto(kSessionId, {QStringLiteral("A.JPG"), 1000, shaOf(bytes)}, dest.path(),
                             [&](Result<QString> r) { result = std::move(r); });
        QVERIFY(waitFor(result));
        QVERIFY(!*result);
        QVERIFY(!QFile::exists(dest.filePath(QStringLiteral("A.JPG"))));
    }

    void moreBytesThanPromisedIsRefused() {
        QTemporaryDir dest;
        const QByteArray bytes = photoBytes();
        FakePeer peer(httpOk(bytes + "de más"));
        PeerClient client(QHostAddress::LocalHost, key_, peer.port());
        std::optional<Result<QString>> result;
        client.downloadPhoto(kSessionId, {QStringLiteral("A.JPG"), 1000, shaOf(bytes)}, dest.path(),
                             [&](Result<QString> r) { result = std::move(r); });
        QVERIFY(waitFor(result));
        QVERIFY(!*result);
        QVERIFY(!QFile::exists(dest.filePath(QStringLiteral("A.JPG"))));
        QVERIFY(!QFile::exists(dest.filePath(QStringLiteral("A.JPG.part"))));
    }

    void neverOverwritesAnExistingPhoto() {
        QTemporaryDir dest;
        const QByteArray bytes = photoBytes();
        QVERIFY(writeFile(dest.filePath(QStringLiteral("A.JPG")), "la de este puesto"));
        FakePeer peer(httpOk(bytes));
        PeerClient client(QHostAddress::LocalHost, key_, peer.port());
        std::optional<Result<QString>> result;
        client.downloadPhoto(kSessionId, {QStringLiteral("A.JPG"), 1000, shaOf(bytes)}, dest.path(),
                             [&](Result<QString> r) { result = std::move(r); });
        QVERIFY(waitFor(result));
        QVERIFY2(*result, qPrintable(*result ? QString() : result->error()));
        QCOMPARE(**result, dest.filePath(QStringLiteral("A-2.JPG")));
        QCOMPARE(readAll(dest.filePath(QStringLiteral("A.JPG"))), QByteArray("la de este puesto"));
        QCOMPARE(readAll(**result), bytes);
    }

    void downloadRefusesHostileNamesWithoutAsking_data() {
        QTest::addColumn<QString>("name");
        QTest::newRow("..") << QStringLiteral("..");
        QTest::newRow("../") << QStringLiteral("../A.JPG");
        QTest::newRow("barra") << QStringLiteral("a/A.JPG");
    }
    void downloadRefusesHostileNamesWithoutAsking() {
        QFETCH(QString, name);
        QTemporaryDir dest;
        FakePeer peer(httpOk(photoBytes()));
        PeerClient client(QHostAddress::LocalHost, key_, peer.port());
        std::optional<Result<QString>> result;
        client.downloadPhoto(kSessionId, {name, 1000, shaOf(photoBytes())}, dest.path(),
                             [&](Result<QString> r) { result = std::move(r); });
        QVERIFY(waitFor(result));
        QVERIFY(!*result);
        QVERIFY(peer.request().isEmpty());
    }

    void parseHelloRefusesHostileJson_data() {
        QTest::addColumn<QByteArray>("body");
        QTest::newRow("no es JSON") << QByteArray("hola");
        QTest::newRow("lista") << QByteArray("[]");
        QTest::newRow("sin id") << json({{QStringLiteral("name"), QStringLiteral("Mac")}});
        QTest::newRow("id numérico") << json({{QStringLiteral("stationId"), 5}});
        QTest::newRow("nombre enorme")
            << json({{QStringLiteral("stationId"), QStringLiteral("a")},
                     {QStringLiteral("name"), QString(5000, QLatin1Char('x'))}});
        QTest::newRow("color raro")
            << json({{QStringLiteral("stationId"), QStringLiteral("a")},
                     {QStringLiteral("color"), QStringLiteral("url(javascript:1)")}});
    }
    void parseHelloRefusesHostileJson() {
        QFETCH(QByteArray, body);
        QVERIFY(!PeerClient::parseHello(body));
    }

    void helloCarriesTheProtocolAndAnOldStationSpeaksTheFirst() {
        const auto plain = PeerClient::parseHello(json({{QStringLiteral("stationId"), QStringLiteral("a")}}));
        QVERIFY(plain);
        QCOMPARE(plain->protocol, 1);
        const auto next = PeerClient::parseHello(json({{QStringLiteral("stationId"), QStringLiteral("a")},
                                                       {QStringLiteral("protocol"), kPeerProtocol + 1}}));
        QVERIFY(next);
        QCOMPARE(next->protocol, kPeerProtocol + 1);
        QVERIFY(!PeerClient::parseHello(json({{QStringLiteral("stationId"), QStringLiteral("a")},
                                              {QStringLiteral("protocol"), QStringLiteral("dos")}})));
    }

    void helloCarriesTheFeaturesAndRefusesStrangeOnes() {
        const auto plain = PeerClient::parseHello(json({{QStringLiteral("stationId"), QStringLiteral("a")}}));
        QVERIFY(plain);
        QVERIFY(plain->features.isEmpty());  // un puesto viejo no las anuncia
        const auto mobile = PeerClient::parseHello(
            json({{QStringLiteral("stationId"), QStringLiteral("a")},
                  {QStringLiteral("features"), QJsonArray{QStringLiteral("mobile")}}}));
        QVERIFY(mobile);
        QCOMPARE(mobile->features, QStringList{QStringLiteral("mobile")});
        QVERIFY(!PeerClient::parseHello(json({{QStringLiteral("stationId"), QStringLiteral("a")},
                                              {QStringLiteral("features"), QStringLiteral("mobile")}})));
        QVERIFY(!PeerClient::parseHello(json({{QStringLiteral("stationId"), QStringLiteral("a")},
                                              {QStringLiteral("features"), QJsonArray{5}}})));
        QJsonArray many;
        for (int i = 0; i < 1000; ++i) many.append(QStringLiteral("f%1").arg(i));
        QVERIFY(!PeerClient::parseHello(json({{QStringLiteral("stationId"), QStringLiteral("a")},
                                              {QStringLiteral("features"), many}})));
    }

    void helloFromTheServerSaysMobile() {
        PeerServer server;
        server.setStation(PeerStation{QStringLiteral("a"), QStringLiteral("Mac"), {}, {}, 1});
        QVERIFY(server.start(QHostAddress::LocalHost, key_, 0));
        PeerClient client(QHostAddress(QHostAddress::LocalHost), key_, server.port());
        std::optional<Result<PeerStation>> result;
        client.hello([&](Result<PeerStation> r) { result = std::move(r); });
        QVERIFY(waitFor(result));
        QVERIFY(*result);
        QVERIFY((*result)->features.contains(QStringLiteral("mobile")));
    }

    void stationsAreComparedByProtocolAndVersion_data() {
        QTest::addColumn<QString>("mine");
        QTest::addColumn<QString>("theirs");
        QTest::addColumn<int>("protocol");
        QTest::addColumn<int>("expected");
        const int compatible = int(PeerMatch::Compatible);
        const int newer = int(PeerMatch::TheirsNewer);
        const int incompatible = int(PeerMatch::Incompatible);
        QTest::newRow("mayor") << "1.1.0" << "1.2.0" << kPeerProtocol << newer;
        QTest::newRow("igual") << "1.1.0" << "1.1.0" << kPeerProtocol << compatible;
        QTest::newRow("menor") << "1.2.0" << "1.1.3" << kPeerProtocol << compatible;
        QTest::newRow("sin versión") << "1.1.0" << "" << kPeerProtocol << compatible;
        // Selección P024: se anuncia la 1; la 2 la dijeron compilaciones del 5-dic y se acepta.
        QTest::newRow("protocolo 1") << "1.1.0" << "1.1.0" << 1 << compatible;
        QTest::newRow("protocolo 2") << "1.1.0" << "1.1.0" << 2 << compatible;
        QTest::newRow("protocolo distinto") << "1.1.0" << "1.1.0" << kNewestPeerProtocol + 1 << incompatible;
        QTest::newRow("protocolo y versión") << "1.1.0" << "2.0.0" << kNewestPeerProtocol + 1 << incompatible;
    }
    void stationsAreComparedByProtocolAndVersion() {
        QFETCH(QString, mine);
        QFETCH(QString, theirs);
        QFETCH(int, protocol);
        QFETCH(int, expected);
        PeerStation other{QStringLiteral("a"), QStringLiteral("Mac"), QString(), theirs};
        other.protocol = protocol;
        QCOMPARE(int(matchPeer(mine, other)), expected);
    }

    void parseSessionsRefusesHostileJson_data() {
        const QJsonObject good{{QStringLiteral("id"), kSessionId},
                               {QStringLiteral("name"), QStringLiteral("Ana")},
                               {QStringLiteral("createdAt"), QStringLiteral("2026-12-05T10:00:00.000Z")},
                               {QStringLiteral("photoCount"), 3},
                               {QStringLiteral("profileId"), QString()}};
        const auto with = [&](const QString& field, const QJsonValue& value) {
            QJsonObject entry = good;
            entry.insert(field, value);
            return json({{QStringLiteral("sessions"), QJsonArray{entry}}});
        };
        QTest::addColumn<QByteArray>("body");
        QTest::newRow("lista suelta") << QByteArray("[]");
        QTest::newRow("sessions no es lista") << json({{QStringLiteral("sessions"), 1}});
        QTest::newRow("entrada no es objeto") << json({{QStringLiteral("sessions"), QJsonArray{1}}});
        QTest::newRow("id con ..") << with(QStringLiteral("id"), QStringLiteral("../x"));
        QTest::newRow("fecha inválida") << with(QStringLiteral("createdAt"), QStringLiteral("ayer"));
        QTest::newRow("fotos negativas") << with(QStringLiteral("photoCount"), -1);
        QTest::newRow("fotos con decimales") << with(QStringLiteral("photoCount"), 1.5);
        QTest::newRow("nombre no es texto") << with(QStringLiteral("name"), QJsonArray{});
    }
    void parseSessionsRefusesHostileJson() {
        QFETCH(QByteArray, body);
        QVERIFY(!PeerClient::parseSessions(body));
    }

    void parsePeersRefusesHostileJson_data() {
        const QJsonObject good{{QStringLiteral("stationId"), QStringLiteral("puesto-b")},
                               {QStringLiteral("name"), QStringLiteral("Plató")},
                               {QStringLiteral("host"), QStringLiteral("imac-plato")},
                               {QStringLiteral("address"), QStringLiteral("100.64.0.9")},
                               {QStringLiteral("port"), 8481},
                               {QStringLiteral("color"), QStringLiteral("#22aa55")}};
        const auto with = [&](const QString& field, const QJsonValue& value) {
            QJsonObject entry = good;
            entry.insert(field, value);
            return json({{QStringLiteral("peers"), QJsonArray{entry}}});
        };
        QTest::addColumn<QByteArray>("body");
        QTest::newRow("lista suelta") << QByteArray("[]");
        QTest::newRow("peers no es lista") << json({{QStringLiteral("peers"), 1}});
        QTest::newRow("entrada no es objeto") << json({{QStringLiteral("peers"), QJsonArray{1}}});
        QTest::newRow("sin stationId") << with(QStringLiteral("stationId"), QString());
        QTest::newRow("dirección de la LAN") << with(QStringLiteral("address"), QStringLiteral("192.168.1.5"));
        QTest::newRow("dirección rota") << with(QStringLiteral("address"), QStringLiteral("puesto"));
        QTest::newRow("puerto cero") << with(QStringLiteral("port"), 0);
        QTest::newRow("puerto enorme") << with(QStringLiteral("port"), 70000);
        QTest::newRow("puerto con decimales") << with(QStringLiteral("port"), 80.5);
        QTest::newRow("nombre no es texto") << with(QStringLiteral("name"), QJsonArray{});
    }
    void parsePeersRefusesHostileJson() {
        QFETCH(QByteArray, body);
        QVERIFY(!PeerClient::parsePeers(body));
    }

    void parseDetailAcceptsAGoodAnswer() {
        const auto detail = PeerClient::parseDetail(json(goodDetail()), kSessionId);
        QVERIFY2(detail, qPrintable(detail ? QString() : detail.error()));
        QCOMPARE(detail->files.size(), 1);
    }

    void parseDetailRefusesHostileJson_data() {
        const auto withFile = [](const QString& field, const QJsonValue& value) {
            QJsonObject detail = goodDetail();
            QJsonObject entry = detail.value(QStringLiteral("files")).toArray().at(0).toObject();
            entry.insert(field, value);
            detail.insert(QStringLiteral("files"), QJsonArray{entry});
            return json(detail);
        };
        QJsonObject otherId = goodDetail();
        otherId.insert(QStringLiteral("session"), QJsonObject{{QStringLiteral("id"), QStringLiteral("otro")}});
        QJsonObject badSync = goodDetail();
        badSync.insert(QStringLiteral("sync"), 3);
        QJsonObject twice = goodDetail();
        const QJsonValue file = twice.value(QStringLiteral("files")).toArray().at(0);
        twice.insert(QStringLiteral("files"), QJsonArray{file, file});

        QTest::addColumn<QByteArray>("body");
        QTest::newRow("otra sesión") << json(otherId);
        QTest::newRow("sync no es objeto") << json(badSync);
        QTest::newRow("archivo repetido") << json(twice);
        QTest::newRow("nombre ../") << withFile(QStringLiteral("name"), QStringLiteral("../session.json"));
        QTest::newRow("nombre con barra") << withFile(QStringLiteral("name"), QStringLiteral("a/b.jpg"));
        QTest::newRow("huella corta") << withFile(QStringLiteral("sha256"), QStringLiteral("abc"));
        QTest::newRow("huella no hex") << withFile(QStringLiteral("sha256"), QString(64, QLatin1Char('z')));
        QTest::newRow("tamaño negativo") << withFile(QStringLiteral("size"), -1);
        QTest::newRow("files no es lista") << json({{QStringLiteral("session"), QJsonObject{{QStringLiteral("id"), kSessionId}}},
                                                    {QStringLiteral("files"), QStringLiteral("x")}});
    }
    void parseDetailRefusesHostileJson() {
        QFETCH(QByteArray, body);
        QVERIFY(!PeerClient::parseDetail(body, kSessionId));
    }
};

QTEST_GUILESS_MAIN(TestPeerClient)
#include "tst_peer_client.moc"

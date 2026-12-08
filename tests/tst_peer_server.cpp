#include <algorithm>
#include <limits>

#include <QBuffer>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QHostAddress>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkInterface>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QCryptographicHash>
#include <QFile>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>

#include <QImage>

#include "core/media/PreviewStore.h"
#include "core/network/PeerServer.h"
#include "core/network/StudioKey.h"
#include "core/session/SessionStore.h"
#include "core/session/SyncSidecar.h"

using namespace tetherstudio;

namespace {

constexpr int kTimeoutMs = 5000;
constexpr int kNoAnswer = 0;  ///< sin respuesta HTTP: conexión rechazada o cortada

struct Reply {
    int status = 0;
    QByteArray body;
    QByteArray contentRange;
};

using Headers = QList<std::pair<QByteArray, QByteArray>>;

/// Hace la petición y espera la respuesta (o el tiempo máximo).
Reply send(const QString& method, const QUrl& url, const QString& key,
           const QByteArray& body = {}, const Headers& headers = {}) {
    QNetworkAccessManager manager;
    QNetworkRequest request(url);
    if (!key.isEmpty())
        request.setRawHeader("Authorization", "Bearer " + key.toUtf8());
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    for (const auto& [name, value] : headers)
        request.setRawHeader(name, value);
    QNetworkReply* reply = manager.sendCustomRequest(request, method.toUtf8(), body);
    QEventLoop loop;
    QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
    QTimer::singleShot(kTimeoutMs, &loop, &QEventLoop::quit);
    loop.exec();
    Reply result{reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt(),
                 reply->readAll(), reply->rawHeader("Content-Range")};
    reply->deleteLater();
    return result;
}

}  // namespace

class TestPeerServer : public QObject {
    Q_OBJECT

    QString key_ = StudioKey::generate();

    QUrl urlOf(const PeerServer& server, const QString& path) const {
        return QUrl(QStringLiteral("http://127.0.0.1:%1%2").arg(server.port()).arg(path));
    }

    /// Mil bytes distintos, para notar cualquier desplazamiento en un rango.
    static QByteArray photoBytes() {
        QByteArray bytes;
        for (int i = 0; i < 1000; ++i)
            bytes.append(static_cast<char>(i % 251));
        return bytes;
    }

    static bool writeFile(const QString& path, const QByteArray& bytes) {
        QFile file(path);
        return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size();
    }

    /// Sesión «Ana» con A.JPG anotada y en el disco, y OTRA.JPG en el disco sin anotar.
    static std::optional<OpenedSession> sessionWithPhoto(SessionStore& store) {
        auto ana = store.create(QStringLiteral("Ana"), QDateTime::currentDateTimeUtc());
        if (!ana)
            return std::nullopt;
        ana->session.addPhoto(QStringLiteral("A.JPG"), QDateTime::currentDateTimeUtc());
        if (!store.save(*ana) || !writeFile(ana->photoPath(QStringLiteral("A.JPG")), photoBytes())
            || !writeFile(ana->photoPath(QStringLiteral("OTRA.JPG")), photoBytes()))
            return std::nullopt;
        return std::move(*ana);
    }

    QUrl photoUrl(const PeerServer& server, const OpenedSession& session, const QString& name) const {
        return QUrl(QStringLiteral("http://127.0.0.1:%1/peer/v1/sessions/%2/photos/%3")
                        .arg(server.port())
                        .arg(session.session.id, name),
                    QUrl::StrictMode);
    }

    /// Sesión con una foto JPEG de verdad y sync.json, para pedir su vista previa.
    struct PreviewFixture {
        QTemporaryDir root;
        SessionStore store{root.path()};
        std::optional<OpenedSession> session;
        QString photoId;
    };
    static void preparePreview(PreviewFixture& fx) {
        fx.store.setStation(QStringLiteral("5d3b0c2a-7e41-4f8a-9c6d-1b2e3f4a5b6c"), QStringLiteral("mac"));
        auto ana = fx.store.create(QStringLiteral("Ana"), QDateTime::currentDateTimeUtc());
        if (!ana) return;
        ana->session.addPhoto(QStringLiteral("A.JPG"), QDateTime::currentDateTimeUtc());
        QImage image(3000, 2000, QImage::Format_RGB32);
        image.fill(Qt::darkCyan);
        if (!fx.store.save(*ana) || !image.save(ana->photoPath(QStringLiteral("A.JPG")), "JPG"))
            return;
        const auto sync = SyncSidecar::load(ana->folder);
        if (!sync) return;
        fx.photoId = sync->photoId(QStringLiteral("A.JPG"));
        fx.session = std::move(*ana);
    }
    QUrl previewUrl(const PeerServer& server, const OpenedSession& session, const QString& photoId,
                    const QString& size) const {
        return QUrl(QStringLiteral("http://127.0.0.1:%1/peer/v1/sessions/%2/previews/%3?size=%4")
                        .arg(server.port())
                        .arg(session.session.id, photoId, size));
    }

private slots:
    void refusesWildcardAndLanAddresses_data() {
        QTest::addColumn<QHostAddress>("address");
        QTest::newRow("0.0.0.0") << QHostAddress(QHostAddress::AnyIPv4);
        QTest::newRow("::") << QHostAddress(QHostAddress::AnyIPv6);
        QTest::newRow("any") << QHostAddress(QHostAddress::Any);
        QTest::newRow("LAN 192.168") << QHostAddress(QStringLiteral("192.168.1.20"));
        QTest::newRow("LAN 10") << QHostAddress(QStringLiteral("10.0.0.5"));
        QTest::newRow("fuera del rango de Tailscale") << QHostAddress(QStringLiteral("100.128.0.1"));
        QTest::newRow("vacía") << QHostAddress();
    }
    void refusesWildcardAndLanAddresses() {
        QFETCH(QHostAddress, address);
        PeerServer server;
        QVERIFY(!server.start(address, key_, 0));
        QVERIFY(!server.isListening());
    }

    void refusesAnInvalidKey() {
        PeerServer server;
        QVERIFY(!server.start(QHostAddress::LocalHost, QString(), 0));
        QVERIFY(!server.start(QHostAddress::LocalHost, QStringLiteral("ABCD"), 0));
        QVERIFY(!server.isListening());
    }

    void listensOnlyOnTheGivenAddress() {
        PeerServer server;
        const auto started = server.start(QHostAddress::LocalHost, key_, 0);
        QVERIFY2(started, qPrintable(started ? QString() : started.error()));
        QVERIFY(server.isListening());
        QCOMPARE(server.address(), QHostAddress(QHostAddress::LocalHost));
        QVERIFY(server.port() != 0);

        // Por las demás direcciones de este equipo (LAN, Tailscale) no responde nadie.
        // Se mira la respuesta HTTP y no el socket: en macOS, QTcpSocket da por
        // conectado un intento rechazado contra una dirección propia.
        for (const QHostAddress& other : QNetworkInterface::allAddresses()) {
            if (other.isLoopback() || other.protocol() != QAbstractSocket::IPv4Protocol)
                continue;
            const QUrl url(QStringLiteral("http://%1:%2/peer/v1/x").arg(other.toString()).arg(server.port()));
            QVERIFY2(send(QStringLiteral("GET"), url, key_).status == kNoAnswer, qPrintable(other.toString()));
        }
    }

    void requestWithoutKeyGets401() {
        PeerServer server;
        QVERIFY(server.start(QHostAddress::LocalHost, key_, 0));
        QCOMPARE(send(QStringLiteral("GET"), urlOf(server, QStringLiteral("/peer/v1/x")), {}).status,
                 401);
        QCOMPARE(send(QStringLiteral("GET"), urlOf(server, QStringLiteral("/peer/v1/x")),
                      StudioKey::generate())
                     .status,
                 401);
    }

    void requestWithKeyReachesTheRouter() {
        PeerServer server;
        QVERIFY(server.start(QHostAddress::LocalHost, key_, 0));
        // Sin rutas todavía: con la clave buena, «no existe» en lugar de 401.
        QCOMPARE(send(QStringLiteral("GET"), urlOf(server, QStringLiteral("/peer/v1/x")), key_).status,
                 404);
    }

    void bodyOverOneMegabyteIsRefused() {
        PeerServer server;
        QVERIFY(server.start(QHostAddress::LocalHost, key_, 0));
        const QUrl url = urlOf(server, QStringLiteral("/peer/v1/x"));
        const QByteArray limit(PeerServer::kMaxBodyBytes, 'x');
        QCOMPARE(send(QStringLiteral("POST"), url, key_, limit).status, 404);
        // Un byte más y no llega al enrutador: 413 o la conexión cortada.
        const int status = send(QStringLiteral("POST"), url, key_, limit + 'x').status;
        QVERIFY2(status == 413 || status == kNoAnswer, qPrintable(QString::number(status)));
    }

    void helloTellsWhoThisStationIs() {
        PeerServer server;
        server.setStation({QStringLiteral("6f1c0d2e-0000-4000-8000-000000000001"),
                           QStringLiteral("Mesa de luz"), QStringLiteral("#3366cc"),
                           QStringLiteral("1.1.0")});
        QVERIFY(server.start(QHostAddress::LocalHost, key_, 0));
        const QUrl url = urlOf(server, QStringLiteral("/peer/v1/hello"));

        QCOMPARE(send(QStringLiteral("GET"), url, {}).status, 401);

        const Reply reply = send(QStringLiteral("GET"), url, key_);
        QCOMPARE(reply.status, 200);
        const QJsonObject hello = QJsonDocument::fromJson(reply.body).object();
        QCOMPARE(hello.value(QStringLiteral("stationId")).toString(),
                 QStringLiteral("6f1c0d2e-0000-4000-8000-000000000001"));
        QCOMPARE(hello.value(QStringLiteral("name")).toString(), QStringLiteral("Mesa de luz"));
        QCOMPARE(hello.value(QStringLiteral("color")).toString(), QStringLiteral("#3366cc"));
        QCOMPARE(hello.value(QStringLiteral("version")).toString(), QStringLiteral("1.1.0"));
        // Selección P024: anuncia el protocolo 1 (los puestos viejos solo aceptan ese) y dice
        // que sirve también al móvil con `features`.
        QCOMPARE(hello.value(QStringLiteral("protocol")).toInt(), 1);
        QCOMPARE(hello.value(QStringLiteral("features")).toArray(),
                 QJsonArray{QStringLiteral("mobile")});
    }

    void helloFollowsANewName() {
        PeerServer server;
        QVERIFY(server.start(QHostAddress::LocalHost, key_, 0));
        server.setStation({QStringLiteral("id"), QStringLiteral("Cámara 2"), QStringLiteral("#ff0000"),
                           QStringLiteral("1.1.0")});
        const Reply reply = send(QStringLiteral("GET"), urlOf(server, QStringLiteral("/peer/v1/hello")), key_);
        QCOMPARE(QJsonDocument::fromJson(reply.body).object().value(QStringLiteral("name")).toString(),
                 QStringLiteral("Cámara 2"));
    }

    void helloOnlyAnswersGet() {
        PeerServer server;
        QVERIFY(server.start(QHostAddress::LocalHost, key_, 0));
        const QUrl url = urlOf(server, QStringLiteral("/peer/v1/hello"));
        QVERIFY(send(QStringLiteral("POST"), url, key_, "{}").status != 200);
        QCOMPARE(send(QStringLiteral("POST"), url, {}, "{}").status, 401);
    }

    void sessionsListsWhatIsOnDiskWithoutPaths() {
        QTemporaryDir root;
        QVERIFY(root.isValid());
        SessionStore store(root.path());
        const QDateTime created(QDate(2026, 12, 5), QTime(10, 30), QTimeZone::UTC);
        auto ana = store.create(QStringLiteral("Ana"), created);
        QVERIFY(ana);
        ana->session.origin.profileId = QStringLiteral("perfil-1");
        ana->session.addPhoto(QStringLiteral("A.JPG"), created);
        ana->session.addPhoto(QStringLiteral("B.JPG"), created);
        QVERIFY(store.save(*ana));
        QVERIFY(store.create(QStringLiteral("Vacía"), created.addDays(1)));

        PeerServer server;
        server.setStore(store);
        QVERIFY(server.start(QHostAddress::LocalHost, key_, 0));
        const QUrl url = urlOf(server, QStringLiteral("/peer/v1/sessions"));
        QCOMPARE(send(QStringLiteral("GET"), url, {}).status, 401);

        const Reply reply = send(QStringLiteral("GET"), url, key_);
        QCOMPARE(reply.status, 200);
        const QJsonArray sessions =
            QJsonDocument::fromJson(reply.body).object().value(QStringLiteral("sessions")).toArray();
        QCOMPARE(sessions.size(), 2);
        QJsonObject found;
        for (const QJsonValue& value : sessions) {
            if (value[QStringLiteral("name")].toString() == QStringLiteral("Ana"))
                found = value.toObject();
        }
        QCOMPARE(found.value(QStringLiteral("id")).toString(), ana->session.id);
        QCOMPARE(found.value(QStringLiteral("photoCount")).toInt(), 2);
        QCOMPARE(found.value(QStringLiteral("profileId")).toString(), QStringLiteral("perfil-1"));
        QCOMPARE(QDateTime::fromString(found.value(QStringLiteral("createdAt")).toString(), Qt::ISODate),
                 created);
        QCOMPARE(QStringList(found.keys()),
                 (QStringList{QStringLiteral("createdAt"), QStringLiteral("id"), QStringLiteral("name"),
                              QStringLiteral("photoCount"), QStringLiteral("profileId")}));
        // Ninguna ruta del disco sale del equipo.
        QVERIFY(!reply.body.contains(root.path().toUtf8()));
    }

    void sessionsWithoutStoreIsEmpty() {
        PeerServer server;
        QVERIFY(server.start(QHostAddress::LocalHost, key_, 0));
        const Reply reply = send(QStringLiteral("GET"), urlOf(server, QStringLiteral("/peer/v1/sessions")), key_);
        QCOMPARE(reply.status, 200);
        QVERIFY(QJsonDocument::fromJson(reply.body)
                    .object()
                    .value(QStringLiteral("sessions"))
                    .toArray()
                    .isEmpty());
    }

    void sessionDetailBringsManifestSyncAndFiles() {
        QTemporaryDir root;
        QVERIFY(root.isValid());
        SessionStore store(root.path());
        store.setStation(QStringLiteral("puesto-a"), QStringLiteral("Mac"));
        auto ana = store.create(QStringLiteral("Ana"), QDateTime::currentDateTimeUtc());
        QVERIFY(ana);
        ana->session.addPhoto(QStringLiteral("A.JPG"), QDateTime::currentDateTimeUtc());
        ana->session.addPhoto(QStringLiteral("FALTA.JPG"), QDateTime::currentDateTimeUtc());
        QVERIFY(store.save(*ana));
        const QByteArray photo("contenido de la foto");
        QFile file(ana->photoPath(QStringLiteral("A.JPG")));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(photo);
        file.close();

        PeerServer server;
        server.setStore(store);
        QVERIFY(server.start(QHostAddress::LocalHost, key_, 0));
        const QUrl url = urlOf(server, QStringLiteral("/peer/v1/sessions/") + ana->session.id);
        QCOMPARE(send(QStringLiteral("GET"), url, {}).status, 401);

        const Reply reply = send(QStringLiteral("GET"), url, key_);
        QCOMPARE(reply.status, 200);
        const QJsonObject detail = QJsonDocument::fromJson(reply.body).object();
        QCOMPARE(detail.value(QStringLiteral("session"))[QStringLiteral("id")].toString(), ana->session.id);
        QVERIFY(detail.value(QStringLiteral("sync")).isObject());
        const QJsonArray files = detail.value(QStringLiteral("files")).toArray();
        QCOMPARE(files.size(), 1);  // la que no está en el disco no se ofrece
        QCOMPARE(files[0][QStringLiteral("name")].toString(), QStringLiteral("A.JPG"));
        QCOMPARE(files[0][QStringLiteral("size")].toInteger(), photo.size());
        QCOMPARE(files[0][QStringLiteral("sha256")].toString(),
                 QString::fromLatin1(QCryptographicHash::hash(photo, QCryptographicHash::Sha256).toHex()));
        QVERIFY(!reply.body.contains(root.path().toUtf8()));
    }

    void sessionDetailRefusesHostileIds_data() {
        QTest::addColumn<QString>("id");
        QTest::newRow("..") << QStringLiteral("..");
        QTest::newRow("../ codificado") << QStringLiteral("..%2F..%2Fetc");
        QTest::newRow("uuid con ..") << QStringLiteral("..%2F6f1c0d2e-0000-4000-8000-000000000001");
        QTest::newRow("no es uuid") << QStringLiteral("Ana");
        QTest::newRow("uuid que no existe") << QStringLiteral("6f1c0d2e-0000-4000-8000-000000000001");
        QTest::newRow("uuid con llaves") << QStringLiteral("%7B6f1c0d2e-0000-4000-8000-000000000001%7D");
    }
    void sessionDetailRefusesHostileIds() {
        QFETCH(QString, id);
        QTemporaryDir root;
        SessionStore store(root.path());
        QVERIFY(store.create(QStringLiteral("Ana"), QDateTime::currentDateTimeUtc()));
        PeerServer server;
        server.setStore(store);
        QVERIFY(server.start(QHostAddress::LocalHost, key_, 0));
        const QUrl url(QStringLiteral("http://127.0.0.1:%1/peer/v1/sessions/%2").arg(server.port()).arg(id),
                       QUrl::StrictMode);
        QCOMPARE(send(QStringLiteral("GET"), url, key_).status, 404);
    }

    void photoWithoutRangeIsTheWholeFile() {
        QTemporaryDir root;
        SessionStore store(root.path());
        const auto ana = sessionWithPhoto(store);
        QVERIFY(ana);
        PeerServer server;
        server.setStore(store);
        QVERIFY(server.start(QHostAddress::LocalHost, key_, 0));
        const QUrl url = photoUrl(server, *ana, QStringLiteral("A.JPG"));
        QCOMPARE(send(QStringLiteral("GET"), url, {}).status, 401);
        const Reply reply = send(QStringLiteral("GET"), url, key_);
        QCOMPARE(reply.status, 200);
        QCOMPARE(reply.body, photoBytes());
    }

    void photoRangeResumes_data() {
        QTest::addColumn<QByteArray>("range");
        QTest::addColumn<int>("from");
        QTest::addColumn<int>("to");
        QTest::newRow("intervalo") << QByteArray("bytes=100-199") << 100 << 199;
        QTest::newRow("hasta el final") << QByteArray("bytes=900-") << 900 << 999;
        QTest::newRow("los últimos") << QByteArray("bytes=-10") << 990 << 999;
        QTest::newRow("fin más allá del tamaño") << QByteArray("bytes=990-5000") << 990 << 999;
    }
    void photoRangeResumes() {
        QFETCH(QByteArray, range);
        QFETCH(int, from);
        QFETCH(int, to);
        QTemporaryDir root;
        SessionStore store(root.path());
        const auto ana = sessionWithPhoto(store);
        QVERIFY(ana);
        PeerServer server;
        server.setStore(store);
        QVERIFY(server.start(QHostAddress::LocalHost, key_, 0));
        const Reply reply = send(QStringLiteral("GET"), photoUrl(server, *ana, QStringLiteral("A.JPG")),
                                 key_, {}, {{"Range", range}});
        QCOMPARE(reply.status, 206);
        QCOMPARE(reply.body, photoBytes().mid(from, to - from + 1));
        QCOMPARE(reply.contentRange, QStringLiteral("bytes %1-%2/1000").arg(from).arg(to).toLatin1());
    }

    void photoRangeOutsideTheFileIs416_data() {
        QTest::addColumn<QByteArray>("range");
        QTest::newRow("empieza en el tamaño") << QByteArray("bytes=1000-");
        QTest::newRow("al revés") << QByteArray("bytes=200-100");
        QTest::newRow("sufijo cero") << QByteArray("bytes=-0");
        QTest::newRow("varios intervalos") << QByteArray("bytes=0-1,5-6");
        QTest::newRow("otra unidad") << QByteArray("items=0-1");
        QTest::newRow("basura") << QByteArray("bytes=a-b");
    }
    void photoRangeOutsideTheFileIs416() {
        QFETCH(QByteArray, range);
        QTemporaryDir root;
        SessionStore store(root.path());
        const auto ana = sessionWithPhoto(store);
        QVERIFY(ana);
        PeerServer server;
        server.setStore(store);
        QVERIFY(server.start(QHostAddress::LocalHost, key_, 0));
        const Reply reply = send(QStringLiteral("GET"), photoUrl(server, *ana, QStringLiteral("A.JPG")),
                                 key_, {}, {{"Range", range}});
        QCOMPARE(reply.status, 416);
        QCOMPARE(reply.contentRange, QByteArray("bytes */1000"));
    }

    void photoRefusesHostileNames_data() {
        QTest::addColumn<QString>("name");
        QTest::newRow("..") << QStringLiteral("..");
        QTest::newRow("../ codificado") << QStringLiteral("..%2Fsession.json");
        QTest::newRow("barra invertida") << QStringLiteral("..%5Csession.json");
        QTest::newRow("el manifiesto") << QStringLiteral("session.json");
        QTest::newRow("no anotada") << QStringLiteral("OTRA.JPG");
        QTest::newRow("no existe") << QStringLiteral("B.JPG");
    }
    void photoRefusesHostileNames() {
        QFETCH(QString, name);
        QTemporaryDir root;
        SessionStore store(root.path());
        const auto ana = sessionWithPhoto(store);
        QVERIFY(ana);
        PeerServer server;
        server.setStore(store);
        QVERIFY(server.start(QHostAddress::LocalHost, key_, 0));
        QCOMPARE(send(QStringLiteral("GET"), photoUrl(server, *ana, name), key_).status, 404);
    }

    void previewIsAJpegOfTheRequestedSize() {
        PreviewFixture fx;
        preparePreview(fx);
        QVERIFY(fx.session && !fx.photoId.isEmpty());
        PeerServer server;
        server.setStore(fx.store);
        QVERIFY(server.start(QHostAddress::LocalHost, key_, 0));
        const QUrl url = previewUrl(server, *fx.session, fx.photoId, QStringLiteral("1024"));
        QCOMPARE(send(QStringLiteral("GET"), url, {}).status, 401);
        const Reply reply = send(QStringLiteral("GET"), url, key_);
        QCOMPARE(reply.status, 200);
        QImage image;
        QVERIFY(image.loadFromData(reply.body, "JPG"));
        QCOMPARE(image.width(), 1024);
        QVERIFY(QFileInfo::exists(
            PreviewStore::pathFor(fx.session->folder, fx.photoId, 1024)));
    }

    void previewRefusesOtherSizesAndUnknownPhotos_data() {
        QTest::addColumn<QString>("photoId");
        QTest::addColumn<QString>("size");
        QTest::addColumn<int>("status");
        QTest::newRow("otro tamaño") << QString() << QStringLiteral("512") << 400;
        QTest::newRow("sin tamaño") << QString() << QString() << 400;
        QTest::newRow("foto ajena") << QStringLiteral("0b9a6c1e-3f52-4d0a-9d55-2f7e1c4a8b10")
                                    << QStringLiteral("1024") << 404;
    }
    void previewRefusesOtherSizesAndUnknownPhotos() {
        QFETCH(QString, photoId);
        QFETCH(QString, size);
        QFETCH(int, status);
        PreviewFixture fx;
        preparePreview(fx);
        QVERIFY(fx.session);
        PeerServer server;
        server.setStore(fx.store);
        QVERIFY(server.start(QHostAddress::LocalHost, key_, 0));
        const QString id = photoId.isEmpty() ? fx.photoId : photoId;
        QCOMPARE(send(QStringLiteral("GET"), previewUrl(server, *fx.session, id, size), key_).status,
                 status);
    }

    void photoListIsLightAndSkipsTwinsAndDeleted() {
        QTemporaryDir root;
        SessionStore store(root.path());
        store.setStation(QStringLiteral("5d3b0c2a-7e41-4f8a-9c6d-1b2e3f4a5b6c"), QStringLiteral("mac"));
        auto ana = store.create(QStringLiteral("Ana"), QDateTime::currentDateTimeUtc());
        QVERIFY(ana);
        const QDateTime now = QDateTime::currentDateTimeUtc();
        for (const QString name : {"A.JPG", "B.ARW", "B.JPG", "C.JPG"})
            ana->session.addPhoto(name, now);
        QVERIFY(store.save(*ana));
        QImage wide(300, 200, QImage::Format_RGB32);
        wide.fill(Qt::gray);
        QVERIFY(wide.save(ana->photoPath(QStringLiteral("A.JPG")), "JPG"));
        QVERIFY(wide.transformed(QTransform().rotate(90)).save(ana->photoPath(QStringLiteral("B.JPG")), "JPG"));
        QVERIFY(writeFile(ana->photoPath(QStringLiteral("B.ARW")), photoBytes()));
        QVERIFY(wide.save(ana->photoPath(QStringLiteral("C.JPG")), "JPG"));
        const auto sync = SyncSidecar::load(ana->folder);
        QVERIFY(sync);
        QVERIFY(store.recordDeleted(ana->folder, {sync->photoId(QStringLiteral("C.JPG"))}));

        PeerServer server;
        server.setStore(store);
        QVERIFY(server.start(QHostAddress::LocalHost, key_, 0));
        const QUrl url = urlOf(server, QStringLiteral("/peer/v1/sessions/%1/photo-list").arg(ana->session.id));
        QCOMPARE(send(QStringLiteral("GET"), url, {}).status, 401);
        const Reply reply = send(QStringLiteral("GET"), url, key_);
        QCOMPARE(reply.status, 200);
        const QJsonArray photos = QJsonDocument::fromJson(reply.body).array();
        QCOMPARE(photos.size(), 2);
        const QJsonObject a = photos.at(0).toObject();
        const QJsonObject b = photos.at(1).toObject();
        QCOMPARE(a.value("name").toString(), QStringLiteral("A.JPG"));
        QCOMPARE(a.value("photoId").toString(), sync->photoId(QStringLiteral("A.JPG")));
        QCOMPARE(a.value("order").toInt(), 0);
        QCOMPARE(a.value("width").toInt(), 300);
        QCOMPARE(a.value("height").toInt(), 200);
        QCOMPARE(b.value("name").toString(), QStringLiteral("B.JPG"));
        QCOMPARE(b.value("photoId").toString(), sync->photoId(QStringLiteral("B.JPG")));
        QCOMPARE(b.value("order").toInt(), 1);
        QCOMPARE(b.value("width").toInt(), 200);
        QCOMPARE(b.value("height").toInt(), 300);
        QVERIFY(!a.contains("sha256") && !a.contains("size"));
    }

    void photoListOfAThousandIsFast() {
        QTemporaryDir root;
        SessionStore store(root.path());
        store.setStation(QStringLiteral("5d3b0c2a-7e41-4f8a-9c6d-1b2e3f4a5b6c"), QStringLiteral("mac"));
        auto big = store.create(QStringLiteral("Grande"), QDateTime::currentDateTimeUtc());
        QVERIFY(big);
        constexpr int kPhotos = 1000;
        for (int i = 0; i < kPhotos; ++i)
            big->session.addPhoto(QStringLiteral("DSC%1.JPG").arg(i, 5, 10, QChar('0')),
                                  QDateTime::currentDateTimeUtc());
        QVERIFY(store.save(*big));
        QImage image(6000, 4000, QImage::Format_RGB32);
        image.fill(Qt::darkGreen);
        QByteArray jpeg;
        QBuffer buffer(&jpeg);
        QVERIFY(buffer.open(QIODevice::WriteOnly) && image.save(&buffer, "JPG"));
        for (const Photo& photo : big->session.photos())
            QVERIFY(writeFile(big->photoPath(photo.file), jpeg));

        PeerServer server;
        server.setStore(store);
        QVERIFY(server.start(QHostAddress::LocalHost, key_, 0));
        const QUrl url = urlOf(server, QStringLiteral("/peer/v1/sessions/%1/photo-list").arg(big->session.id));
        // La primera petición del cliente de prueba cuesta ~180 ms una sola vez; no se mide.
        send(QStringLiteral("GET"), urlOf(server, QStringLiteral("/peer/v1/hello")), key_);
        // La mejor de tres: con las demás pruebas en paralelo, una sola medida no es fiable.
        constexpr int kTries = 3;
        qint64 elapsed = std::numeric_limits<qint64>::max();
        for (int i = 0; i < kTries; ++i) {
            QElapsedTimer timer;
            timer.start();
            const Reply reply = send(QStringLiteral("GET"), url, key_);
            elapsed = std::min(elapsed, timer.elapsed());
            QCOMPARE(reply.status, 200);
            QCOMPARE(QJsonDocument::fromJson(reply.body).array().size(), kPhotos);
        }
        // Windows tarda mucho más en abrir mil archivos (antivirus incluido).
#if defined(Q_OS_WIN)
        constexpr qint64 kMaxMs = 1000;
#else
        constexpr qint64 kMaxMs = 50;
#endif
        qInfo() << "lista de" << kPhotos << "fotos en" << elapsed << "ms";
        QVERIFY2(elapsed < kMaxMs, qPrintable(QStringLiteral("tardó %1 ms").arg(elapsed)));
    }

    void stopClosesThePort() {
        PeerServer server;
        QVERIFY(server.start(QHostAddress::LocalHost, key_, 0));
        const quint16 port = server.port();
        server.stop();
        QVERIFY(!server.isListening());
        const QUrl url(QStringLiteral("http://127.0.0.1:%1/peer/v1/x").arg(port));
        QCOMPARE(send(QStringLiteral("GET"), url, key_).status, kNoAnswer);
    }
    void handoffNeedsTwoValidIds_data() {
        QTest::addColumn<QByteArray>("body");
        QTest::addColumn<bool>("valid");
        const QByteArray session = "8f14e45f-ceea-467a-9a36-dedd4bea2543";
        const QByteArray station = "c9f0f895-fb98-4b91-99f5-1e1c1c1c1c1c";
        QTest::newRow("bien") << QByteArray(R"({"sessionId":")" + session + R"(","from":")" + station + R"("})")
                              << true;
        QTest::newRow("sin from") << QByteArray(R"({"sessionId":")" + session + R"("})") << false;
        QTest::newRow("sesión hostil") << QByteArray(R"({"sessionId":"../x","from":")" + station + R"("})")
                                       << false;
        QTest::newRow("no es JSON") << QByteArray("hola") << false;
    }
    void handoffNeedsTwoValidIds() {
        QFETCH(QByteArray, body);
        QFETCH(bool, valid);
        const auto handoff = PeerServer::parseHandoff(body);
        QCOMPARE(handoff.has_value(), valid);
        if (valid) QCOMPARE(handoff->sessionId, QString("8f14e45f-ceea-467a-9a36-dedd4bea2543"));
    }
};

QTEST_GUILESS_MAIN(TestPeerServer)
#include "tst_peer_server.moc"

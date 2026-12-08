#include <QDir>
#include <QFileInfo>
#include <memory>
#include <QFile>
#include <QHostAddress>
#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QSettings>
#include <QUuid>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include "app/ShareController.h"
#include "app/StudioProfiles.h"
#include "core/network/PeerClient.h"
#include "core/network/PeerServer.h"
#include "core/network/StudioKey.h"
#include "core/session/SessionStore.h"
#include "core/session/SyncSidecar.h"

using namespace tetherstudio;

namespace {

constexpr int kTimeoutMs = 10'000;

QByteArray bytesFor(int seed) {
    QByteArray bytes;
    for (int i = 0; i < 2000; ++i)
        bytes.append(static_cast<char>((i * seed) % 251));
    return bytes;
}

bool writeFile(const QString& path, const QByteArray& bytes) {
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size();
}

QByteArray readFile(const QString& path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

/// Abre la sesión remota y espera el final. Devuelve la carpeta local o el error.
Result<QString> openAndWait(ShareController& share, quint16 port, const QString& key,
                            const QString& id) {
    QSignalSpy finished(&share, &ShareController::finished);
    share.openRemote(QHostAddress(QHostAddress::LocalHost), key, port, id);
    if (!finished.wait(kTimeoutMs)) return fail(QStringLiteral("sin respuesta"));
    const QString folder = finished.at(0).at(0).toString();
    const QString error = finished.at(0).at(1).toString();
    if (!error.isEmpty()) return fail(error);
    return folder;
}

/// `POST …/changes` con ese cuerpo. Devuelve el código HTTP (0 si no contestó).
int postChanges(quint16 port, const QString& key, const QString& sessionId, const QJsonObject& body) {
    QNetworkAccessManager net;
    QNetworkRequest request(
        QUrl(QStringLiteral("http://127.0.0.1:%1/peer/v1/sessions/%2/changes").arg(port).arg(sessionId)));
    request.setRawHeader("Authorization", "Bearer " + key.toUtf8());
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    std::unique_ptr<QNetworkReply> reply(net.post(request, QJsonDocument(body).toJson()));
    QSignalSpy done(reply.get(), &QNetworkReply::finished);
    if (!reply->isFinished() && !done.wait(kTimeoutMs)) return 0;
    return reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
}

}  // namespace

class TestShareController : public QObject {
    Q_OBJECT

    QString key_ = StudioKey::generate();

private slots:
    void copiesARemoteSessionAndThenOnlyWhatIsMissing() {
        QTemporaryDir remoteRoot;
        QTemporaryDir localRoot;
        SessionStore remote(remoteRoot.path());
        remote.setStation(QStringLiteral("puesto-a"), QStringLiteral("A"));
        SessionStore local(localRoot.path());
        local.setStation(QStringLiteral("puesto-b"), QStringLiteral("B"));

        // Puesto A: sesión «Ana» con dos fotos, una elegida y con tres estrellas.
        auto ana = remote.create(QStringLiteral("Ana"), QDateTime::currentDateTimeUtc());
        QVERIFY(ana);
        for (const QString& name : {QStringLiteral("A.JPG"), QStringLiteral("B.JPG")}) {
            ana->session.addPhoto(name, QDateTime::currentDateTimeUtc());
            QVERIFY(writeFile(ana->photoPath(name), bytesFor(name.at(0).unicode())));
        }
        ana->session.setPicked(QStringLiteral("A.JPG"), true);
        ana->session.setRating(QStringLiteral("A.JPG"), 3);
        QVERIFY(remote.save(*ana));
        QVERIFY(SyncSidecar::load(ana->folder));

        PeerServer server;
        server.setStore(remote);
        const auto started = server.start(QHostAddress::LocalHost, key_, 0);
        QVERIFY2(started, qPrintable(started ? QString() : started.error()));

        ShareController share;
        share.setStore(local);
        QSignalSpy progress(&share, &ShareController::progressChanged);

        // Primera vez: carpeta nueva con el mismo id, manifiesto, sync.json y fotos.
        const auto first = openAndWait(share, server.port(), key_, ana->session.id);
        QVERIFY2(first, qPrintable(first ? QString() : first.error()));
        QVERIFY(first->startsWith(localRoot.path()));
        auto copy = local.load(*first);
        QVERIFY(copy);
        QCOMPARE(copy->session.id, ana->session.id);
        QCOMPARE(copy->session.photos().size(), 2);
        QVERIFY(copy->session.photo(QStringLiteral("A.JPG"))->picked);
        QCOMPARE(copy->session.photo(QStringLiteral("A.JPG"))->rating, 3);
        QCOMPARE(readFile(copy->photoPath(QStringLiteral("B.JPG"))), bytesFor('B'));
        QVERIFY(QFile::exists(SyncSidecar::pathFor(*first)));
        QCOMPARE(share.done(), 2);
        QCOMPARE(share.total(), 2);
        QVERIFY(!share.busy());
        QVERIFY(progress.count() >= 2);

        // A sigue: una foto nueva y un cambio de estrellas. B borró una de sus copias.
        ana->session.addPhoto(QStringLiteral("C.JPG"), QDateTime::currentDateTimeUtc());
        QVERIFY(writeFile(ana->photoPath(QStringLiteral("C.JPG")), bytesFor('C')));
        ana->session.setRating(QStringLiteral("B.JPG"), 5);
        QVERIFY(remote.save(*ana));
        QVERIFY(QFile::remove(copy->photoPath(QStringLiteral("A.JPG"))));
        const QByteArray untouchedB = readFile(copy->photoPath(QStringLiteral("B.JPG")));

        // Segunda vez: la misma carpeta, solo lo que falta.
        const auto second = openAndWait(share, server.port(), key_, ana->session.id);
        QVERIFY2(second, qPrintable(second ? QString() : second.error()));
        QCOMPARE(*second, *first);
        QCOMPARE(share.total(), 2);  // A.JPG y C.JPG; B.JPG ya estaba
        copy = local.load(*second);
        QVERIFY(copy);
        QCOMPARE(copy->session.photos().size(), 3);
        QCOMPARE(copy->session.photo(QStringLiteral("B.JPG"))->rating, 5);
        QCOMPARE(readFile(copy->photoPath(QStringLiteral("A.JPG"))), bytesFor('A'));
        QCOMPARE(readFile(copy->photoPath(QStringLiteral("C.JPG"))), bytesFor('C'));
        QCOMPARE(readFile(copy->photoPath(QStringLiteral("B.JPG"))), untouchedB);
        QCOMPARE(local.list().size(), 1);
    }

    void followingBringsANewPhotoInUnderFiveSeconds() {
        QTemporaryDir remoteRoot;
        QTemporaryDir localRoot;
        SessionStore remote(remoteRoot.path());
        remote.setStation(QStringLiteral("puesto-a"), QStringLiteral("A"));
        SessionStore local(localRoot.path());
        local.setStation(QStringLiteral("puesto-b"), QStringLiteral("B"));
        auto ana = remote.create(QStringLiteral("Ana"), QDateTime::currentDateTimeUtc());
        QVERIFY(ana);
        ana->session.addPhoto(QStringLiteral("A.JPG"), QDateTime::currentDateTimeUtc());
        QVERIFY(writeFile(ana->photoPath(QStringLiteral("A.JPG")), bytesFor('A')));
        QVERIFY(remote.save(*ana));

        PeerServer server;
        server.setStore(remote);
        QVERIFY(server.start(QHostAddress::LocalHost, key_, 0));
        ShareController share;
        share.setStore(local);
        const auto folder = openAndWait(share, server.port(), key_, ana->session.id);
        QVERIFY2(folder, qPrintable(folder ? QString() : folder.error()));

        // B sigue la sesión abierta; A está en línea y la tiene.
        QSignalSpy copied(&share, &ShareController::photoCopied);
        share.setFollowSources(
            key_, {{QHostAddress(QHostAddress::LocalHost), server.port(), {ana->session.id}}});
        share.follow(ana->session.id, *folder);
        QVERIFY(!copied.wait(500));  // A.JPG ya estaba: nada que traer

        // A dispara: la foto aparece en B en menos de 5 s, con el mismo id.
        const QDateTime shot = QDateTime::currentDateTimeUtc();
        ana->session.addPhoto(QStringLiteral("C.JPG"), shot);
        ana->session.setCamera(QStringLiteral("C.JPG"), QStringLiteral("Sony A7 IV"));
        QVERIFY(writeFile(ana->photoPath(QStringLiteral("C.JPG")), bytesFor('C')));
        QVERIFY(remote.save(*ana));
        QVERIFY(copied.wait(5'000));
        const QString path = copied.at(0).at(0).toString();
        QCOMPARE(QFileInfo(path).fileName(), QStringLiteral("C.JPG"));
        QCOMPARE(readFile(path), bytesFor('C'));
        QCOMPARE(copied.at(0).at(1).toDateTime().toMSecsSinceEpoch(), shot.toMSecsSinceEpoch());
        QCOMPARE(copied.at(0).at(2).toString(), QStringLiteral("Sony A7 IV"));
        const auto mine = SyncSidecar::load(*folder);
        const auto theirs = SyncSidecar::load(ana->folder);
        QVERIFY(mine && theirs);
        QCOMPARE(mine->photoId(QStringLiteral("C.JPG")), theirs->photoId(QStringLiteral("C.JPG")));

        // La siguiente vuelta no la trae otra vez; al dejar de seguir, nada más.
        QVERIFY(!copied.wait(ShareController::kFollowMs + 500));
        QCOMPARE(copied.count(), 1);
        share.stopFollowing();
        QVERIFY(share.followedSession().isEmpty());
    }

    void marksTravelBothWaysAndTheLatestWins() {
        QTemporaryDir rootA;
        QTemporaryDir rootB;
        SessionStore storeA(rootA.path());
        storeA.setStation(QStringLiteral("puesto-a"), QStringLiteral("A"));
        SessionStore storeB(rootB.path());
        storeB.setStation(QStringLiteral("puesto-b"), QStringLiteral("B"));
        auto ana = storeA.create(QStringLiteral("Ana"), QDateTime::currentDateTimeUtc());
        QVERIFY(ana);
        for (const QString& name : {QStringLiteral("A.JPG"), QStringLiteral("B.JPG")}) {
            ana->session.addPhoto(name, QDateTime::currentDateTimeUtc());
            QVERIFY(writeFile(ana->photoPath(name), bytesFor(name.at(0).unicode())));
        }
        QVERIFY(storeA.save(*ana));
        const QString id = ana->session.id;

        PeerServer serverA;
        serverA.setStore(storeA);
        QVERIFY(serverA.start(QHostAddress::LocalHost, key_, 0));
        PeerServer serverB;
        serverB.setStore(storeB);
        QVERIFY(serverB.start(QHostAddress::LocalHost, key_, 0));
        ShareController shareA;
        shareA.setStore(storeA);
        ShareController shareB;
        shareB.setStore(storeB);
        connect(&serverA, &PeerServer::changesReceived, &shareA, &ShareController::mergeRemote);
        connect(&serverB, &PeerServer::changesReceived, &shareB, &ShareController::mergeRemote);
        const auto folderB = openAndWait(shareB, serverA.port(), key_, id);
        QVERIFY2(folderB, qPrintable(folderB ? QString() : folderB.error()));

        // B sigue la sesión en A: trae lo de A y le manda lo suyo.
        shareB.setFollowSources(key_, {{QHostAddress(QHostAddress::LocalHost), serverA.port(), {id}}});
        shareB.follow(id, *folderB);
        const auto markOf = [](const SessionStore& store, const QString& folder, const QString& file) {
            auto opened = store.load(folder, false);
            const Photo* photo = opened ? opened->session.photo(file) : nullptr;
            return photo ? std::pair{photo->picked, photo->rating} : std::pair{false, -1};
        };
        const auto edit = [](const SessionStore& store, const QString& folder,
                             const std::function<void(Session&)>& change) {
            auto opened = store.load(folder, false);
            if (!opened) return false;
            change(opened->session);
            return store.save(*opened).has_value();
        };

        // Elegir en A se ve en B.
        QVERIFY(edit(storeA, ana->folder, [](Session& s) { s.setPicked(QStringLiteral("A.JPG"), true); }));
        QTRY_VERIFY_WITH_TIMEOUT(markOf(storeB, *folderB, QStringLiteral("A.JPG")).first, 5'000);

        // Estrellas en B se ven en A.
        QVERIFY(edit(storeB, *folderB, [](Session& s) { s.setRating(QStringLiteral("B.JPG"), 4); }));
        QTRY_COMPARE_WITH_TIMEOUT(markOf(storeA, ana->folder, QStringLiteral("B.JPG")).second, 4, 5'000);

        // Conflicto: los dos cambian A.JPG; gana el último (B), en los dos puestos.
        QVERIFY(edit(storeA, ana->folder, [](Session& s) { s.setRating(QStringLiteral("A.JPG"), 2); }));
        QTest::qWait(5);
        QVERIFY(edit(storeB, *folderB, [](Session& s) { s.setRating(QStringLiteral("A.JPG"), 5); }));
        QTRY_COMPARE_WITH_TIMEOUT(markOf(storeA, ana->folder, QStringLiteral("A.JPG")).second, 5, 8'000);
        QTRY_COMPARE_WITH_TIMEOUT(markOf(storeB, *folderB, QStringLiteral("A.JPG")).second, 5, 8'000);
        QVERIFY(markOf(storeA, ana->folder, QStringLiteral("A.JPG")).first);
        shareB.stopFollowing();
    }

    void withoutNetworkChangesWaitAndCatchUpWhenThePeerReturns() {
        QTemporaryDir rootA;
        QTemporaryDir rootB;
        SessionStore storeA(rootA.path());
        storeA.setStation(QStringLiteral("puesto-a"), QStringLiteral("A"));
        SessionStore storeB(rootB.path());
        storeB.setStation(QStringLiteral("puesto-b"), QStringLiteral("B"));
        auto ana = storeA.create(QStringLiteral("Ana"), QDateTime::currentDateTimeUtc());
        QVERIFY(ana);
        ana->session.addPhoto(QStringLiteral("A.JPG"), QDateTime::currentDateTimeUtc());
        QVERIFY(writeFile(ana->photoPath(QStringLiteral("A.JPG")), bytesFor('A')));
        QVERIFY(storeA.save(*ana));
        const QString id = ana->session.id;

        auto serverA = std::make_unique<PeerServer>();
        serverA->setStore(storeA);
        QVERIFY(serverA->start(QHostAddress::LocalHost, key_, 0));
        const quint16 port = serverA->port();
        ShareController copier;
        copier.setStore(storeB);
        const auto folderB = openAndWait(copier, port, key_, id);
        QVERIFY2(folderB, qPrintable(folderB ? QString() : folderB.error()));
        const QVector<ShareController::FollowSource> sources{
            {QHostAddress(QHostAddress::LocalHost), port, {id}}};
        const auto ratingOf = [](const SessionStore& store, const QString& folder) {
            auto opened = store.load(folder, false);
            const Photo* photo = opened ? opened->session.photo(QStringLiteral("A.JPG")) : nullptr;
            return photo ? photo->rating : -1;
        };

        {
            ShareController shareB;
            shareB.setStore(storeB);
            shareB.setFollowSources(key_, sources);
            shareB.follow(id, *folderB);
            // La primera vuelta llega a todos: queda anotado lo mandado.
            const QString pushed = QDir(*folderB).filePath(QStringLiteral(".tetherstudio/pushed.json"));
            QTRY_VERIFY_WITH_TIMEOUT(QFileInfo::exists(pushed), 5'000);
            QCOMPARE(shareB.pending(), 0);

            // El otro puesto se apaga; aquí se sigue marcando.
            serverA.reset();
            auto opened = storeB.load(*folderB, false);
            QVERIFY(opened);
            opened->session.setRating(QStringLiteral("A.JPG"), 3);
            QVERIFY(storeB.save(*opened));
            QTRY_COMPARE_WITH_TIMEOUT(shareB.pending(), 1, 5'000);
        }

        // La cola sobrevive a cerrar la app.
        ShareController shareB;
        shareB.setStore(storeB);
        shareB.setFollowSources(key_, sources);
        shareB.follow(id, *folderB);
        QCOMPARE(shareB.pending(), 1);

        // Vuelve el otro puesto: se pone al día solo.
        serverA = std::make_unique<PeerServer>();
        serverA->setStore(storeA);
        ShareController shareA;
        shareA.setStore(storeA);
        connect(serverA.get(), &PeerServer::changesReceived, &shareA, &ShareController::mergeRemote);
        QVERIFY(serverA->start(QHostAddress::LocalHost, key_, port));
        QTRY_COMPARE_WITH_TIMEOUT(ratingOf(storeA, ana->folder), 3, 8'000);
        QTRY_COMPARE_WITH_TIMEOUT(shareB.pending(), 0, 8'000);
        shareB.stopFollowing();
    }

    // ✔ Selección P018: los cambios del móvil dicen de qué dispositivo vienen.
    void changesMayCarryTheDeviceThatSentThem() {
        QTemporaryDir root;
        SessionStore store(root.path());
        store.setStation(QStringLiteral("puesto-a"), QStringLiteral("A"));
        auto ana = store.create(QStringLiteral("Ana"), QDateTime::currentDateTimeUtc());
        QVERIFY(ana);
        ana->session.addPhoto(QStringLiteral("A.JPG"), QDateTime::currentDateTimeUtc());
        QVERIFY(writeFile(ana->photoPath(QStringLiteral("A.JPG")), bytesFor(3)));
        QVERIFY(store.save(*ana));
        const QString photoId = SyncSidecar::load(ana->folder)->photoId(QStringLiteral("A.JPG"));
        QVERIFY(!photoId.isEmpty());

        PeerServer server;
        server.setStore(store);
        QVERIFY(server.start(QHostAddress::LocalHost, key_, 0));
        ShareController share;
        share.setStore(store);
        connect(&server, &PeerServer::changesReceived, &share, &ShareController::mergeRemote);

        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        const auto rating = [&](int stars, int step) {
            const QString hlc = QStringLiteral("%1:0:movil").arg(now + 1000 * step);
            return QJsonObject{{photoId, QJsonObject{{QStringLiteral("rating"), QJsonArray{stars, hlc}}}}};
        };
        const auto ratingNow = [&] {
            auto opened = store.load(ana->folder, false);
            const Photo* photo = opened ? opened->session.photo(QStringLiteral("A.JPG")) : nullptr;
            return photo ? photo->rating : -1;
        };
        const auto lastDevice = [&] {
            return SyncSidecar::load(ana->folder)->json().value(QStringLiteral("lastDevice")).toObject();
        };
        const QString deviceId = QUuid::createUuid().toString(QUuid::WithoutBraces);
        const QJsonObject device{{QStringLiteral("id"), deviceId},
                                 {QStringLiteral("name"), QStringLiteral("Móvil de Ana")},
                                 {QStringLiteral("mode"), QStringLiteral("client")}};

        // Con dispositivo: se mezcla igual y queda anotado como el último de la sesión.
        QCOMPARE(postChanges(server.port(), key_, ana->session.id,
                             {{QStringLiteral("registers"), rating(4, 1)}, {QStringLiteral("device"), device}}),
                 202);
        QTRY_COMPARE(ratingNow(), 4);
        QCOMPARE(lastDevice(), device);

        // Sin dispositivo (otro puesto): se mezcla y el último dispositivo no cambia.
        QCOMPARE(postChanges(server.port(), key_, ana->session.id,
                             {{QStringLiteral("registers"), rating(5, 2)}}),
                 202);
        QTRY_COMPARE(ratingNow(), 5);
        QCOMPARE(lastDevice(), device);

        // Un dispositivo roto rechaza el cambio entero, sin tocar sync.json.
        const QByteArray before = readFile(SyncSidecar::pathFor(ana->folder));
        const auto with = [&](const char* key, const QJsonValue& value) {
            QJsonObject broken = device;
            broken.insert(QLatin1String(key), value);
            return broken;
        };
        const QList<QJsonValue> broken{
            QStringLiteral("móvil"),
            with("id", QStringLiteral("no-es-un-uuid")),
            with("name", QString(41, QLatin1Char('x'))),
            with("name", QString()),
            with("name", QStringLiteral("Ana\nCaja")),                                 // control
            with("name", QStringLiteral("Ana") + QChar(0x202E) + QStringLiteral("x")),  // bidi
            with("mode", QStringLiteral("jefe")),
            with("mode", 1),
        };
        for (const QJsonValue& bad : broken)
            QCOMPARE(postChanges(server.port(), key_, ana->session.id,
                                 {{QStringLiteral("registers"), rating(1, 3)}, {QStringLiteral("device"), bad}}),
                     400);
        QTest::qWait(200);
        QCOMPARE(readFile(SyncSidecar::pathFor(ana->folder)), before);
        QCOMPARE(ratingNow(), 5);

        // Un sync.json ilegible no se pisa con uno vacío al anotar el dispositivo.
        const QByteArray unreadable("{ esto no es JSON");
        QVERIFY(writeFile(SyncSidecar::pathFor(ana->folder), unreadable));
        QCOMPARE(postChanges(server.port(), key_, ana->session.id,
                             {{QStringLiteral("registers"), QJsonObject()}, {QStringLiteral("device"), device}}),
                 202);
        QTest::qWait(200);
        QCOMPARE(readFile(SyncSidecar::pathFor(ana->folder)), unreadable);
    }

    void aPhotoDeletedOnOneStationGoesAwayOnBothAndDoesNotComeBack() {
        QTemporaryDir rootA;
        QTemporaryDir rootB;
        SessionStore storeA(rootA.path());
        storeA.setStation(QStringLiteral("puesto-a"), QStringLiteral("A"));
        storeA.setUseTrash(false);  // en la app, papelera
        SessionStore storeB(rootB.path());
        storeB.setStation(QStringLiteral("puesto-b"), QStringLiteral("B"));
        storeB.setUseTrash(false);
        auto ana = storeA.create(QStringLiteral("Ana"), QDateTime::currentDateTimeUtc());
        QVERIFY(ana);
        for (const QString& name : {QStringLiteral("A.JPG"), QStringLiteral("B.JPG"), QStringLiteral("C.JPG")}) {
            ana->session.addPhoto(name, QDateTime::currentDateTimeUtc());
            QVERIFY(writeFile(ana->photoPath(name), bytesFor(name.at(0).unicode())));
        }
        QVERIFY(storeA.save(*ana));
        const QString id = ana->session.id;

        PeerServer serverA;
        serverA.setStore(storeA);
        QVERIFY(serverA.start(QHostAddress::LocalHost, key_, 0));
        ShareController shareA;
        shareA.setStore(storeA);
        connect(&serverA, &PeerServer::changesReceived, &shareA, &ShareController::mergeRemote);
        ShareController shareB;
        shareB.setStore(storeB);
        const auto folderB = openAndWait(shareB, serverA.port(), key_, id);
        QVERIFY2(folderB, qPrintable(folderB ? QString() : folderB.error()));

        // Borrar como lo hace la app: el archivo fuera, la sesión guardada y el borrado anotado.
        const auto remove = [](const SessionStore& store, const QString& folder, const QString& file) {
            auto opened = store.load(folder, false);
            if (!opened) return false;
            const QString photoId = SyncSidecar::load(folder)->photoId(file);
            QFile::remove(opened->photoPath(file));
            opened->session.removePhoto(file);
            return store.save(*opened).has_value() && store.recordDeleted(folder, {photoId}).has_value();
        };
        const auto has = [](const SessionStore& store, const QString& folder, const QString& file) {
            auto opened = store.load(folder, false);
            return opened && (opened->session.photo(file) || QFileInfo::exists(opened->photoPath(file)));
        };
        QVERIFY(remove(storeA, ana->folder, QStringLiteral("A.JPG")));  // en el seguido
        QVERIFY(remove(storeB, *folderB, QStringLiteral("B.JPG")));     // en el que sigue

        shareB.setFollowSources(key_, {{QHostAddress(QHostAddress::LocalHost), serverA.port(), {id}}});
        shareB.follow(id, *folderB);
        QTRY_VERIFY_WITH_TIMEOUT(!has(storeB, *folderB, QStringLiteral("A.JPG")), 5'000);
        QTRY_VERIFY_WITH_TIMEOUT(!has(storeA, ana->folder, QStringLiteral("B.JPG")), 5'000);
        // Varias vueltas más: ninguna vuelve.
        QTest::qWait(2 * ShareController::kFollowMs + 500);
        QVERIFY(!has(storeB, *folderB, QStringLiteral("A.JPG")));
        QVERIFY(!has(storeB, *folderB, QStringLiteral("B.JPG")));
        QVERIFY(!has(storeA, ana->folder, QStringLiteral("B.JPG")));
        QVERIFY(has(storeA, ana->folder, QStringLiteral("C.JPG")));
        QVERIFY(has(storeB, *folderB, QStringLiteral("C.JPG")));
        shareB.stopFollowing();
    }

    void profilesAreOfferedWithoutPinAndImportedByUuid() {
        QTemporaryDir dir;
        // Puesto A: dos perfiles; el primero con PIN y modo cliente.
        QSettings settingsA(dir.filePath("a.ini"), QSettings::IniFormat);
        StudioProfiles profilesA(&settingsA);
        const QString id = profilesA.create(QStringLiteral("Kg.Encuadre"));
        QVERIFY(profilesA.update(QStringLiteral("pinSalt"), QStringLiteral("00ff")));
        QVERIFY(profilesA.update(QStringLiteral("pinHash"), QString(64, QLatin1Char('a'))));
        QVERIFY(profilesA.update(QStringLiteral("clientMode"), true));
        const QString other = profilesA.create(QStringLiteral("Otro"));

        PeerServer server;
        ShareController::offerProfiles(server, &profilesA);
        const auto started = server.start(QHostAddress::LocalHost, key_, 0);
        QVERIFY2(started, qPrintable(started ? QString() : started.error()));

        // La lista: id y nombre de cada perfil.
        PeerClient client(QHostAddress(QHostAddress::LocalHost), key_, server.port());
        std::optional<Result<QVector<PeerProfile>>> listed;
        client.profiles([&](Result<QVector<PeerProfile>> r) { listed = std::move(r); });
        QTRY_VERIFY_WITH_TIMEOUT(listed.has_value(), kTimeoutMs);
        QVERIFY2(*listed, qPrintable(*listed ? QString() : listed->error()));
        QCOMPARE((*listed)->size(), 2);
        QCOMPARE((*listed)->at(0).id, id);
        QCOMPARE((*listed)->at(0).name, QStringLiteral("Kg.Encuadre"));
        QCOMPARE((*listed)->at(1).id, other);

        // El archivo nunca lleva el PIN.
        std::optional<Result<QByteArray>> file;
        client.profileFile(id, [&](Result<QByteArray> r) { file = std::move(r); });
        QTRY_VERIFY_WITH_TIMEOUT(file.has_value(), kTimeoutMs);
        QVERIFY2(*file, qPrintable(*file ? QString() : file->error()));
        QVERIFY((*file)->contains("tetherstudio-profile"));
        QVERIFY(!(*file)->contains("pinHash"));

        // Puesto B lo importa por su UUID: mismo id, sin PIN ni modo cliente.
        QSettings settingsB(dir.filePath("b.ini"), QSettings::IniFormat);
        StudioProfiles profilesB(&settingsB);
        ShareController share;
        share.setProfiles(&profilesB, dir.filePath("marcas"));
        QSignalSpy imported(&share, &ShareController::profileImported);
        share.importProfile(QHostAddress(QHostAddress::LocalHost), key_, server.port(), id);
        QVERIFY(imported.wait(kTimeoutMs));
        QCOMPARE(imported.at(0).at(1).toString(), QString());
        QCOMPARE(imported.at(0).at(0).toString(), id);
        QCOMPARE(profilesB.all().size(), 1);
        const StudioProfile copy = profilesB.all().at(0);
        QCOMPARE(copy.id, id);
        QCOMPARE(copy.name, QStringLiteral("Kg.Encuadre"));
        QVERIFY(copy.pinHash.isEmpty());
        QVERIFY(!copy.clientMode);

        // Un UUID que A no tiene, o algo que no es un UUID: error y nada nuevo.
        share.importProfile(QHostAddress(QHostAddress::LocalHost), key_, server.port(),
                            QUuid::createUuid().toString(QUuid::WithoutBraces));
        QVERIFY(imported.wait(kTimeoutMs));
        QVERIFY(!imported.at(1).at(1).toString().isEmpty());
        share.importProfile(QHostAddress(QHostAddress::LocalHost), key_, server.port(),
                            QStringLiteral("../ajustes"));
        QVERIFY(imported.wait(kTimeoutMs));
        QVERIFY(!imported.at(2).at(1).toString().isEmpty());
        QCOMPARE(profilesB.all().size(), 1);
    }

    void aWrongKeyFailsWithoutCreatingAnything() {
        QTemporaryDir remoteRoot;
        QTemporaryDir localRoot;
        SessionStore remote(remoteRoot.path());
        auto ana = remote.create(QStringLiteral("Ana"), QDateTime::currentDateTimeUtc());
        QVERIFY(ana);
        PeerServer server;
        server.setStore(remote);
        QVERIFY(server.start(QHostAddress::LocalHost, key_, 0));

        ShareController share;
        share.setStore(SessionStore(localRoot.path()));
        const auto opened = openAndWait(share, server.port(), StudioKey::generate(), ana->session.id);
        QVERIFY(!opened);
        QVERIFY(QDir(localRoot.path()).entryList(QDir::Dirs | QDir::NoDotAndDotDot).isEmpty());
        QVERIFY(!share.busy());
    }

    void openingTheSessionAlreadyFollowedDoesNotCopyItAgain() {
        // P085 (C++ A3): «Abrir aquí» sobre la sesión que ya se sigue no hace otra copia.
        QTemporaryDir localRoot;
        SessionStore local(localRoot.path());
        auto ana = local.create(QStringLiteral("Ana"), QDateTime::currentDateTimeUtc());
        QVERIFY(ana);
        ShareController share;
        share.setStore(local);
        share.follow(ana->session.id, ana->folder);
        // Puerto 1: si intentara copiar, fallaría por la red.
        const auto opened = openAndWait(share, 1, key_, ana->session.id);
        QVERIFY2(opened, qPrintable(opened ? QString() : opened.error()));
        QCOMPARE(*opened, ana->folder);
        QCOMPARE(QDir(localRoot.path()).entryList(QDir::Dirs | QDir::NoDotAndDotDot).size(), 1);
    }

    void withoutAStoreItFails() {
        ShareController share;
        const auto opened = openAndWait(share, 1, key_, QStringLiteral("x"));
        QVERIFY(!opened);
    }
};

QTEST_MAIN(TestShareController)
#include "tst_share_controller.moc"

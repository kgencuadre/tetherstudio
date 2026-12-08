#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QSignalSpy>
#include <QSysInfo>
#include <QTcpServer>
#include <QTemporaryDir>
#include <QUuid>
#include <QtTest>
#include <memory>

#include "app/StationController.h"
#include "app/ShareController.h"
#include "app/StudioSessionList.h"
#include "core/network/MobileLink.h"
#include "core/network/StudioKey.h"
#include "core/session/SessionStore.h"

using namespace tetherstudio;

namespace {

quint16 freePort() {
    QTcpServer probe;
    probe.listen(QHostAddress::LocalHost, 0);
    return probe.serverPort();
}

/// Los vecinos que `station` ve en línea, por su nombre.
QStringList onlineNames(const StationController& station) {
    QStringList names;
    for (const QVariant& v : station.peers()) {
        const QVariantMap peer = v.toMap();
        if (peer.value("online").toBool()) names << peer.value("name").toString();
    }
    return names;
}

/// `GET /peer/v1/peers` del puesto en ese puerto local: nombre → entrada.
QMap<QString, QJsonObject> peersOf(quint16 port, const QString& key) {
    QNetworkAccessManager net;
    QNetworkRequest request(QUrl(QStringLiteral("http://127.0.0.1:%1/peer/v1/peers").arg(port)));
    request.setRawHeader("Authorization", "Bearer " + key.toUtf8());
    std::unique_ptr<QNetworkReply> reply(net.get(request));
    QSignalSpy done(reply.get(), &QNetworkReply::finished);
    if (!reply->isFinished() && !done.wait(5'000)) return {};
    if (reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() != 200) return {};
    QMap<QString, QJsonObject> byName;
    for (const QJsonValue& v : QJsonDocument::fromJson(reply->readAll()).object().value("peers").toArray())
        byName.insert(v.toObject().value("name").toString(), v.toObject());
    return byName;
}

}  // namespace

// Identidad de este equipo en el estudio: id fijo, nombre y color editables.
class TstStationController : public QObject {
    Q_OBJECT

private slots:
    // Módulo «Sesiones del estudio»: una sola lista, la más nueva primero, con buscador
    // y filtro por equipo; solo los equipos en línea.
    void studioSessionsAreOneListNewestFirstWithSearchAndStationFilter() {
        const auto session = [](const char* id, const char* name, const char* when) {
            return QVariantMap{{"id", id}, {"name", name}, {"createdAt", when},
                               {"photoCount", 3}, {"here", false}};
        };
        const QVariantList peers{
            QVariantMap{{"host", "pc"}, {"name", "Puesto PC"}, {"color", "#ff0000"}, {"online", true},
                        {"sessions", QVariantList{session("1", "José Pérez", "2026-12-01T10:00:00Z"),
                                                  session("2", "Boda Ana", "2026-12-05T09:00:00Z")}}},
            QVariantMap{{"host", "mac"}, {"name", "Puesto Mac"}, {"color", "#00ff00"}, {"online", true},
                        {"sessions", QVariantList{session("3", "Ana y Luis", "2026-12-03T12:00:00Z")}}},
            QVariantMap{{"host", "off"}, {"name", "off"}, {"online", false},
                        {"sessions", QVariantList{session("4", "Ana apagada", "2026-12-06T12:00:00Z")}}},
        };
        const auto ids = [](const QVariantList& list) {
            QStringList out;
            for (const QVariant& v : list) out << v.toMap().value("id").toString();
            return out;
        };

        const QVariantList all = studioSessionList(peers, {}, {});
        QCOMPARE(ids(all), (QStringList{"2", "3", "1"}));
        // Cada fila dice de qué equipo es.
        QCOMPARE(all.first().toMap().value("stationName").toString(), QString("Puesto PC"));
        QCOMPARE(all.first().toMap().value("host").toString(), QString("pc"));
        QCOMPARE(all.first().toMap().value("stationColor").toString(), QString("#ff0000"));

        QCOMPARE(ids(studioSessionList(peers, "ana", {})), (QStringList{"2", "3"}));
        // Sin distinguir acentos ni mayúsculas.
        QCOMPARE(ids(studioSessionList(peers, "JOSE perez", {})), QStringList{"1"});
        QCOMPARE(ids(studioSessionList(peers, "  ", "mac")), QStringList{"3"});
        QCOMPARE(ids(studioSessionList(peers, "boda", "mac")), QStringList{});
    }

    void init() {
        dir_ = std::make_unique<QTemporaryDir>();
        settings_ = std::make_unique<QSettings>(dir_->filePath("t.ini"), QSettings::IniFormat);
    }

    void defaultsAreANewIdTheSystemNameAndAColor() {
        StationController station(settings_.get());
        QVERIFY(!QUuid::fromString(station.stationId()).isNull());
        QCOMPARE(station.name(), QSysInfo::machineHostName());
        QVERIFY(QColor::isValidColorName(station.color()));
        // El id se guarda al crearse, para que no cambie entre arranques.
        QCOMPARE(settings_->value("sync/stationId").toString(), station.stationId());
    }

    void identityPersistsAcrossRestarts() {
        QString id;
        {
            StationController station(settings_.get());
            id = station.stationId();
            station.setName("Puesto Ventana");
            station.setColor("#3fa34d");
        }
        StationController again(settings_.get());
        QCOMPARE(again.stationId(), id);
        QCOMPARE(again.name(), QString("Puesto Ventana"));
        QCOMPARE(again.color(), QString("#3fa34d"));
        QCOMPARE(settings_->value("station/name").toString(), QString("Puesto Ventana"));
        QCOMPARE(settings_->value("station/color").toString(), QString("#3fa34d"));
    }

    void keepsAnIdSavedByAnOlderVersion() {
        const QString old = QUuid::createUuid().toString(QUuid::WithoutBraces);
        settings_->setValue("sync/stationId", old);
        StationController station(settings_.get());
        QCOMPARE(station.stationId(), old);
    }

    void brokenValuesFallBackToDefaults() {
        settings_->setValue("sync/stationId", "no-es-un-uuid");
        settings_->setValue("station/name", "   ");
        settings_->setValue("station/color", "rojizo");
        StationController station(settings_.get());
        QVERIFY(!QUuid::fromString(station.stationId()).isNull());
        QCOMPARE(station.name(), QSysInfo::machineHostName());
        QVERIFY(QColor::isValidColorName(station.color()));
    }

    void invalidEditsAreIgnoredAndValidOnesNotify() {
        StationController station(settings_.get());
        QSignalSpy spy(&station, &StationController::changed);
        station.setName("  ");
        station.setColor("no-color");
        QCOMPARE(spy.count(), 0);
        station.setName("  Puesto 2 ");
        QCOMPARE(station.name(), QString("Puesto 2"));
        station.setName("Puesto 2");
        QCOMPARE(spy.count(), 1);
        station.setName(QString(200, QChar('x')));
        QCOMPARE(station.name().size(), StationController::kMaxNameLength);
    }

    void studioKeyIsCreatedAndPasteValidates() {
        QString key;
        {
            StationController station(settings_.get());
            key = station.studioKey();
            QVERIFY(StudioKey::isValid(key));
            QSignalSpy spy(&station, &StationController::sharingChanged);
            QVERIFY(!station.pasteKey("no es una clave"));
            QCOMPARE(station.studioKey(), key);
            QCOMPARE(spy.count(), 0);
            const QString other = StudioKey::generate();
            QVERIFY(station.pasteKey(QString("  ") + other.toLower() + " "));
            QVERIFY(StudioKey::matches(station.studioKey(), other));
            key = station.studioKey();
            QCOMPARE(spy.count(), 1);
        }
        StationController again(settings_.get());
        QCOMPARE(again.studioKey(), key);
    }

    void sharingIsOffByDefaultAndPersists() {
        {
            StationController station(settings_.get());
            QVERIFY(!station.sharing());
            QVERIFY(station.peers().isEmpty());
            station.setSharing(true);
            QVERIFY(station.sharing());
        }
        StationController again(settings_.get());
        QVERIFY(again.sharing());
    }

    // ✔ Selección P020: «Conectar un móvil» solo con «Compartir» y con la clave del estudio.
    void mobileLinkNeedsSharingAndCarriesTheKey() {
        StationController station(settings_.get());
        station.useLocalTest(freePort(), {});
        QVERIFY(station.mobileLink().isEmpty());
        QVERIFY(station.mobileQr().isEmpty());
        QSignalSpy spy(&station, &StationController::sharingChanged);
        station.setSharing(true);
        QTRY_COMPARE(station.shareState(), QString("on"));
        QVERIFY(spy.count() > 0);
        const auto link = MobileLink::parse(station.mobileLink());
        QVERIFY2(link, qPrintable(link ? QString() : link.error()));
        QVERIFY(StudioKey::matches(link->key, station.studioKey()));
        QVERIFY(station.mobileQr().startsWith(QStringLiteral("data:image/png;base64,")));
        station.setSharing(false);
        QVERIFY(station.mobileLink().isEmpty());
    }

    // ✔ P077: dos instancias locales (puertos distintos, modo prueba) se ven.
    void twoLocalStationsSeeEachOther() {
        QTemporaryDir dirB;
        QSettings settingsB(dirB.filePath("b.ini"), QSettings::IniFormat);
        StationController a(settings_.get());
        StationController b(&settingsB);
        a.setName("Puesto A");
        b.setName("Puesto B");
        QVERIFY(b.pasteKey(a.studioKey()));
        const quint16 portA = freePort();
        const quint16 portB = freePort();
        a.useLocalTest(portA, {portB});
        b.useLocalTest(portB, {portA});
        a.setSharing(true);
        b.setSharing(true);
        QTRY_COMPARE(onlineNames(a), QStringList{"Puesto B"});
        QTRY_COMPARE(onlineNames(b), QStringList{"Puesto A"});
        QCOMPARE(a.shareState(), QString("on"));

        // B deja de compartir: A lo ve apagado en la siguiente consulta.
        b.setSharing(false);
        QVERIFY(b.peers().isEmpty());
        a.refresh();
        QTRY_COMPARE(onlineNames(a), QStringList{});
        QCOMPARE(a.peers().size(), 1);
        QCOMPARE(b.shareState(), QString("off"));
    }

    // ✔ Selección P016: el móvil conoce todo el estudio preguntando a un solo puesto.
    void eachStationListsTheOtherAndItself() {
        QTemporaryDir dirB;
        QSettings settingsB(dirB.filePath("b.ini"), QSettings::IniFormat);
        StationController a(settings_.get());
        StationController b(&settingsB);
        a.setName("Puesto A");
        b.setName("Puesto B");
        a.setColor("#aa0000");
        b.setColor("#00bb00");
        QVERIFY(b.pasteKey(a.studioKey()));
        const quint16 portA = freePort();
        const quint16 portB = freePort();
        a.useLocalTest(portA, {portB});
        b.useLocalTest(portB, {portA});
        a.setSharing(true);
        b.setSharing(true);
        QTRY_COMPARE(onlineNames(a), QStringList{"Puesto B"});
        QTRY_COMPARE(onlineNames(b), QStringList{"Puesto A"});

        const QString key = a.studioKey();
        for (const auto& [port, self] : {std::pair{portA, &a}, std::pair{portB, &b}}) {
            const QMap<QString, QJsonObject> peers = peersOf(port, key);
            QCOMPARE(peers.keys(), (QStringList{"Puesto A", "Puesto B"}));
            QCOMPARE(peers["Puesto A"].value("stationId").toString(), a.stationId());
            QCOMPARE(peers["Puesto B"].value("stationId").toString(), b.stationId());
            QCOMPARE(peers["Puesto A"].value("color").toString(), QString("#aa0000"));
            QCOMPARE(peers["Puesto B"].value("color").toString(), QString("#00bb00"));
            QCOMPARE(peers["Puesto A"].value("address").toString(), QString("127.0.0.1"));
            QCOMPARE(peers["Puesto A"].value("port").toInt(), int(portA));
            QCOMPARE(peers["Puesto B"].value("port").toInt(), int(portB));
            QVERIFY(!peers[self->name()].value("host").toString().isEmpty());
        }
        // Sin la clave del estudio no se lista nada.
        QVERIFY(peersOf(portA, StudioKey::generate()).isEmpty());
    }

    // ✔ Selección P017: un puesto de protocolo 2 sigue compartiendo con uno de la 1.
    void aStationOfProtocolOneIsStillOnline() {
        StationController a(settings_.get());
        PeerServer old;
        old.setStation({QUuid::createUuid().toString(QUuid::WithoutBraces), "Puesto viejo", "#123456",
                        "1.0.0", 1});
        const quint16 portA = freePort();
        const quint16 portOld = freePort();
        QVERIFY(old.start(QHostAddress::LocalHost, a.studioKey(), portOld));
        a.useLocalTest(portA, {portOld});
        a.setSharing(true);
        QTRY_COMPARE(onlineNames(a), QStringList{"Puesto viejo"});
        QVERIFY(a.peers().first().toMap().value("detail").toString().isEmpty());
    }

    void aStationSeesTheOtherSessionsAndOpensOne() {
        QTemporaryDir dirB;
        QTemporaryDir rootA;
        QTemporaryDir rootB;
        QSettings settingsB(dirB.filePath("b.ini"), QSettings::IniFormat);
        StationController a(settings_.get());
        StationController b(&settingsB);
        a.setName("Puesto A");
        QVERIFY(b.pasteKey(a.studioKey()));
        SessionStore storeA(rootA.path());
        auto ana = storeA.create("Ana", QDateTime::currentDateTimeUtc());
        QVERIFY(ana);
        a.setStore(storeA);
        b.setStore(SessionStore(rootB.path()));
        const quint16 portA = freePort();
        const quint16 portB = freePort();
        a.useLocalTest(portA, {portB});
        b.useLocalTest(portB, {portA});
        a.setSharing(true);
        b.setSharing(true);

        // B ve la sesión de A dentro del grupo de A.
        const auto sessionsOfA = [&b] {
            const QVariantList peers = b.peers();
            return peers.isEmpty() ? QVariantList() : peers.first().toMap().value("sessions").toList();
        };
        QTRY_COMPARE(sessionsOfA().size(), 1);
        const QVariantMap remote = sessionsOfA().first().toMap();
        QCOMPARE(remote.value("id").toString(), ana->session.id);
        QCOMPARE(remote.value("name").toString(), QString("Ana"));
        QCOMPARE(remote.value("here").toBool(), false);

        // Abrirla la copia a la carpeta de B; después figura como «ya aquí».
        QSignalSpy finished(b.share(), &ShareController::finished);
        b.openRemote(b.peers().first().toMap().value("host").toString(), ana->session.id);
        QVERIFY(finished.wait(10'000));
        QCOMPARE(finished.first().at(1).toString(), QString());
        QVERIFY(finished.first().at(0).toString().startsWith(rootB.path()));
        b.refresh();
        QTRY_VERIFY(!sessionsOfA().isEmpty() && sessionsOfA().first().toMap().value("here").toBool());
    }

    void aNewerStationIsAnnounced() {
        // La versión de la app es de todo el proceso: B se presenta con la suya al crearse.
        const QString before = QCoreApplication::applicationVersion();
        QTemporaryDir dirB;
        QSettings settingsB(dirB.filePath("b.ini"), QSettings::IniFormat);
        QCoreApplication::setApplicationVersion("1.2.0");
        StationController b(&settingsB);
        b.setName("Puesto B");
        QCoreApplication::setApplicationVersion("1.1.0");
        StationController a(settings_.get());
        QVERIFY(b.pasteKey(a.studioKey()));
        const quint16 portA = freePort();
        const quint16 portB = freePort();
        a.useLocalTest(portA, {portB});
        b.useLocalTest(portB, {portA});
        a.setSharing(true);
        b.setSharing(true);
        QTRY_COMPARE(onlineNames(a), QStringList{"Puesto B"});
        QCOMPARE(a.versionNotice(), QString("Puesto B tiene la versión 1.2.0"));
        QCOMPARE(a.peers().first().toMap().value("version").toString(), QString("1.2.0"));
        // B ve a A con una más vieja: no avisa.
        QTRY_VERIFY(!onlineNames(b).isEmpty());
        QCOMPARE(b.versionNotice(), QString());
        QCoreApplication::setApplicationVersion(before);
    }

    void aStationWithAnotherKeyIsNotOnline() {
        QTemporaryDir dirB;
        QSettings settingsB(dirB.filePath("b.ini"), QSettings::IniFormat);
        StationController a(settings_.get());
        StationController b(&settingsB);  // otra clave
        const quint16 portA = freePort();
        const quint16 portB = freePort();
        a.useLocalTest(portA, {portB});
        b.useLocalTest(portB, {portA});
        a.setSharing(true);
        b.setSharing(true);
        QTRY_VERIFY(!a.peers().isEmpty() && !a.peers().first().toMap().value("detail").toString().isEmpty());
        QCOMPARE(onlineNames(a), QStringList{});
    }

private:
    std::unique_ptr<QTemporaryDir> dir_;
    std::unique_ptr<QSettings> settings_;
};

QTEST_GUILESS_MAIN(TstStationController)
#include "tst_station_controller.moc"

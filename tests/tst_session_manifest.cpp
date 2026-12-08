#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTimeZone>
#include <QtTest>

#include "core/session/SessionManifest.h"

using namespace tetherstudio;

class TstSessionManifest : public QObject {
    Q_OBJECT

    static Session sample() {
        Session s;
        s.id = "2f4c1d1e-0000-4000-8000-000000000001";
        s.name = "Retrato · Ana";
        s.createdAt = QDateTime::fromString("2026-11-27T10:00:00Z", Qt::ISODate);
        s.addPhoto("DSC0001.JPG", s.createdAt.addSecs(5));
        s.addPhoto("DSC0002.ARW", s.createdAt.addSecs(9));
        s.setPicked("DSC0001.JPG", true);
        s.setRating("DSC0002.ARW", 4);
        s.setRenderable("DSC0002.ARW", false);
        return s;
    }

private slots:
    void roundTripPreservesEverything() {
        const Session original = sample();
        const QByteArray json = SessionManifest::toJson(original);
        const auto parsed = SessionManifest::fromJson(json);
        QVERIFY2(parsed.has_value(), qPrintable(parsed ? QString() : parsed.error()));
        const Session& s = *parsed;
        QCOMPARE(s.id, original.id);
        QCOMPARE(s.name, original.name);
        QCOMPARE(s.createdAt, original.createdAt);
        QCOMPARE(s.photos().size(), 2);
        QCOMPARE(s.photo("DSC0001.JPG")->picked, true);
        QCOMPARE(s.photo("DSC0002.ARW")->rating, 4);
        QCOMPARE(s.photo("DSC0002.ARW")->renderable, false);
        QCOMPARE(s.photo("DSC0002.ARW")->arrivedAt, original.createdAt.addSecs(9));
    }

    void originProfileAndStationRoundTrip() {
        Session s = sample();
        s.origin = {"7d1f0c2a-1111-4222-8333-444455556666", "a1b2c3d4-0000-4000-8000-00000000abcd",
                    "Puesto 1"};
        const QByteArray json = SessionManifest::toJson(s);
        const QJsonObject o = QJsonDocument::fromJson(json).object();
        QCOMPARE(o.value("profileId").toString(), s.origin.profileId);
        QCOMPARE(o.value("createdOn").toObject().value("stationId").toString(), s.origin.stationId);
        QCOMPARE(o.value("createdOn").toObject().value("name").toString(), QString("Puesto 1"));
        const auto back = SessionManifest::fromJson(json);
        QVERIFY(back);
        QCOMPARE(back->origin.profileId, s.origin.profileId);
        QCOMPARE(back->origin.stationId, s.origin.stationId);
        QCOMPARE(back->origin.stationName, QString("Puesto 1"));
        // Sin origen (sesiones viejas o de Windows): nada se inventa ni se escribe.
        const QJsonObject plain =
            QJsonDocument::fromJson(SessionManifest::toJson(sample())).object();
        QVERIFY(!plain.contains("profileId"));
        QVERIFY(!plain.contains("createdOn"));
        QVERIFY(SessionManifest::fromJson(SessionManifest::toJson(sample()))
                    ->origin.profileId.isEmpty());
    }

    void cameraSurvivesRoundTrip() {
        Session s = sample();
        QVERIFY(s.setCamera("DSC0001.JPG", "  Sony\nA7 III\t "));  // se limpian los de control
        QVERIFY(!s.setCamera("no-existe.JPG", "Sony A7 III"));
        QCOMPARE(s.photo("DSC0001.JPG")->camera, QString("SonyA7 III"));
        const QByteArray json = SessionManifest::toJson(s);
        const QJsonObject info =
            QJsonDocument::fromJson(json).object().value("photoInfo").toObject();
        QCOMPARE(info.value("DSC0001.JPG").toObject().value("camera").toString(),
                 QString("SonyA7 III"));
        QVERIFY(!info.value("DSC0002.ARW").toObject().contains("camera"));  // sin cámara, sin clave
        const auto back = SessionManifest::fromJson(json);
        QVERIFY(back);
        QCOMPARE(back->photo("DSC0001.JPG")->camera, QString("SonyA7 III"));
        QVERIFY(back->photo("DSC0002.ARW")->camera.isEmpty());
        // Lo que llega de fuera también se limpia y se acota.
        const QJsonObject outside{
            {"schemaVersion", 2},
            {"photos", QJsonArray{"A.JPG"}},
            {"photoInfo",
             QJsonObject{{"A.JPG", QJsonObject{{"camera", QString(200, QLatin1Char('c'))}}}}}};
        const auto capped = SessionManifest::fromJson(QJsonDocument(outside).toJson());
        QVERIFY(capped);
        QCOMPARE(capped->photo("A.JPG")->camera, QString(80, QLatin1Char('c')));
    }

    void missingPhotosSurviveRoundTrip() {
        // P056a: lo que quedó en la tarjeta tras un corte queda anotado en la sesión.
        Session s = sample();
        s.missing.append({"Sony a7C", "DSC09872", "DSC09884", 13});
        const QByteArray json = SessionManifest::toJson(s);
        const QJsonArray list =
            QJsonDocument::fromJson(json).object().value("missingOnCard").toArray();
        QCOMPARE(list.size(), 1);
        QCOMPARE(list.at(0).toObject().value("count").toInt(), 13);
        const auto back = SessionManifest::fromJson(json);
        QVERIFY(back);
        QCOMPARE(back->missing.size(), 1);
        QCOMPARE(back->missing.at(0).camera, QString("Sony a7C"));
        QCOMPARE(back->missing.at(0).first, QString("DSC09872"));
        QCOMPARE(back->missing.at(0).last, QString("DSC09884"));
        QCOMPARE(back->missing.at(0).count, 13);
        // Sin faltantes, sin clave.
        QVERIFY(!QJsonDocument::fromJson(SessionManifest::toJson(sample()))
                     .object()
                     .contains("missingOnCard"));
    }

    void dealIsKeptAsACopy() {
        Session s;
        s.name = "Ana";
        s.createdAt = QDateTime::currentDateTimeUtc();
        business::Deal d;
        d.package.name = "Estándar";
        d.package.included = 20;
        d.package.price = 100000;
        d.advance = 30000;
        d.sessionType = "Book";
        s.deal = d;
        auto back = SessionManifest::fromJson(SessionManifest::toJson(s));
        QVERIFY(back);
        QVERIFY(back->deal.has_value());
        QCOMPARE(back->deal->package.name, QString("Estándar"));
        QCOMPARE(back->deal->advance, 30000);
        // Sin «deal», ninguno.
        Session plain;
        plain.name = "Sin paquete";
        QVERIFY(!SessionManifest::fromJson(SessionManifest::toJson(plain))->deal.has_value());
    }

    // --- Compatibilidad con la versión de Windows (session.json v2) ----------

    static QByteArray windowsSample() {
        QFile f(QStringLiteral(TETHERSTUDIO_TEST_DATA "/windows-session.json"));
        return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
    }

    void readsASessionWrittenByWindows() {
        auto s = SessionManifest::fromJson(windowsSample());
        QVERIFY2(s, qPrintable(s ? QString() : s.error()));
        QCOMPARE(s->name, QString("Prueba"));
        QCOMPARE(s->createdAt, QDateTime(QDate(2026, 11, 27), QTime(4, 47, 48), QTimeZone::UTC));
        QCOMPARE(s->photos().size(), 4);
        QCOMPARE(s->photos().first().file, QString("DSC09126.JPG"));
        QCOMPARE(s->pickedCount(), 4);
        QCOMPARE(s->countWithRating(3), 4);
        // El paquete con sus nombres de Windows.
        QVERIFY(s->deal.has_value());
        QCOMPARE(s->deal->package.name, QString("Sutil"));
        QCOMPARE(s->deal->package.id, QString("e382cc00-f129-47f8-be93-39012192a204"));
        QCOMPARE(s->deal->package.included, 20);
        QCOMPARE(s->deal->package.price, 70000);
        QCOMPARE(s->deal->package.extraPrice, 3000);
        QCOMPARE(s->deal->package.tiers.size(), 1);
        QCOMPARE(s->deal->package.tiers.first().fromExtra, 10);
        QVERIFY(!s->deal->package.tiers.first().unitPrice.has_value());
        QCOMPARE(s->deal->package.tiers.first().percentOff, 30);
        QCOMPARE(s->deal->advance, 10000);
        QCOMPARE(s->deal->currency, business::Currency::CLP);
    }

    void writesTheWindowsShape() {
        auto s = SessionManifest::fromJson(windowsSample());
        QVERIFY(s);
        s->setRating("DSC09127.JPG", 0);
        s->setPicked("DSC09128.JPG", false);
        s->id = "9d5e66dc-9482-5c04-b00f-928cbe6fc669";
        const QJsonObject o = QJsonDocument::fromJson(SessionManifest::toJson(*s)).object();
        QCOMPARE(o.value("schemaVersion").toInt(), 2);
        QCOMPARE(o.value("id").toString(), QString("9d5e66dc-9482-5c04-b00f-928cbe6fc669"));
        QCOMPARE(o.value("createdAt").toString(), QString("2026-11-27T04:47:48Z"));
        QCOMPARE(o.value("photos").toArray().first().toString(), QString("DSC09126.JPG"));
        QCOMPARE(o.value("selected").toArray().size(), 3);
        QVERIFY(
            !o.value("ratings").toObject().contains("DSC09127.JPG"));  // sin estrellas, sin entrada
        QCOMPARE(o.value("ratings").toObject().value("DSC09126.JPG").toInt(), 3);
        const QJsonObject deal = o.value("deal").toObject();
        QCOMPARE(deal.value("paid").toInt(), 10000);
        QCOMPARE(deal.value("currency").toString(), QString("CLP"));
        const QJsonObject pack = deal.value("package").toObject();
        QCOMPARE(pack.value("extraBase").toInt(), 3000);
        QCOMPARE(pack.value("id").toString(), QString("e382cc00-f129-47f8-be93-39012192a204"));
        const QJsonObject tier = pack.value("tiers").toArray().first().toObject();
        QCOMPARE(tier.value("from").toInt(), 10);
        QVERIFY(tier.value("percent").toBool());
        QCOMPARE(tier.value("value").toInt(), 30);
        // Y se vuelve a leer igual.
        auto back = SessionManifest::fromJson(SessionManifest::toJson(*s));
        QVERIFY(back);
        QCOMPARE(back->pickedCount(), 3);
        QCOMPARE(back->countWithRating(3), 3);
    }

    void macExtrasSurviveInTheirOwnKey() {
        Session s;
        s.name = "Ana";
        s.createdAt = QDateTime(QDate(2026, 11, 29), QTime(10, 0), QTimeZone::UTC);
        const QDateTime arrived(QDate(2026, 11, 29), QTime(10, 5, 7), QTimeZone::UTC);
        s.addPhoto("A.ARW", arrived);
        s.setRenderable("A.ARW", false);
        auto back = SessionManifest::fromJson(SessionManifest::toJson(s));
        QVERIFY(back);
        QCOMPARE(back->photos().first().arrivedAt, arrived);
        QVERIFY(!back->photos().first().renderable);
    }

    void readsOldMacSessions() {
        // Formato v1 de la Mac: «photos» con objetos.
        const QByteArray v1 =
            R"({"format":"tetherstudio.session","version":1,"id":"x","name":"Vieja",
            "createdAt":"2026-11-26T10:00:00.000Z",
            "photos":[{"file":"A.JPG","arrivedAt":"2026-11-26T10:01:00.000Z","rating":4,"picked":true,"renderable":true}]})";
        auto s = SessionManifest::fromJson(v1);
        QVERIFY(s);
        QCOMPARE(s->countWithRating(4), 1);
        QCOMPARE(s->pickedCount(), 1);
    }

    void rejectsNewerSchema() {
        QVERIFY(!SessionManifest::fromJson(R"({"schemaVersion":3,"name":"x","photos":[]})"));
    }

    void writesFormatAndVersion() {
        const auto doc = QJsonDocument::fromJson(SessionManifest::toJson(sample())).object();
        // El mismo esquema que la versión de Windows.
        QCOMPARE(doc.value("schemaVersion").toInt(), SessionManifest::kSchemaVersion);
        QVERIFY(!doc.contains("format"));
    }

    void rejectsInvalidInput_data() {
        QTest::addColumn<QByteArray>("json");
        QTest::newRow("not json") << QByteArray("{nope");
        QTest::newRow("array") << QByteArray("[]");
        QTest::newRow("wrong format") << QByteArray(R"({"format":"x","version":1})");
        QTest::newRow("future version")
            << QByteArray(R"({"format":"tetherstudio.session","version":99,"photos":[]})");
        QTest::newRow("photos not array")
            << QByteArray(R"({"format":"tetherstudio.session","version":1,"photos":{}})");
    }
    void rejectsInvalidInput() {
        QFETCH(QByteArray, json);
        QVERIFY(!SessionManifest::fromJson(json).has_value());
    }

    void toleratesBadPhotoEntries() {
        // Una entrada rota no tira la sesión entera: se salta y se conserva el resto.
        const QByteArray json = R"({"format":"tetherstudio.session","version":1,
            "id":"x","name":"n","createdAt":"2026-11-27T10:00:00Z",
            "photos":[{"file":"A.JPG","rating":7},{"rating":3},"basura",
                      {"file":"../escape.JPG"},{"file":"A.JPG"}]})";
        const auto parsed = SessionManifest::fromJson(json);
        QVERIFY(parsed.has_value());
        QCOMPARE(parsed->photos().size(), 1);
        QCOMPARE(parsed->photo("A.JPG")->rating, 5);
        QCOMPARE(parsed->photo("A.JPG")->renderable, true);
    }
};

QTEST_GUILESS_MAIN(TstSessionManifest)
#include "tst_session_manifest.moc"

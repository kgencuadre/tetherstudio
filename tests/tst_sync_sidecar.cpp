#include <QRandomGenerator>
#include <QtTest>

#include "core/session/SessionManifest.h"
#include "core/session/SyncSidecar.h"

using namespace tetherstudio;

namespace {

QJsonObject randomRegisters(QRandomGenerator& rng) {
    static const QStringList actors{"a", "b", "legacy:c"};
    QJsonObject regs;
    for (int p = 0; p < 6; ++p) {
        if (rng.bounded(3) == 0) continue;
        QJsonObject reg;
        auto stamp = [&] {
            return Hlc{rng.bounded(4), int(rng.bounded(3)), actors.at(rng.bounded(3))}
                .toString();
        };
        if (rng.bounded(2)) reg.insert("picked", QJsonArray{bool(rng.bounded(2)), stamp()});
        if (rng.bounded(2)) reg.insert("rating", QJsonArray{int(rng.bounded(6)), stamp()});
        if (rng.bounded(4) == 0) reg.insert("label", QJsonArray{"rojo", stamp()});
        regs.insert(QStringLiteral("p%1").arg(p), reg);
    }
    return regs;
}

QJsonObject registersOf(const SyncSidecar& s) {
    return s.json().value("registers").toObject();
}

}  // namespace

// Archivo lateral .tetherstudio/sync.json, común con la versión de Windows: id
// por foto, registros «elegida» y «estrellas» con reloj HLC, y huella del último
// session.json escrito.
class TstSyncSidecar : public QObject {
    Q_OBJECT
    QTemporaryDir dir_;
    const QString mac_ = QStringLiteral("11111111-2222-3333-4444-555555555555");
    const QString win_ = QStringLiteral("de843a24-25eb-4169-90c3-1699d231f127");

    static QByteArray sample(const char* name) {
        QFile f(QStringLiteral(TETHERSTUDIO_TEST_DATA "/") + QLatin1String(name));
        return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
    }

private slots:
    void loadOrCreateOnlyCreatesWhenMissing() {
        QTemporaryDir dir;
        const QString folder = dir.path();
        const QString id = QStringLiteral("11111111-2222-4333-8444-555555555555");
        // Sin sync.json: uno nuevo.
        auto created = SyncSidecar::loadOrCreate(folder, id, QStringLiteral("puesto"));
        QVERIFY2(created, qPrintable(created ? QString() : created.error()));
        QCOMPARE(created->sessionId(), id);
        // Ilegible: error, nunca uno vacío que lo pise.
        QVERIFY(QDir(folder).mkpath(QStringLiteral(".tetherstudio")));
        QFile broken(SyncSidecar::pathFor(folder));
        QVERIFY(broken.open(QIODevice::WriteOnly) && broken.write("{ roto") > 0);
        broken.close();
        QVERIFY(!SyncSidecar::loadOrCreate(folder, id, QStringLiteral("puesto")).has_value());
    }

    void hlcTextAndOrder() {
        const auto h = Hlc::parse("1795948532673:2:" + win_);
        QVERIFY(h);
        QCOMPARE(h->ms, 1795948532673LL);
        QCOMPARE(h->counter, 2);
        QCOMPARE(h->actor, win_);
        QCOMPARE(h->toString(), "1795948532673:2:" + win_);
        QVERIFY(!Hlc::parse("nada"));
        QVERIFY(!Hlc::parse("1:x:a"));
        // Orden: ms, luego contador, luego actor.
        QVERIFY((Hlc{1, 5, "b"} < Hlc{2, 0, "a"}));
        QVERIFY((Hlc{2, 0, "z"} < Hlc{2, 1, "a"}));
        QVERIFY((Hlc{2, 1, "a"} < Hlc{2, 1, "b"}));
    }

    void clockNeverGoesBack() {
        HlcClock clock(mac_);
        const Hlc a = clock.tick(1000);
        const Hlc b = clock.tick(900);  // el reloj del equipo va atrás
        QVERIFY(a < b);
        QCOMPARE(b.ms, 1000LL);
        clock.observe(Hlc{5000, 7, win_});  // ve marcas de otro equipo: se adelanta
        const Hlc c = clock.tick(1200);
        QVERIFY((Hlc{5000, 7, win_} < c));
    }

    void readsWindowsSidecarAndStampsOnlyWhatChanged() {
        auto session = SessionManifest::fromJson(sample("windows-session.json"));
        QVERIFY(session);
        auto sync = SyncSidecar::fromJson(sample("windows-sync.json"));
        QVERIFY(sync);
        QCOMPARE(sync->sessionId(), QString("9d5e66dc-9482-5c04-b00f-928cbe6fc669"));
        QCOMPARE(sync->photoId("DSC09127.JPG"), QString("4f6eb9a9-a3cd-489f-904c-f6104ebd256d"));

        session->setRating("DSC09127.JPG", 5);
        const QByteArray written = SessionManifest::toJson(*session);
        sync->recordSave(*session, written, mac_, 1795948600000,
                         [](const QString&) { return qint64(100); });

        const QJsonObject regs = sync->json().value("registers").toObject();
        const QJsonArray rating =
            regs.value("4f6eb9a9-a3cd-489f-904c-f6104ebd256d").toObject().value("rating").toArray();
        QCOMPARE(rating.at(0).toInt(), 5);
        QVERIFY(rating.at(1).toString().endsWith(":" + mac_));
        // Lo que no cambió conserva la marca de Windows.
        const QJsonArray picked =
            regs.value("4f6eb9a9-a3cd-489f-904c-f6104ebd256d").toObject().value("picked").toArray();
        QVERIFY(picked.at(1).toString().endsWith(":" + win_));
        QCOMPARE(sync->json().value("lastProjectionHash").toString(), SyncSidecar::hashOf(written));
        QCOMPARE(sync->json().value("originStationId").toString(), win_);  // no cambia
        QCOMPARE(sync->json().value("serverSeq").toInt(), 0);              // se conserva
    }

    void changesByAnotherAppAreMarkedLegacy() {
        auto session = SessionManifest::fromJson(sample("windows-session.json"));
        auto sync = SyncSidecar::fromJson(sample("windows-sync.json"));
        QVERIFY(session && sync);
        // El session.json de muestra no es el último que escribió Windows (su huella
        // no coincide): lo que difiera de los registros lo cambió «otra app».
        session->setPicked("DSC09129.JPG", false);
        const QByteArray onDisk = SessionManifest::toJson(*session);
        QVERIFY(sync->reconcileOnOpen(*session, onDisk, "estudio-mac", 1795948600000));
        const QJsonArray picked = sync->json()
                                      .value("registers")
                                      .toObject()
                                      .value("a3ef934d-687e-4432-b05f-3fc5c392bfea")
                                      .toObject()
                                      .value("picked")
                                      .toArray();
        QVERIFY(!picked.at(0).toBool());
        QVERIFY(picked.at(1).toString().endsWith(":legacy:estudio-mac"));
        // Con la huella al día, abrir no marca nada.
        QVERIFY(!sync->reconcileOnOpen(*session, onDisk, "estudio-mac", 1795948700000));
    }

    void newSidecarHasIdsAndNoLegacy() {
        Session s;
        s.id = "abc";
        s.addPhoto("A.JPG", {});
        s.setPicked("A.JPG", true);
        SyncSidecar sync = SyncSidecar::create(s.id, mac_);
        sync.recordSave(s, SessionManifest::toJson(s), mac_, 1000,
                        [](const QString&) { return qint64(42); });
        const QString id = sync.photoId("A.JPG");
        QVERIFY(!id.isEmpty());
        QCOMPARE(
            sync.json().value("photos").toObject().value("A.JPG").toObject().value("size").toInt(),
            42);
        QCOMPARE(sync.json().value("schemaVersion").toInt(), 2);
        QVERIFY(!QJsonDocument(sync.json()).toJson().contains("legacy:"));

        // Borrar libera el nombre: la que llegue con ese nombre tiene otro id;
        // el registro viejo queda como constancia.
        s.removePhoto("A.JPG");
        sync.recordSave(s, SessionManifest::toJson(s), mac_, 2000,
                        [](const QString&) { return qint64(42); });
        s.addPhoto("A.JPG", {});
        sync.recordSave(s, SessionManifest::toJson(s), mac_, 3000,
                        [](const QString&) { return qint64(50); });
        QVERIFY(sync.photoId("A.JPG") != id);
        QVERIFY(sync.json().value("registers").toObject().contains(id));
    }

    void savesAndLoadsFromTheSessionFolder() {
        SyncSidecar sync = SyncSidecar::create("s1", mac_);
        QVERIFY(sync.save(dir_.path()));
        QVERIFY(QFileInfo::exists(dir_.filePath(".tetherstudio/sync.json")));
        auto back = SyncSidecar::load(dir_.path());
        QVERIFY(back);
        QCOMPARE(back->sessionId(), QString("s1"));
        QVERIFY(!SyncSidecar::load(dir_.filePath("no-existe")));
    }

    void anOversizedSidecarIsRefused() {
        // Un sync.json enorme (copiado de otro puesto o dañado) no se carga en memoria.
        QVERIFY(QDir(dir_.path()).mkpath(".tetherstudio"));
        QFile f(dir_.filePath(".tetherstudio/sync.json"));
        QVERIFY(f.open(QIODevice::WriteOnly));
        QVERIFY(f.resize(SyncSidecar::kMaxBytes + 1));
        f.close();
        QVERIFY(!SyncSidecar::load(dir_.path()));
    }

    // --- Fusión de registros (P063) ---------------------------------------------

    void mergeTakesTheNewestMarkPerRegister() {
        SyncSidecar local = SyncSidecar::create("s", mac_);
        QVERIFY(local.merge({{"p1", QJsonObject{{"picked", QJsonArray{true, "10:0:" + mac_}},
                                                {"rating", QJsonArray{2, "30:0:" + mac_}}}}},
                            {}));
        const auto report = local.merge(
            {{"p1", QJsonObject{{"picked", QJsonArray{false, "20:0:" + win_}},
                                {"rating", QJsonArray{5, "25:0:" + win_}},
                                {"futuro", QJsonArray{"x", "5:0:" + win_}}}}},
            {});
        QVERIFY2(report, qPrintable(report ? QString() : report.error()));
        QCOMPARE(report->changed, 2);  // picked y la clave desconocida
        const QJsonObject p1 = registersOf(local).value("p1").toObject();
        QCOMPARE(p1.value("picked").toArray().at(0).toBool(), false);
        QCOMPARE(p1.value("rating").toArray().at(0).toInt(), 2);
        QCOMPARE(p1.value("futuro").toArray().at(0).toString(), QString("x"));
    }

    void mergeIsCommutativeAndIdempotent() {
        QRandomGenerator rng(20261205);
        for (int i = 0; i < 1000; ++i) {
            const QJsonObject a = randomRegisters(rng);
            const QJsonObject b = randomRegisters(rng);
            SyncSidecar ab = SyncSidecar::create("s", mac_);
            SyncSidecar ba = SyncSidecar::create("s", mac_);
            QVERIFY(ab.merge(a, {}) && ab.merge(b, {}));
            QVERIFY(ba.merge(b, {}) && ba.merge(a, {}));
            QCOMPARE(registersOf(ab), registersOf(ba));
            const QJsonObject before = registersOf(ab);
            const auto again = ab.merge(b, {});
            QVERIFY(again);
            QCOMPARE(again->changed, 0);
            QCOMPARE(registersOf(ab), before);
        }
    }

    void aDeletedPhotoIsStampedAndNeverAddedBack() {
        Session s;
        s.id = "s";
        s.addPhoto("A.JPG", {});
        SyncSidecar sync = SyncSidecar::create(s.id, mac_);
        sync.recordSave(s, SessionManifest::toJson(s), mac_, 1000,
                        [](const QString&) { return qint64(1); });
        const QString id = sync.photoId("A.JPG");
        QVERIFY(!sync.isDeleted(id));
        QCOMPARE(sync.markDeleted({id, QString()}, mac_, 2000), 1);
        QCOMPARE(sync.markDeleted({id}, mac_, 3000), 0);  // ya estaba: no se vuelve a marcar
        QVERIFY(sync.isDeleted(id));
        const auto deleted = Hlc::parse(registersOf(sync).value(id).toObject().value("deleted")
                                            .toArray().at(1).toString());
        QVERIFY(deleted);
        QCOMPARE(deleted->actor, mac_);

        // Viaja como cualquier registro y no deja volver a añadir la foto por su id.
        SyncSidecar other = SyncSidecar::create(s.id, win_);
        QVERIFY(other.merge(registersOf(sync), {}));
        QVERIFY(other.isDeleted(id));
        const auto report = other.merge({}, {{"A.JPG", id}});
        QVERIFY(report);
        QCOMPARE(report->photosAdded, 0);
        QVERIFY(other.photoId("A.JPG").isEmpty());
    }

    void mergeAddsUnknownPhotosAndKeepsLocalIds() {
        Session s;
        s.id = "s";
        s.addPhoto("A.JPG", {});
        SyncSidecar sync = SyncSidecar::create(s.id, mac_);
        sync.recordSave(s, SessionManifest::toJson(s), mac_, 1000,
                        [](const QString&) { return qint64(1); });
        const QString localA = sync.photoId("A.JPG");
        const auto report = sync.merge({}, {{"A.JPG", localA}, {"B.JPG", "id-b"}});
        QVERIFY(report);
        QCOMPARE(report->photosAdded, 1);
        QCOMPARE(sync.photoId("A.JPG"), localA);
        QCOMPARE(sync.photoId("B.JPG"), QString("id-b"));  // se conserva el id de origen
        QVERIFY(report->renamed.isEmpty());
    }

    void twoDifferentPhotosWithTheSameNameGetTheirOwnNames() {
        Session s;
        s.id = "s";
        s.addPhoto("A.JPG", {});
        s.addPhoto("A-2.JPG", {});
        SyncSidecar sync = SyncSidecar::create(s.id, mac_);
        sync.recordSave(s, SessionManifest::toJson(s), mac_, 1000,
                        [](const QString&) { return qint64(1); });
        const QString localA = sync.photoId("A.JPG");
        // El otro puesto disparó su propia «A.JPG» (otra foto) y una «SIN_EXT».
        const auto report = sync.merge({}, {{"A.JPG", "id-otra"}, {"SIN_EXT", "id-x"}});
        QVERIFY(report);
        QCOMPARE(sync.photoId("A.JPG"), localA);
        QCOMPARE(sync.photoId("A-3.JPG"), QString("id-otra"));  // A-2 ya estaba
        QCOMPARE(report->renamed.value("A.JPG"), QString("A-3.JPG"));
        QCOMPARE(sync.photoId("SIN_EXT"), QString("id-x"));

        // Volver a fusionar lo mismo no inventa otra copia.
        const auto again = sync.merge({}, {{"A.JPG", "id-otra"}});
        QVERIFY(again);
        QCOMPARE(again->photosAdded, 0);
        QCOMPARE(again->renamed.value("A.JPG"), QString("A-3.JPG"));
        QCOMPARE(sync.json().value("photos").toObject().size(), 4);
    }

    void mergeMovesTheClockPastRemoteMarks() {
        Session s;
        s.id = "s";
        s.addPhoto("A.JPG", {});
        SyncSidecar sync = SyncSidecar::create(s.id, mac_);
        sync.recordSave(s, SessionManifest::toJson(s), mac_, 1000,
                        [](const QString&) { return qint64(1); });
        const QString id = sync.photoId("A.JPG");
        const Hlc remote{9000, 4, win_};
        QVERIFY(sync.merge({{id, QJsonObject{{"rating", QJsonArray{3, remote.toString()}}}}}, {}));
        s.setRating("A.JPG", 1);  // la cambia aquí con el reloj del equipo atrás
        sync.recordSave(s, SessionManifest::toJson(s), mac_, 2000,
                        [](const QString&) { return qint64(1); });
        const auto mine = Hlc::parse(
            registersOf(sync).value(id).toObject().value("rating").toArray().at(1).toString());
        QVERIFY(mine);
        QVERIFY(remote < *mine);
    }

    void mergeRefusesMalformedRegistersWithoutTouchingAnything() {
        SyncSidecar sync = SyncSidecar::create("s", mac_);
        QVERIFY(sync.merge({{"p1", QJsonObject{{"picked", QJsonArray{true, "1:0:a"}}}}}, {}));
        const QJsonObject before = sync.json();
        QVERIFY(!sync.merge({{"p2", QJsonObject{{"picked", QJsonArray{true, "2:0:a"}}}},
                             {"p3", QJsonValue("no es un registro")}},
                            {}));
        QCOMPARE(sync.json(), before);
        // Una marca ilegible se ignora: no puede ganar a nada.
        const auto r = sync.merge({{"p1", QJsonObject{{"picked", QJsonArray{false, "basura"}}}}}, {});
        QVERIFY(r);
        QCOMPARE(r->changed, 0);
    }

    // Lo que manda otro puesto solo trae marcas con su forma: nada de basura
    // que haga crecer sync.json ni nombres que salgan de la carpeta de la sesión.
    void mergeKeepsOnlyWellFormedMarksAndSafeNames() {
        SyncSidecar sync = SyncSidecar::create("s", mac_);
        const auto r = sync.merge(
            {{"p1", QJsonObject{{"picked", QJsonArray{true, "1:0:a"}},
                                {"basura", QJsonArray{QString(500, 'b'), "1:0:a"}},
                                {"rating", QJsonValue("sin marca")},
                                {"deleted", QJsonArray{false, QString(300, 'x')}}}}},
            {{"../../fuera.JPG", "id-fuera"}, {"NUL.jpg", "id-nul"}, {"B.JPG", "id-b"}});
        QVERIFY(r);
        const QJsonObject reg = registersOf(sync).value("p1").toObject();
        QCOMPARE(reg.keys(), QStringList{"picked"});
        const QJsonObject photos = sync.json().value("photos").toObject();
        QVERIFY(!photos.contains("../../fuera.JPG"));
        QVERIFY(!photos.contains("NUL.jpg"));
        QVERIFY(photos.contains("B.JPG"));
    }

    void mergeRefusesTooManyOrOverlongIds() {
        SyncSidecar sync = SyncSidecar::create("s", mac_);
        const QJsonObject mark{{"picked", QJsonArray{true, "1:0:a"}}};
        QVERIFY(!sync.merge({{QString(200, 'k'), mark}}, {}));
        QJsonObject many;
        for (int i = 0; i <= SyncSidecar::kMaxRegisters; ++i) many.insert(QString::number(i), mark);
        const QJsonObject before = sync.json();
        QVERIFY(!sync.merge(many, {}));
        QCOMPARE(sync.json(), before);
    }
};

QTEST_GUILESS_MAIN(TstSyncSidecar)
#include "tst_sync_sidecar.moc"

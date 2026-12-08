#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QtTest>

#include "core/session/SessionManifest.h"
#include "core/session/SessionStore.h"
#include "core/session/SyncSidecar.h"
#include "core/util/AtomicFile.h"

using namespace tetherstudio;

namespace {

/// Una sesión como las deja la versión anterior: fotos y session.json juntos.
QString writeFlatSession(const QString& root, const QString& name) {
    const QString folder = QDir(root).absoluteFilePath(name);
    QDir().mkpath(folder);
    for (const char* file : {"A.JPG", "B.JPG"}) (void)AtomicFile::write(folder + "/" + file, file);
    (void)AtomicFile::write(folder + "/session.json",
                            QString(R"({"name":"%1","createdAt":"2025-05-01T10:00:00Z",
        "photos":["A.JPG","B.JPG"],"selected":["B.JPG"],"deLaOtraApp":1})")
                                .arg(name)
                                .toUtf8());
    return folder;
}

}  // namespace

class TstSessionStore : public QObject {
    Q_OBJECT

private slots:
    void createMakesFolderPhotosDirAndManifest() {
        QTemporaryDir root;
        SessionStore store(root.path());
        const QDateTime t = QDateTime::fromString("2026-11-27T10:00:00", Qt::ISODate);
        const auto opened = store.create("Retrato/Ana", t);
        QVERIFY2(opened.has_value(), qPrintable(opened ? QString() : opened.error()));
        QCOMPARE(QFileInfo(opened->folder).fileName(), QString("2026-11-27 Retrato-Ana"));
        QVERIFY(QFileInfo(opened->photosDir()).isDir());
        QVERIFY(QFileInfo(opened->manifestPath()).isFile());
        QCOMPARE(opened->session.name, QString("Retrato/Ana"));
        QVERIFY(!opened->session.id.isEmpty());
    }

    void createTwiceSameDayGetsDistinctFolders() {
        QTemporaryDir root;
        SessionStore store(root.path());
        const QDateTime t = QDateTime::currentDateTime();
        const auto a = store.create("Ana", t);
        const auto b = store.create("Ana", t);
        QVERIFY(a && b);
        QVERIFY(a->folder != b->folder);
        QVERIFY(QFileInfo(b->folder).fileName().endsWith("(2)"));
    }

    void saveAndLoadRoundTrip() {
        QTemporaryDir root;
        SessionStore store(root.path());
        auto opened = store.create("Ana", QDateTime::currentDateTime());
        QVERIFY(opened);
        opened->session.addPhoto("DSC1.JPG", QDateTime::currentDateTimeUtc());
        opened->session.setRating("DSC1.JPG", 3);
        QVERIFY(store.save(*opened).has_value());

        const auto loaded = store.load(opened->folder);
        QVERIFY2(loaded.has_value(), qPrintable(loaded ? QString() : loaded.error()));
        QCOMPARE(loaded->session.photo("DSC1.JPG")->rating, 3);
    }

    void loadReportsMissingOrCorrupt() {
        QTemporaryDir root;
        SessionStore store(root.path());
        QVERIFY(!store.load(root.filePath("nada")).has_value());

        QDir(root.path()).mkdir("rota");
        QFile f(root.filePath("rota/session.json"));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("{basura");
        f.close();
        const auto r = store.load(root.filePath("rota"));
        QVERIFY(!r.has_value());
        QVERIFY(r.error().contains("session.json"));
    }

    void listReturnsNewestFirstAndSkipsJunk() {
        QTemporaryDir root;
        SessionStore store(root.path());
        const QDateTime t = QDateTime::fromString("2026-11-20T10:00:00", Qt::ISODate);
        QVERIFY(store.create("Vieja", t));
        QVERIFY(store.create("Nueva", t.addDays(3)));
        QDir(root.path()).mkdir("carpeta suelta");

        const auto list = store.list();
        QCOMPARE(list.size(), 2);
        QCOMPARE(list.at(0).name, QString("Nueva"));
        QCOMPARE(list.at(1).name, QString("Vieja"));
        QCOMPARE(list.at(0).photoCount, 0);
    }

    void listSummaryCountsPicksAndCover() {
        QTemporaryDir root;
        SessionStore store(root.path());
        auto s = store.create("Ana", QDateTime::currentDateTime());
        QVERIFY(s);
        s->session.addPhoto("A.JPG", {});
        s->session.addPhoto("B.JPG", {});
        s->session.setPicked("B.JPG", true);
        QVERIFY(store.save(*s));
        const auto list = store.list();
        QCOMPARE(list.size(), 1);
        QCOMPARE(list.at(0).photoCount, 2);
        QCOMPARE(list.at(0).pickedCount, 1);
        QCOMPARE(list.at(0).coverFile, s->photosDir() + "/B.JPG");
        QCOMPARE(list.at(0).pickedFiles, QStringList{s->photosDir() + "/B.JPG"});
        QVERIFY(list.at(0).sessionType.isEmpty());

        // Con paquete, el tipo de sesión; las elegidas, como mucho kMaxPickedFiles.
        business::Deal d;
        d.sessionType = "Book";
        s->session.deal = d;
        for (int i = 0; i < 30; ++i) {
            const QString f = QString("P%1.JPG").arg(i);
            s->session.addPhoto(f, {});
            s->session.setPicked(f, true);
        }
        QVERIFY(store.save(*s));
        QCOMPARE(store.list().at(0).sessionType, QString("Book"));
        QCOMPARE(store.list().at(0).pickedFiles.size(), SessionStore::kMaxPickedFiles);
    }

    // El mosaico necesita las estrellas (de más a menos), las elegidas sin ellas y,
    // si no hay marcas, unas cuantas repartidas; nunca lo que no se puede mostrar.
    void listSummaryFeedsTheMosaic() {
        QTemporaryDir root;
        SessionStore store(root.path());
        auto s = store.create("Ana", QDateTime::currentDateTime());
        QVERIFY(s);
        for (int i = 0; i < 20; ++i) s->session.addPhoto(QString("P%1.JPG").arg(i), {});
        s->session.setRating("P2.JPG", 3);
        s->session.setRating("P5.JPG", 5);
        s->session.setPicked("P5.JPG", true);  // con estrellas: no se repite en elegidas
        s->session.setPicked("P7.JPG", true);
        s->session.addPhoto("ROTA.ARW", {});
        s->session.setRenderable("ROTA.ARW", false);
        s->session.setRating("ROTA.ARW", 5);
        QVERIFY(store.save(*s));
        const auto summary = store.list().at(0);
        const QString dir = s->photosDir() + "/";
        QCOMPARE(summary.starredFiles, (QStringList{dir + "P5.JPG", dir + "P2.JPG"}));
        QCOMPARE(summary.unratedPickedFiles, QStringList{dir + "P7.JPG"});
        QCOMPARE(summary.sampleFiles.size(), 20);  // las 20 que se pueden mostrar
        QVERIFY(!summary.sampleFiles.contains(dir + "ROTA.ARW"));
    }

    void listSummaryKnowsTheProfile() {
        QTemporaryDir root;
        SessionStore store(root.path());
        auto s = store.create("Ana", QDateTime::currentDateTime());
        QVERIFY(s);
        s->session.origin.profileId = "perfil-a";
        QVERIFY(store.save(*s));
        QCOMPARE(store.list().at(0).profileId, QString("perfil-a"));
    }

    void visibilityFollowsTheActiveProfile() {
        SessionSummary mine;
        mine.profileId = "a";
        SessionSummary other;
        other.profileId = "b";
        SessionSummary legacy;  // sin perfil: sesiones viejas o de la versión anterior
        SessionSummary foreign;
        foreign.profileId = "z";  // de un perfil que no está en este equipo
        SessionSummary broken;
        broken.error = "JSON inválido";  // no se puede saber su perfil: nunca se esconde
        const QStringList known{"a", "b"};
        QVERIFY(isVisibleFor(mine, "a", false, known));
        QVERIFY(!isVisibleFor(other, "a", false, known));  // de otro perfil de aquí
        // Las de versiones anteriores no son de nadie: nunca desaparecen.
        QVERIFY(isVisibleFor(legacy, "a", false, known));
        QVERIFY(isVisibleFor(foreign, "a", false, known));
        QVERIFY(isVisibleFor(broken, "a", false, known));
        // «Mostrar todas» o sin perfil activo: todas.
        QVERIFY(isVisibleFor(other, "a", true, known));
        QVERIFY(isVisibleFor(other, "", false, known));
    }

    void saveKeepsKeysWrittenByOtherApps() {
        QTemporaryDir root;
        SessionStore store(root.path());
        auto s = store.create("Ana", QDateTime::currentDateTime());
        QVERIFY(s);
        // Otra app (p. ej. la versión de Windows) añade sus claves al archivo.
        QFile f(s->manifestPath());
        QVERIFY(f.open(QIODevice::ReadOnly));
        QJsonObject json = QJsonDocument::fromJson(f.readAll()).object();
        f.close();
        json.insert("schemaVersion", 2);
        json.insert("otraApp", QJsonObject{{"dato", "valor"}});
        QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
        f.write(QJsonDocument(json).toJson());
        f.close();

        auto loaded = store.load(s->folder);
        QVERIFY(loaded);
        loaded->session.addPhoto("A.JPG", {});
        QVERIFY(store.save(*loaded));
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QJsonObject after = QJsonDocument::fromJson(f.readAll()).object();
        QCOMPARE(after.value("otraApp").toObject().value("dato").toString(), QString("valor"));
        QCOMPARE(after.value("schemaVersion").toInt(), 2);
        QCOMPARE(after.value("photos").toArray().size(), 1);  // lo nuestro, al día
    }

    void removeMovesToTrashOrDeletes() {
        QTemporaryDir root;
        SessionStore store(root.path());
        store.setUseTrash(false);  // las pruebas no llenan la papelera del usuario
        auto s = store.create("Borrar", QDateTime::currentDateTime());
        QVERIFY(s);
        QVERIFY(store.remove(s->folder).has_value());
        QVERIFY(!QFileInfo::exists(s->folder));
    }

    void removeRefusesFoldersOutsideRoot() {
        QTemporaryDir root;
        QTemporaryDir other;
        SessionStore store(root.path());
        QVERIFY(!store.remove(other.path()).has_value());
        QVERIFY(QFileInfo::exists(other.path()));
    }

    void removeRefusesPhotosSubfolderAndPlainFolders() {
        QTemporaryDir root;
        SessionStore store(root.path());
        store.setUseTrash(false);
        auto s = store.create("Sesión", QDateTime::currentDateTime());
        QVERIFY(s);
        QVERIFY(!store.remove(s->photosDir()).has_value());
        QVERIFY(QFileInfo::exists(s->photosDir()));

        QVERIFY(QDir(root.path()).mkdir("no-es-sesion"));
        QVERIFY(!store.remove(root.filePath("no-es-sesion")).has_value());
        QVERIFY(QFileInfo::exists(root.filePath("no-es-sesion")));
        QVERIFY(!store.remove(root.path()).has_value());
    }

    void removeRefusesSymlinkToSession() {
        QTemporaryDir root;
        SessionStore store(root.path());
        store.setUseTrash(false);
        auto s = store.create("Real", QDateTime::currentDateTime());
        QVERIFY(s);
        const QString link = root.filePath("enlace");
        QVERIFY(QFile::link(s->folder, link));
        QVERIFY(!store.remove(link).has_value());
        QVERIFY(QFileInfo::exists(s->manifestPath()));
    }

    void listShowsUnreadableSessionsInsteadOfHidingThem() {
        QTemporaryDir root;
        SessionStore store(root.path());
        QVERIFY(store.create("Buena", QDateTime::currentDateTime()));
        QVERIFY(QDir(root.path()).mkdir("2026-01-01 Rota"));
        QVERIFY(
            AtomicFile::write(root.filePath("2026-01-01 Rota/session.json"), "{roto").has_value());

        const auto sessions = store.list();
        QCOMPARE(sessions.size(), 2);
        const auto broken =
            std::find_if(sessions.begin(), sessions.end(),
                         [](const SessionSummary& x) { return !x.error.isEmpty(); });
        QVERIFY(broken != sessions.end());
        QCOMPARE(broken->name, QString("2026-01-01 Rota"));
    }

    void loadRejectsOversizedManifest() {
        QTemporaryDir root;
        SessionStore store(root.path());
        auto s = store.create("Grande", QDateTime::currentDateTime());
        QVERIFY(s);
        QFile f(s->manifestPath());
        QVERIFY(f.open(QIODevice::WriteOnly));
        QVERIFY(f.resize(SessionStore::kMaxManifestBytes + 1));
        f.close();
        const auto r = store.load(s->folder);
        QVERIFY(!r.has_value());
        QVERIFY(r.error().contains("demasiado grande"));
    }

    void damagedEntriesAreBackedUpOnceOnLoad() {
        QTemporaryDir root;
        SessionStore store(root.path());
        auto s = store.create("Rota a medias", QDateTime::currentDateTime());
        QVERIFY(s);
        QVERIFY(
            AtomicFile::write(
                s->manifestPath(),
                R"({"format":"tetherstudio.session","version":1,"id":"x","name":"n","photos":[{"file":"A.JPG"},{"file":"../fuera"},7]})")
                .has_value());
        QCOMPARE(store.list().size(), 1);  // listar no deja copias
        QCOMPARE(QDir(s->folder).entryList({"*.bak"}).size(), 0);
        const auto loaded = store.load(s->folder);
        QVERIFY(loaded);
        QCOMPARE(loaded->session.photos().size(), 1);
        QVERIFY(loaded->warning.contains("2 entradas"));
        QCOMPARE(QDir(s->folder).entryList({"*.bak"}).size(), 1);
        QVERIFY(store.load(s->folder));  // otra vez: no amontona copias idénticas
        QCOMPARE(QDir(s->folder).entryList({"*.bak"}).size(), 1);
    }

    // La versión anterior deja las fotos junto a session.json, sin «photos/».
    void opensASessionWithThePhotosNextToTheManifest() {
        QTemporaryDir dir;
        const QString folder = writeFlatSession(dir.filePath("sesiones"), "Boda");
        SessionStore store(dir.filePath("sesiones"));
        const auto s = store.load(folder);
        QVERIFY2(s, qPrintable(s ? QString() : s.error()));
        QCOMPARE(s->photosDir(), QDir(folder).absolutePath());
        QCOMPARE(s->photoPath("B.JPG"), folder + "/B.JPG");
        const auto list = store.list();
        QCOMPARE(list.size(), 1);
        QCOMPARE(list.at(0).coverFile, folder + "/B.JPG");
        QCOMPARE(list.at(0).pickedFiles, QStringList{folder + "/B.JPG"});
        // Guardar no mueve nada ni crea «photos/», y conserva lo que no conoce.
        QVERIFY(store.save(*s));
        QVERIFY(!QFileInfo::exists(folder + "/photos"));
        QFile manifest(folder + "/session.json");
        QVERIFY(manifest.open(QIODevice::ReadOnly));
        QVERIFY(manifest.readAll().contains("\"deLaOtraApp\""));
    }

    // Si en una sesión antigua ya se disparó con esta app, hay fotos en los dos sitios.
    void findsPhotosInBothPlaces() {
        QTemporaryDir dir;
        const QString folder = writeFlatSession(dir.filePath("sesiones"), "Boda");
        QVERIFY(QDir().mkpath(folder + "/photos"));
        QVERIFY(AtomicFile::write(folder + "/photos/C.JPG", "c").has_value());
        const auto s = SessionStore(dir.filePath("sesiones")).load(folder);
        QVERIFY(s);
        QCOMPARE(s->photoPath("A.JPG"), folder + "/A.JPG");
        QCOMPARE(s->photoPath("C.JPG"), folder + "/photos/C.JPG");
    }

    void neverTreatsTheManifestAsAPhoto() {
        const auto s = SessionManifest::fromJson(
            R"({"name":"x","photos":["session.json","SESSION.JSON","A.JPG"]})");
        QVERIFY(s);
        QCOMPARE(s->photos().size(), 1);
    }

    void listsAndRemovesSessionsFromOlderFolders() {
        QTemporaryDir dir;
        const QString old = writeFlatSession(dir.filePath("TetherSession"), "Antigua");
        SessionStore store(dir.filePath("TetherStudio"));
        store.setUseTrash(false);
        QVERIFY(store.create("Nueva", QDateTime::currentDateTime()));
        QCOMPARE(store.list().size(), 1);
        QVERIFY(!store.remove(old).has_value());  // carpeta que no es suya
        // La repetida y la que no existe no duplican nada.
        store.setOlderRoots({dir.filePath("TetherSession"), dir.filePath("TetherStudio"),
                             dir.filePath("no-existe")});
        const auto list = store.list();
        QCOMPARE(list.size(), 2);
        QCOMPARE(list.at(1).name, QString("Antigua"));
        QVERIFY(store.remove(old).has_value());
        QVERIFY(!QFileInfo::exists(old));
    }

    void assignProfileOnlyOnceAndOnlyToSessions() {
        QTemporaryDir root;
        SessionStore store(root.path());
        const QString folder = writeFlatSession(root.path(), "Antigua");

        const Status first = store.assignProfile(folder, "perfil-ana");
        QVERIFY2(first, qPrintable(first ? QString() : first.error()));
        const auto loaded = store.load(folder);
        QVERIFY(loaded.has_value());
        QCOMPARE(loaded->session.origin.profileId, QString("perfil-ana"));
        QFile f(folder + "/session.json");
        QVERIFY(f.open(QIODevice::ReadOnly));
        QCOMPARE(QJsonDocument::fromJson(f.readAll()).object().value("deLaOtraApp").toInt(), 1);
        f.close();

        // Ya tiene perfil: no se cambia.
        QVERIFY(!store.assignProfile(folder, "perfil-luis"));
        QCOMPARE(store.load(folder)->session.origin.profileId, QString("perfil-ana"));

        // Carpeta ajena (fuera de la raíz) y la propia raíz: no.
        QTemporaryDir outside;
        const QString foreign = writeFlatSession(outside.path(), "Ajena");
        QVERIFY(!store.assignProfile(foreign, "perfil-ana"));
        QVERIFY(!store.assignProfile(root.path(), "perfil-ana"));
        QVERIFY(!store.assignProfile(folder, QString()));  // sin perfil no hay nada que asignar
    }
    // Un sync.json ilegible no se pisa con uno vacío: guarda los ids y las eliminadas.
    void anUnreadableSyncSidecarIsBackedUpNotOverwritten() {
        QTemporaryDir root;
        SessionStore store(root.path());
        store.setStation("mac-id", "estudio-mac");
        auto s = store.create("Ana", QDateTime::currentDateTime());
        QVERIFY(s);
        QVERIFY(store.save(*s));
        const QString path = SyncSidecar::pathFor(s->folder);
        QFile damaged(path);
        QVERIFY(damaged.open(QIODevice::WriteOnly | QIODevice::Truncate));
        damaged.write("{ roto");
        damaged.close();
        s->session.addPhoto("A.JPG", {});
        QVERIFY(store.save(*s));
        QFile backup(path + ".bak");
        QVERIFY(backup.open(QIODevice::ReadOnly));
        QCOMPARE(backup.readAll(), QByteArray("{ roto"));
        QVERIFY(SyncSidecar::load(s->folder));
    }

    void applyingAMergeKeepsTheRemoteMarks() {
        QTemporaryDir root;
        SessionStore store(root.path());
        store.setStation("mac-id", "estudio-mac");
        auto s = store.create("Ana", QDateTime::currentDateTime());
        QVERIFY(s);
        s->session.addPhoto("A.JPG", {});
        s->session.addPhoto("B.JPG", {});
        QVERIFY(store.save(*s));

        // Llega del otro puesto: A con 4 estrellas y B elegida.
        auto sync = SyncSidecar::load(s->folder);
        QVERIFY(sync);
        const QString a = sync->photoId("A.JPG");
        const QString b = sync->photoId("B.JPG");
        const QString rating = "9999999999999:0:win-id";
        const QString picked = "9999999999999:1:win-id";
        QVERIFY(sync->merge({{a, QJsonObject{{"rating", QJsonArray{4, rating}}}},
                             {b, QJsonObject{{"picked", QJsonArray{true, picked}}}}},
                            {}));
        const auto applied = store.applyMerged(*s, *sync);
        QVERIFY2(applied, qPrintable(applied ? QString() : applied.error()));
        QCOMPARE(s->session.photo("A.JPG")->rating, 4);
        QVERIFY(s->session.photo("B.JPG")->picked);

        auto reopened = store.load(s->folder);
        QVERIFY(reopened);
        QCOMPARE(reopened->session.photo("A.JPG")->rating, 4);
        QVERIFY(reopened->session.photo("B.JPG")->picked);

        // Guardar otra vez no vuelve a sellar lo que vino de fuera.
        QVERIFY(store.save(*reopened));
        const QJsonObject regs = SyncSidecar::load(s->folder)->json().value("registers").toObject();
        QCOMPARE(regs.value(a).toObject().value("rating").toArray().at(1).toString(), rating);
        QCOMPARE(regs.value(b).toObject().value("picked").toArray().at(1).toString(), picked);
        // Y al abrir no se toma como cambio de otra app.
        QVERIFY(store.reconcileSync(*reopened));
        QCOMPARE(SyncSidecar::load(s->folder)->json().value("registers").toObject(), regs);
    }
};

QTEST_GUILESS_MAIN(TstSessionStore)
#include "tst_session_store.moc"

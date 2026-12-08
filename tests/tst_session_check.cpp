#include <QtTest>

#include "PlatformSkips.h"
#include "core/session/SessionCheck.h"
#include "core/util/AtomicFile.h"

using namespace tetherstudio;

class TstSessionCheck : public QObject {
    Q_OBJECT

    static void put(const OpenedSession& o, const QString& name, const QByteArray& data) {
        QVERIFY(AtomicFile::write(o.photoPath(name), data).has_value());
    }

private slots:
    void cleanSessionIsOk() {
        QTemporaryDir root;
        SessionStore store(root.path());
        auto o = store.create("Bien", QDateTime::currentDateTime());
        QVERIFY(o);
        put(*o, "A.JPG", "a");
        o->session.addPhoto("A.JPG", {});
        const CheckReport r = SessionCheck::run(*o);
        QVERIFY2(r.ok(), qPrintable(r.summary()));
        QCOMPARE(r.summary(), QString("Sesión correcta"));
    }

    void findsMissingOrphansPartialsAndDuplicates() {
        QTemporaryDir root;
        SessionStore store(root.path());
        auto o = store.create("Mal", QDateTime::currentDateTime());
        QVERIFY(o);
        o->session.addPhoto("FALTA.JPG", {});
        put(*o, "A.JPG", "igual");
        put(*o, "A-2.JPG", "igual");
        put(*o, "B.JPG", "otra");  // mismo tamaño, contenido distinto: no es repetida
        o->session.addPhoto("A.JPG", {});
        put(*o, "C.JPG.part", "medio");
        put(*o, "notas.txt", "no es foto");

        const CheckReport r = SessionCheck::run(*o);
        QCOMPARE(r.missing, QStringList{"FALTA.JPG"});
        QCOMPARE(r.orphans, (QStringList{"A-2.JPG", "B.JPG"}));
        QCOMPARE(r.partials, QStringList{"C.JPG.part"});
        QCOMPARE(r.duplicates.size(), 1);
        QCOMPARE(r.duplicates.first().size(), 2);
        QVERIFY(r.summary().contains("1 sin archivo"));
    }

    void adoptsOrphansInFileTimeOrder() {
        QTemporaryDir root;
        SessionStore store(root.path());
        auto o = store.create("Huérfanas", QDateTime::currentDateTime());
        QVERIFY(o);
        put(*o, "SEGUNDA.JPG", "2");
        put(*o, "PRIMERA.JPG", "1");
        QFile first(o->photoPath("PRIMERA.JPG"));
        QVERIFY(first.open(QIODevice::ReadWrite));
        QVERIFY(first.setFileTime(QDateTime::currentDateTime().addSecs(-60),
                                  QFileDevice::FileModificationTime));
        first.close();

        const CheckReport r = SessionCheck::run(*o);
        QCOMPARE(SessionCheck::adoptOrphans(*o, r), 2);
        QCOMPARE(o->session.photos().at(0).file, QString("PRIMERA.JPG"));
        QVERIFY(SessionCheck::run(*o).ok());
    }

    void unreadableFilesAreNotReportedAsDuplicates() {
        TETHERSTUDIO_SKIP_WITHOUT_UNIX_PERMISSIONS();
        QTemporaryDir root;
        SessionStore store(root.path());
        auto o = store.create("Ilegibles", QDateTime::currentDateTime());
        QVERIFY(o);
        put(*o, "A.JPG", "aaaa");
        put(*o, "B.JPG", "bbbb");
        o->session.addPhoto("A.JPG", {});
        o->session.addPhoto("B.JPG", {});
        QFile::setPermissions(o->photoPath("A.JPG"), QFileDevice::Permissions{});
        QFile::setPermissions(o->photoPath("B.JPG"), QFileDevice::Permissions{});
        const CheckReport r = SessionCheck::run(*o);
        QFile::setPermissions(o->photoPath("A.JPG"),
                              QFileDevice::ReadOwner | QFileDevice::WriteOwner);
        QFile::setPermissions(o->photoPath("B.JPG"),
                              QFileDevice::ReadOwner | QFileDevice::WriteOwner);
        QVERIFY(r.duplicates.isEmpty());
        QVERIFY(SessionCheck::run(*o, false).duplicates.isEmpty());
    }

    void largeSameSizeFilesDifferingAfterThePrefixAreNotDuplicates() {
        QTemporaryDir root;
        SessionStore store(root.path());
        auto o = store.create("Grandes", QDateTime::currentDateTime());
        QVERIFY(o);
        QByteArray a(200 * 1024, 'x');
        QByteArray b = a;
        b[150 * 1024] = 'y';  // igual en los primeros 64 KB, distinto después
        put(*o, "A.ARW", a);
        put(*o, "B.ARW", b);
        put(*o, "C.ARW", a);
        for (const auto* n : {"A.ARW", "B.ARW", "C.ARW"}) o->session.addPhoto(n, {});
        const CheckReport r = SessionCheck::run(*o);
        QCOMPARE(r.duplicates.size(), 1);
        QCOMPARE(r.duplicates.first(), (QStringList{"A.ARW", "C.ARW"}));
    }

    void oldSessionsDoNotAdoptOtherImagesOfTheirFolder() {
        QTemporaryDir dir;
        OpenedSession old{dir.path(), {}, {}};  // sin «photos/»: formato antiguo
        QVERIFY(old.session.addPhoto("A.JPG", QDateTime::currentDateTime()));
        for (const char* name : {"A.JPG", "recorte.JPG"})
            QVERIFY(AtomicFile::write(dir.filePath(name), name).has_value());
        const CheckReport report = SessionCheck::run(old, false);
        QVERIFY(report.missing.isEmpty());
        QVERIFY(report.orphans.isEmpty());
    }
};

QTEST_GUILESS_MAIN(TstSessionCheck)
#include "tst_session_check.moc"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTest>

#include <optional>

#include "core/update/Downloader.h"
#include "core/update/UpdateChecker.h"

using namespace tetherstudio;
using namespace std::chrono_literals;

namespace {

constexpr int kWaitMs = 5000;

/// Servidor HTTP de mentira: contesta siempre lo mismo y cuenta las peticiones.
class FakeGitHub : public QObject {
public:
    explicit FakeGitHub(QByteArray answer) : answer_(std::move(answer)) {
        server_.listen(QHostAddress::LocalHost, 0);
        connect(&server_, &QTcpServer::newConnection, this, [this] {
            QTcpSocket* socket = server_.nextPendingConnection();
            connect(socket, &QTcpSocket::readyRead, socket, [this, socket] {
                const QByteArray chunk = socket->readAll();
                request_ = chunk;
                ++requests_;
                socket->write(answer_);
                socket->disconnectFromHost();
            });
        });
    }
    QUrl url(const QString& path = QStringLiteral("/latest")) const {
        return QUrl(QStringLiteral("http://127.0.0.1:%1%2").arg(server_.serverPort()).arg(path));
    }
    const QByteArray& request() const { return request_; }
    int requests() const { return requests_; }

private:
    QTcpServer server_;
    QByteArray answer_;
    QByteArray request_;
    int requests_ = 0;
};

QByteArray recorded(const QString& name) {
    QFile f(QStringLiteral(TETHERSTUDIO_TEST_DATA "/update/") + name);
    if (!f.open(QIODevice::ReadOnly)) qFatal("falta %s", qPrintable(f.fileName()));
    return f.readAll();
}

QByteArray httpOk(const QByteArray& body) {
    return "HTTP/1.1 200 OK\r\nContent-Type: application/octet-stream\r\nContent-Length: " +
           QByteArray::number(body.size()) + "\r\nConnection: close\r\n\r\n" + body;
}

/// Opciones de prueba: forzado aunque no sea Windows, contra el servidor local.
update::UpdateChecker::Options options(const FakeGitHub& server, const char* current) {
    update::UpdateChecker::Options o;
    o.current = *update::Version::parse(QString::fromUtf8(current));
    o.latestUrl = server.url();
    o.allowed = [port = server.url().port()](const QUrl& u) {
        return u.host() == QStringLiteral("127.0.0.1") && u.port() == port;
    };
    o.firstDelay = 10ms;
    o.interval = 1h;
    o.enabled = true;
    return o;
}

/// Lo que contestó el comprobador: la versión nueva, «al día» o el error.
struct Outcome {
    std::optional<QString> newer;
    bool upToDate = false;
    QString error;
    bool done() const { return newer || upToDate || !error.isEmpty(); }
};

void watch(update::UpdateChecker& checker, Outcome& out) {
    QObject::connect(&checker, &update::UpdateChecker::updateAvailable, &checker,
                     [&out](const update::ReleaseInfo& r) { out.newer = r.version.toString(); });
    QObject::connect(&checker, &update::UpdateChecker::upToDate, &checker, [&out] { out.upToDate = true; });
    QObject::connect(&checker, &update::UpdateChecker::failed, &checker,
                     [&out](const QString& e) { out.error = e; });
}

QString sha256(const QByteArray& data) {
    return QString::fromLatin1(QCryptographicHash::hash(data, QCryptographicHash::Sha256).toHex());
}

/// Un release que apunta al ZIP del servidor de mentira.
update::ReleaseInfo releaseAt(const FakeGitHub& server, const QByteArray& zip, QString hash) {
    update::ReleaseInfo r;
    r.version = *update::Version::parse(QStringLiteral("1.2"));
    r.zipName = QStringLiteral("TetherStudio-1.2-win64.zip");
    r.zipUrl = server.url(QStringLiteral("/zip"));
    r.zipSize = zip.size();
    r.sha256 = std::move(hash);
    return r;
}

update::Downloader::Options downloadOptions(QList<const FakeGitHub*> servers) {
    update::Downloader::Options o;
    o.allowed = [servers](const QUrl& u) {
        for (const FakeGitHub* s : servers)
            if (u.port() == s->url().port()) return true;
        return false;
    };
    return o;
}

/// Lo que dejó la descarga: la ruta final o el error, y el último progreso.
struct Download {
    QString path;
    QString error;
    qint64 received = 0;
    bool done() const { return !path.isEmpty() || !error.isEmpty(); }
};

void watch(update::Downloader& downloader, Download& out) {
    QObject::connect(&downloader, &update::Downloader::finished, &downloader,
                     [&out](const QString& path) { out.path = path; });
    QObject::connect(&downloader, &update::Downloader::failed, &downloader,
                     [&out](const QString& e) { out.error = e; });
    QObject::connect(&downloader, &update::Downloader::progress, &downloader,
                     [&out](qint64 received, qint64) { out.received = received; });
}

QStringList filesIn(const QString& folder) { return QDir(folder).entryList(QDir::Files); }

}  // namespace

class TstUpdateChecker : public QObject {
    Q_OBJECT

private slots:
    void findsANewerVersionAfterTheFirstDelay() {
        FakeGitHub github(httpOk(recorded("valido.json")));
        update::UpdateChecker checker(options(github, "1.1.0"));
        Outcome out;
        watch(checker, out);
        checker.start();
        QCOMPARE(github.requests(), 0);
        QTRY_VERIFY_WITH_TIMEOUT(out.done(), kWaitMs);
        QCOMPARE(out.newer.value_or(out.error), QString("1.2.0"));
    }

    void sameVersionIsUpToDate() {
        FakeGitHub github(httpOk(recorded("valido.json")));
        update::UpdateChecker checker(options(github, "1.2"));
        Outcome out;
        watch(checker, out);
        checker.checkNow();
        QTRY_VERIFY_WITH_TIMEOUT(out.done(), kWaitMs);
        QVERIFY2(out.upToDate, qPrintable(out.error));
    }

    void draftOrBrokenAnswerFails() {
        FakeGitHub github(httpOk(recorded("borrador.json")));
        update::UpdateChecker checker(options(github, "1.1"));
        Outcome out;
        watch(checker, out);
        checker.checkNow();
        QTRY_VERIFY_WITH_TIMEOUT(out.done(), kWaitMs);
        QVERIFY(!out.error.isEmpty());
    }

    void checksAgainEveryInterval() {
        FakeGitHub github(httpOk(recorded("valido.json")));
        auto o = options(github, "1.2");
        o.interval = 50ms;
        update::UpdateChecker checker(o);
        checker.start();
        QTRY_VERIFY_WITH_TIMEOUT(github.requests() >= 3, kWaitMs);
    }

    void sendsNoUserData() {
        FakeGitHub github(httpOk(recorded("valido.json")));
        update::UpdateChecker checker(options(github, "1.1"));
        Outcome out;
        watch(checker, out);
        checker.checkNow();
        QTRY_VERIFY_WITH_TIMEOUT(out.done(), kWaitMs);
        const QByteArray request = github.request().toLower();
        QVERIFY(request.startsWith("get /latest http/1.1"));
        QVERIFY(!request.contains("cookie"));
        QVERIFY(!request.contains("authorization"));
        const QByteArray user = qgetenv("USER").toLower();
        if (!user.isEmpty()) QVERIFY(!request.contains(user));
        QVERIFY(request.contains("user-agent: reveluzcapture"));
    }

    void refusesRedirectsOutsideTheAllowedHosts() {
        FakeGitHub elsewhere(httpOk(recorded("valido.json")));
        FakeGitHub github("HTTP/1.1 302 Found\r\nLocation: " + elsewhere.url().toEncoded() +
                          "\r\nContent-Length: 0\r\nConnection: close\r\n\r\n");
        update::UpdateChecker checker(options(github, "1.1"));
        Outcome out;
        watch(checker, out);
        checker.checkNow();
        QTRY_VERIFY_WITH_TIMEOUT(out.done(), kWaitMs);
        QVERIFY(!out.error.isEmpty());
        QCOMPARE(elsewhere.requests(), 0);
    }

    void refusesAStartAddressOutsideThePolicy() {
        FakeGitHub github(httpOk(recorded("valido.json")));
        auto o = options(github, "1.1");
        o.allowed = [](const QUrl&) { return false; };
        update::UpdateChecker checker(o);
        Outcome out;
        watch(checker, out);
        checker.checkNow();
        QTRY_VERIFY_WITH_TIMEOUT(out.done(), kWaitMs);
        QVERIFY(!out.error.isEmpty());
        QCOMPARE(github.requests(), 0);
    }

    void disabledDoesNothing() {
        FakeGitHub github(httpOk(recorded("valido.json")));
        auto o = options(github, "1.1");
        o.enabled = false;
        update::UpdateChecker checker(o);
        checker.start();
        QTest::qWait(200);
        QCOMPARE(github.requests(), 0);
    }

    void environmentVariableTurnsItOff() {
        qputenv("TETHERSTUDIO_NO_UPDATE", "1");
        QVERIFY(!update::UpdateChecker::enabledByDefault());
        qunsetenv("TETHERSTUDIO_NO_UPDATE");
#ifdef Q_OS_WIN
        QVERIFY(update::UpdateChecker::enabledByDefault());
#else
        QVERIFY(!update::UpdateChecker::enabledByDefault());
#endif
    }

    // Downloader: a update/*.part, comprobando la huella, y luego al nombre final.
    void downloadsVerifiesAndRenames() {
        const QByteArray zip(300 * 1024, 'z');
        FakeGitHub server(httpOk(zip));
        QTemporaryDir dir;
        update::Downloader downloader(downloadOptions({&server}));
        Download out;
        watch(downloader, out);
        downloader.start(releaseAt(server, zip, sha256(zip)), dir.path());
        QTRY_VERIFY_WITH_TIMEOUT(out.done(), kWaitMs);
        QVERIFY2(out.error.isEmpty(), qPrintable(out.error));
        QCOMPARE(out.path, dir.filePath("TetherStudio-1.2-win64.zip"));
        QCOMPARE(filesIn(dir.path()), QStringList{"TetherStudio-1.2-win64.zip"});
        QCOMPARE(out.received, zip.size());
        QFile file(out.path);
        QVERIFY(file.open(QIODevice::ReadOnly));
        QCOMPARE(file.readAll(), zip);
    }

    void wrongFingerprintDeletesAndFails() {
        const QByteArray zip(1000, 'z');
        FakeGitHub server(httpOk(zip));
        QTemporaryDir dir;
        update::Downloader downloader(downloadOptions({&server}));
        Download out;
        watch(downloader, out);
        downloader.start(releaseAt(server, zip, QString(64, u'0')), dir.path());
        QTRY_VERIFY_WITH_TIMEOUT(out.done(), kWaitMs);
        QVERIFY(out.path.isEmpty());
        QVERIFY(out.error.contains("huella", Qt::CaseInsensitive));
        QVERIFY(filesIn(dir.path()).isEmpty());
    }

    void takesTheFingerprintFromTheSha256File() {
        const QByteArray zip(2000, 'q');
        FakeGitHub server(httpOk(zip));
        FakeGitHub sums(httpOk(sha256(zip).toUpper().toLatin1() + "  TetherStudio-1.2-win64.zip\n"));
        QTemporaryDir dir;
        update::Downloader downloader(downloadOptions({&server, &sums}));
        Download out;
        watch(downloader, out);
        auto release = releaseAt(server, zip, {});
        release.sha256Url = sums.url(QStringLiteral("/zip.sha256"));
        downloader.start(release, dir.path());
        QTRY_VERIFY_WITH_TIMEOUT(out.done(), kWaitMs);
        QVERIFY2(out.error.isEmpty(), qPrintable(out.error));
        QCOMPARE(sums.requests(), 1);
    }

    void refusesWithoutFingerprintOrTooBig() {
        const QByteArray zip(4000, 'z');
        FakeGitHub server(httpOk(zip));
        QTemporaryDir dir;
        {
            update::Downloader downloader(downloadOptions({&server}));
            Download out;
            watch(downloader, out);
            downloader.start(releaseAt(server, zip, {}), dir.path());
            QTRY_VERIFY_WITH_TIMEOUT(out.done(), kWaitMs);
            QVERIFY(!out.error.isEmpty());
            QCOMPARE(server.requests(), 0);
        }
        // El servidor manda más de lo permitido aunque el release diga menos.
        auto o = downloadOptions({&server});
        o.maxBytes = 1000;
        update::Downloader downloader(o);
        Download out;
        watch(downloader, out);
        auto release = releaseAt(server, zip, sha256(zip));
        release.zipSize = 500;
        downloader.start(release, dir.path());
        QTRY_VERIFY_WITH_TIMEOUT(out.done(), kWaitMs);
        QVERIFY(!out.error.isEmpty());
        QVERIFY(filesIn(dir.path()).isEmpty());
        QCOMPARE(update::Downloader::Options{}.maxBytes, 500LL * 1024 * 1024);
    }

    void defaultsMatchTheSpecification() {
        const update::UpdateChecker::Options o;
        QCOMPARE(o.firstDelay, std::chrono::milliseconds(10s));
        QCOMPARE(o.interval, std::chrono::milliseconds(6h));
        QCOMPARE(o.latestUrl, update::UrlPolicy::latestRelease());
    }
};

QTEST_GUILESS_MAIN(TstUpdateChecker)
#include "tst_update_checker.moc"

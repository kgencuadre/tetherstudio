#include <QtTest>

#include "core/update/ReleaseInfo.h"
#include "core/update/UrlPolicy.h"
#include "core/update/Version.h"

using namespace tetherstudio;

namespace {

QByteArray recorded(const QString& name) {
    QFile f(QStringLiteral(TETHERSTUDIO_TEST_DATA "/update/") + name);
    if (!f.open(QIODevice::ReadOnly)) qFatal("falta %s", qPrintable(f.fileName()));
    return f.readAll();
}

QString projectFile(const QString& relative) {
    QFile f(QStringLiteral(TETHERSTUDIO_TEST_DATA "/../../") + relative);
    if (!f.open(QIODevice::ReadOnly)) qFatal("falta %s", qPrintable(f.fileName()));
    return QString::fromUtf8(f.readAll());
}

}  // namespace

class TstUpdate : public QObject {
    Q_OBJECT

private slots:
    void parsesTagsAndPlainNumbers_data() {
        QTest::addColumn<QString>("text");
        QTest::addColumn<QList<int>>("parts");
        QTest::newRow("con v") << "v1.2.3" << QList<int>{1, 2, 3};
        QTest::newRow("dos partes") << "1.2" << QList<int>{1, 2, 0};
        QTest::newRow("V mayúscula") << "V0.6.6" << QList<int>{0, 6, 6};
        QTest::newRow("espacios") << "  v1.1  " << QList<int>{1, 1, 0};
        QTest::newRow("una parte") << "2" << QList<int>{2, 0, 0};
    }
    void parsesTagsAndPlainNumbers() {
        QFETCH(QString, text);
        QFETCH(QList<int>, parts);
        const auto v = update::Version::parse(text);
        QVERIFY2(v, qPrintable(v ? QString() : v.error()));
        QCOMPARE(v->major, parts.at(0));
        QCOMPARE(v->minor, parts.at(1));
        QCOMPARE(v->patch, parts.at(2));
    }

    void rejectsInvalidText_data() {
        QTest::addColumn<QString>("text");
        QTest::newRow("vacío") << "";
        QTest::newRow("solo v") << "v";
        QTest::newRow("letras") << "uno.dos";
        QTest::newRow("punto final") << "1.2.";
        QTest::newRow("punto doble") << "1..2";
        QTest::newRow("cuatro partes") << "1.2.3.4";
        QTest::newRow("negativo") << "-1.2";
        QTest::newRow("sufijo") << "1.2-beta";
        QTest::newRow("enorme") << "99999999999.0";
    }
    void rejectsInvalidText() {
        QFETCH(QString, text);
        const auto v = update::Version::parse(text);
        QVERIFY(!v);
        QVERIFY(!v.error().isEmpty());
    }

    void comparesNumerically() {
        const auto v = [](const char* t) { return *update::Version::parse(QString::fromUtf8(t)); };
        QVERIFY(v("1.10") > v("1.9"));
        QVERIFY(v("v1.1") > v("0.6.6"));
        QVERIFY(v("1.2") == v("v1.2.0"));
        QVERIFY(v("0.6.6") < v("0.6.10"));
        QVERIFY(v("2.0") > v("1.99.99"));
    }

    // ReleaseInfo: el JSON de «releases/latest» de GitHub.
    void readsAValidRelease() {
        const auto r = update::ReleaseInfo::parse(recorded("valido.json"));
        QVERIFY2(r, qPrintable(r ? QString() : r.error()));
        QCOMPARE(r->version.toString(), QString("1.2.0"));
        QCOMPARE(r->zipName, QString("TetherStudio-1.2-win64.zip"));
        QCOMPARE(r->zipUrl.toString(), QString("https://github.com/kgencuadre/tethersession-releases/"
                                               "releases/download/v1.2/TetherStudio-1.2-win64.zip"));
        QCOMPARE(r->zipSize, 52428800);
        QCOMPARE(r->sha256, QString(64, u'a'));
        QVERIFY(r->sha256Url.isEmpty());
        QCOMPARE(r->notes, QString("Mejoras."));
        QVERIFY(r->installable());
    }

    void takesTheFingerprintFromTheSha256Asset() {
        const auto r = update::ReleaseInfo::parse(recorded("huella-aparte.json"));
        QVERIFY2(r, qPrintable(r ? QString() : r.error()));
        QCOMPARE(r->version.toString(), QString("1.2.1"));
        QVERIFY(r->sha256.isEmpty());
        QVERIFY(r->sha256Url.toString().endsWith("TetherStudio-1.2.1-win64.zip.sha256"));
        QVERIFY(r->installable());
    }

    void withoutFingerprintIsNotInstallable() {
        const auto r = update::ReleaseInfo::parse(recorded("sin-huella.json"));
        QVERIFY2(r, qPrintable(r ? QString() : r.error()));
        QVERIFY(!r->installable());
    }

    void rejectsDraftsPrereleasesAndPaths_data() {
        QTest::addColumn<QString>("file");
        QTest::newRow("borrador") << "borrador.json";
        QTest::newRow("prerelease") << "prerelease.json";
        QTest::newRow("asset con ruta") << "con-ruta.json";
    }
    void rejectsDraftsPrereleasesAndPaths() {
        QFETCH(QString, file);
        const auto r = update::ReleaseInfo::parse(recorded(file));
        QVERIFY(!r);
        QVERIFY(!r.error().isEmpty());
    }

    void rejectsBrokenJson_data() {
        QTest::addColumn<QByteArray>("json");
        QTest::newRow("no es JSON") << QByteArray("<html>");
        QTest::newRow("lista") << QByteArray("[]");
        QTest::newRow("sin etiqueta") << QByteArray(R"({"draft":false,"prerelease":false,"assets":[]})");
        QTest::newRow("sin zip") << QByteArray(R"({"tag_name":"v1.2","assets":[]})");
        QTest::newRow("huella corta")
            << QByteArray("{\"tag_name\":\"v1.2\",\"assets\":[{\"name\":\"A-win64.zip\","
                          "\"browser_download_url\":\"https://github.com/a\",\"digest\":\"sha256:abc\"}]}");
    }
    void rejectsBrokenJson() {
        QFETCH(QByteArray, json);
        QVERIFY(!update::ReleaseInfo::parse(json));
    }

    // UrlPolicy: solo el repositorio de releases y los servidores de descarga de GitHub.
    void allowsOnlyTheReleasesRepository_data() {
        QTest::addColumn<QString>("url");
        QTest::addColumn<bool>("allowed");
        const QString repo = "kgencuadre/tethersession-releases";
        QTest::newRow("api latest") << "https://api.github.com/repos/" + repo + "/releases/latest" << true;
        QTest::newRow("descarga") << "https://github.com/" + repo + "/releases/download/v1.2/A-win64.zip" << true;
        QTest::newRow("objects") << "https://objects.githubusercontent.com/github-production-release-asset/1" << true;
        QTest::newRow("release-assets") << "https://release-assets.githubusercontent.com/x?sig=1" << true;
        QTest::newRow("host en mayúsculas") << "https://GitHub.com/" + repo + "/releases" << true;
        QTest::newRow("http") << "http://github.com/" + repo + "/releases" << false;
        QTest::newRow("otro repo") << "https://github.com/kgencuadre/otro/releases" << false;
        QTest::newRow("repo con prefijo") << "https://github.com/" + repo + "-falso/releases" << false;
        QTest::newRow("api otro repo") << "https://api.github.com/repos/otro/x/releases/latest" << false;
        QTest::newRow("salir con ..") << "https://github.com/" + repo + "/../../otro/x" << false;
        QTest::newRow("salir con %2e%2e") << "https://github.com/" + repo + "/%2e%2e/%2e%2e/otro/x" << false;
        QTest::newRow("dominio parecido") << "https://github.com.evil.com/" + repo + "/x" << false;
        QTest::newRow("subdominio falso") << "https://evilgithub.com/" + repo + "/x" << false;
        QTest::newRow("githubusercontent raíz") << "https://githubusercontent.com/x" << false;
        QTest::newRow("raw") << "https://raw.githubusercontent.com/" + repo + "/main/x" << false;
        QTest::newRow("punto final") << "https://github.com./" + repo + "/x" << false;
        QTest::newRow("usuario") << "https://a@github.com/" + repo + "/x" << false;
        QTest::newRow("puerto") << "https://github.com:8443/" + repo + "/x" << false;
        QTest::newRow("IP") << "https://140.82.112.3/" + repo + "/x" << false;
        QTest::newRow("vacía") << "" << false;
        QTest::newRow("relativa") << "/" + repo + "/x" << false;
    }
    void allowsOnlyTheReleasesRepository() {
        QFETCH(QString, url);
        QFETCH(bool, allowed);
        QCOMPARE(update::UrlPolicy::isAllowed(QUrl(url)), allowed);
    }

    void checksEveryRedirect() {
        const QUrl from("https://github.com/kgencuadre/tethersession-releases/releases/download/v1.2/A-win64.zip");
        const auto cdn = update::UrlPolicy::redirect(from, "https://objects.githubusercontent.com/a/b?x=1");
        QVERIFY2(cdn, qPrintable(cdn ? QString() : cdn.error()));
        QCOMPARE(cdn->host(), QString("objects.githubusercontent.com"));
        // Relativa: se resuelve contra la anterior y también se comprueba.
        const auto relative = update::UrlPolicy::redirect(from, "/kgencuadre/tethersession-releases/x");
        QVERIFY(relative);
        QVERIFY(!update::UrlPolicy::redirect(from, "/kgencuadre/otro/x"));
        QVERIFY(!update::UrlPolicy::redirect(from, "https://evil.example/A-win64.zip"));
        QVERIFY(!update::UrlPolicy::redirect(from, "http://objects.githubusercontent.com/a"));
        QVERIFY(update::UrlPolicy::isAllowed(update::UrlPolicy::latestRelease()));
    }

    // MIG-01: la 0.6.x solo ve un ZIP que termina en «-win64.zip» y busca «tetherstudio.exe» dentro.
    void windowsPackageMeetsTheMigrationContract_data() {
        QTest::addColumn<QString>("script");
        QTest::newRow("make-zip") << "packaging/windows/make-zip.sh";
        QTest::newRow("cross-zip") << "packaging/windows/cross-zip.sh";
    }
    void windowsPackageMeetsTheMigrationContract() {
        QFETCH(QString, script);
        const QString text = projectFile(script);
        QVERIFY2(text.contains(QRegularExpression(R"(ZIP="\$DIST/[A-Za-z]+-\$VERSION-win64\.zip")")),
                 "el ZIP debe llamarse <nombre>-<versión>-win64.zip");
        QVERIFY2(text.contains(QStringLiteral("bin/TetherStudio.exe")),
                 "el ejecutable de Windows debe seguir llamándose TetherStudio.exe");
        const QString cmake = projectFile(QStringLiteral("src/app/CMakeLists.txt"));
        QVERIFY(cmake.contains(QStringLiteral("WIN32_EXECUTABLE TRUE OUTPUT_NAME TetherStudio)")));
    }

    void printsWithoutPrefix() {
        QCOMPARE(update::Version::parse("v1.2")->toString(), QString("1.2.0"));
    }
};

QTEST_GUILESS_MAIN(TstUpdate)
#include "tst_update.moc"

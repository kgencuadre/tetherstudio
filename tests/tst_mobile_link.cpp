#include <QtTest>

#include "core/network/MobileLink.h"
#include "core/network/StudioKey.h"

using namespace tetherstudio;

namespace {

MobileLink sample() {
    MobileLink link;
    link.host = QStringLiteral("estudio-mac");
    link.ip = QHostAddress(QStringLiteral("100.101.102.103"));
    link.key = StudioKey::generate();
    return link;
}

}  // namespace

class TstMobileLink : public QObject {
    Q_OBJECT

private slots:
    void buildsTheLinkTheMobileReads() {
        const MobileLink link = sample();
        const QString url = link.toUrl();
        QVERIFY(url.startsWith(QStringLiteral("tetherseleccion://conectar?v=1&")));
        QVERIFY(url.contains(QStringLiteral("host=estudio-mac")));
        QVERIFY(url.contains(QStringLiteral("ip=100.101.102.103")));
        QVERIFY(url.contains(QStringLiteral("key=") + StudioKey::normalize(link.key)));
    }

    void parsesItBack() {
        const MobileLink link = sample();
        const auto back = MobileLink::parse(link.toUrl());
        QVERIFY2(back, qPrintable(back ? QString() : back.error()));
        QCOMPARE(back->host, link.host);
        QCOMPARE(back->ip, link.ip);
        QVERIFY(StudioKey::matches(back->key, link.key));
    }

    void hostOrIpIsEnough() {
        MobileLink onlyIp = sample();
        onlyIp.host.clear();
        QVERIFY(MobileLink::parse(onlyIp.toUrl()));
        MobileLink onlyHost = sample();
        onlyHost.ip = QHostAddress();
        QVERIFY(MobileLink::parse(onlyHost.toUrl()));
    }

    void refusesBrokenLinks_data() {
        QTest::addColumn<QString>("url");
        const QString key = StudioKey::normalize(StudioKey::generate());
        QTest::newRow("esquema") << QStringLiteral("https://conectar?v=1&ip=100.64.0.1&key=") + key;
        QTest::newRow("acción") << QStringLiteral("tetherseleccion://otra?v=1&ip=100.64.0.1&key=") + key;
        QTest::newRow("versión") << QStringLiteral("tetherseleccion://conectar?v=2&ip=100.64.0.1&key=") + key;
        QTest::newRow("sin clave") << QStringLiteral("tetherseleccion://conectar?v=1&ip=100.64.0.1");
        QTest::newRow("clave rota") << QStringLiteral("tetherseleccion://conectar?v=1&ip=100.64.0.1&key=ABC");
        QTest::newRow("sin equipo") << QStringLiteral("tetherseleccion://conectar?v=1&key=") + key;
        QTest::newRow("IP fuera de Tailscale")
            << QStringLiteral("tetherseleccion://conectar?v=1&ip=192.168.1.5&key=") + key;
        QTest::newRow("nombre raro")
            << QStringLiteral("tetherseleccion://conectar?v=1&host=a/b&key=") + key;
        QTest::newRow("vacío") << QString();
    }
    void refusesBrokenLinks() {
        QFETCH(QString, url);
        QVERIFY(!MobileLink::parse(url));
    }

    void incompleteLinkHasNoUrl() {
        MobileLink link = sample();
        link.key.clear();
        QVERIFY(link.toUrl().isEmpty());
    }

    void drawsTheQr() {
        const QString url = sample().toUrl();
        const QImage qr = MobileLink::qrImage(url, 4);
        QVERIFY(!qr.isNull());
        QCOMPARE(qr.width(), qr.height());
        const int modules = qr.width() / 4;
        QCOMPARE(qr.width() % 4, 0);
        QVERIFY(modules >= 21 + 2 * MobileLink::kQrBorder);
        // Margen blanco y, dentro, la esquina oscura del patrón de búsqueda.
        QCOMPARE(qr.pixelColor(0, 0), QColor(Qt::white));
        const int corner = MobileLink::kQrBorder * 4 + 1;
        QCOMPARE(qr.pixelColor(corner, corner), QColor(Qt::black));
        // El mismo texto siempre da el mismo dibujo.
        QCOMPARE(MobileLink::qrImage(url, 4), qr);
    }

    void emptyTextHasNoQr() {
        QVERIFY(MobileLink::qrImage(QString(), 4).isNull());
    }
};

QTEST_GUILESS_MAIN(TstMobileLink)
#include "tst_mobile_link.moc"

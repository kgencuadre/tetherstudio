#include <QtTest>

#include "core/business/Pricing.h"

using namespace tetherstudio::business;

// Paquetes, rebajas por cantidad, anticipo y maquillaje (informe de Windows, E).
class TstPricing : public QObject {
    Q_OBJECT

    static Package standard() {
        Package p;
        p.name = QStringLiteral("Estándar");
        p.included = 5;
        p.price = 50'000;
        p.extraPrice = 3'000;
        p.tiers = {Tier{10, 2'500, 0}, Tier{20, 2'000, 0}};
        return p;
    }

private slots:
    void moneyFollowsTheCurrency() {
        QCOMPARE(formatMoney(3000, Currency::CLP), QString("$3.000"));
        QCOMPARE(formatMoney(1234567, Currency::CLP), QString("$1.234.567"));
        QCOMPARE(formatMoney(0, Currency::CLP), QString("$0"));
        QCOMPARE(formatMoney(-5000, Currency::CLP), QString("-$5.000"));
        QCOMPARE(formatMoney(3000, Currency::USD), QString("US$3,000"));
        QCOMPARE(formatMoney(3000, Currency::EUR), QString("3.000 €"));
        QCOMPARE(formatMoney(3000, Currency::MXN), QString("MX$3,000"));
    }

    void volumeTierAppliesToEveryExtra() {
        const Package p = standard();
        QCOMPARE(unitPriceFor(p, 9), 3'000);
        QCOMPARE(unitPriceFor(p, 10), 2'500);
        QCOMPARE(unitPriceFor(p, 12), 2'500);  // las 12 a $2.500
        QCOMPARE(unitPriceFor(p, 25), 2'000);
        Package pct = p;
        pct.tiers = {Tier{5, std::nullopt, 20}};  // 20 % sobre el precio base
        QCOMPARE(unitPriceFor(pct, 5), 2'400);
    }

    void billCountsOnlyPickedPhotos() {
        Deal d;
        d.package = standard();
        d.advance = 20'000;
        d.makeup = Makeup::Due;
        d.makeupPrice = 15'000;
        const Bill b = computeBill(d, 17);  // 12 extra a $2.500
        QCOMPARE(b.extra, 12);
        QCOMPARE(b.unitPrice, 2'500);
        QCOMPARE(b.total, 50'000 + 12 * 2'500 + 15'000);
        QCOMPARE(b.paid, 20'000);  // maquillaje por pagar: no cuenta
        QCOMPARE(b.due, b.total - 20'000);

        d.makeup = Makeup::Paid;
        QCOMPARE(computeBill(d, 3).extra, 0);
        QCOMPARE(computeBill(d, 3).paid, 35'000);
        d.advance = 999'999;
        QCOMPARE(computeBill(d, 3).due, 0);  // nunca negativo
    }

    void hugeAmountsAreCapped() {
        Package p = standard();
        p.extraPrice = kMaxAmount * 10;
        QCOMPARE(sanitized(p).extraPrice, kMaxAmount);
        Deal d;
        d.package = sanitized(p);
        QVERIFY(computeBill(d, 1'000'000).total <= kMaxAmount);
    }

    void packagesRoundTripAndAreValidated() {
        const Package p = standard();
        const Package back = packageFromJson(toJson(p));
        QCOMPARE(back.name, p.name);
        QCOMPARE(back.tiers.size(), 2);
        QCOMPARE(back.tiers.at(1).unitPrice, std::optional<qint64>(2'000));

        QJsonObject bad = toJson(p);
        bad["name"] = QString("x").repeated(200) + "\u0007";
        bad["included"] = -4;
        QJsonArray many;
        for (int i = 0; i < 40; ++i) many.append(QJsonObject{{"fromExtra", i}, {"unitPrice", 100}});
        bad["tiers"] = many;
        const Package fixed = packageFromJson(bad);
        QCOMPARE(fixed.name.size(), kMaxName);
        QVERIFY(!fixed.name.contains(QChar(7)));
        QCOMPARE(fixed.included, 0);
        QCOMPARE(fixed.tiers.size(), kMaxTiers);
    }

    void dealRoundTrips() {
        Deal d;
        d.package = standard();
        d.advance = 30'000;
        d.sessionType = QStringLiteral("Book");
        d.makeup = Makeup::Paid;
        d.makeupPrice = 12'000;
        const Deal back = dealFromJson(toJson(d));
        QCOMPARE(back.package.name, QString("Estándar"));
        QCOMPARE(back.advance, 30'000);
        QCOMPARE(back.sessionType, QString("Book"));
        QCOMPARE(back.makeup, Makeup::Paid);
        QCOMPARE(back.makeupPrice, 12'000);
    }

    void packagesOfferedByType() {
        Package any = standard();
        Package book = standard();
        book.name = "Book";
        book.sessionTypes = {"Book"};
        const QVector<Package> all{any, book};
        QCOMPARE(packagesFor(all, "Familia").size(), 1);
        QCOMPARE(packagesFor(all, "Book").size(), 2);
    }
};

QTEST_GUILESS_MAIN(TstPricing)
#include "tst_pricing.moc"

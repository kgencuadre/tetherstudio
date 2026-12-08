#include <QtTest>

#include "app/DealController.h"
#include "app/PhotoModel.h"
#include "app/StudioProfiles.h"

using namespace tetherstudio;

// Cuenta de la sesión con paquete: contador de la galería, avisos al elegir y
// copia del paquete en la sesión (informe de Windows, E).
class TstDealController : public QObject {
    Q_OBJECT
    QTemporaryDir dir_;

    static QVariantMap standardPackage() {
        return {{"name", "Estándar"},
                {"included", 5},
                {"price", 50000},
                {"extraPrice", 3000},
                {"tiers", QVariantList{QVariantMap{{"fromExtra", 10}, {"unitPrice", 2500}}}},
                {"sessionTypes", QStringList{"Book"}}};
    }

    static Session photos(int n) {
        Session s;
        for (int i = 1; i <= n; ++i)
            s.addPhoto(QString("DSC%1.JPG").arg(i), QDateTime::currentDateTime());
        return s;
    }

private slots:
    void catalogComesFromTheActiveProfile() {
        QSettings set(dir_.filePath("c.ini"), QSettings::IniFormat);
        StudioProfiles profiles(&set);
        PhotoModel model;
        DealController deal(&profiles, &model);
        QVERIFY(deal.packagesFor("Book").isEmpty());  // sin perfil, sin paquetes
        profiles.create("Estudio");
        profiles.update("packages", QVariantList{standardPackage()});
        QCOMPARE(deal.packagesFor("Book").size(), 1);
        QCOMPARE(deal.packagesFor("Familia").size(), 0);  // solo para «Book»
        QCOMPARE(deal.money(3000), QString("$3.000"));
    }

    void billAndNoticesFollowThePicks() {
        QSettings set(dir_.filePath("b.ini"), QSettings::IniFormat);
        StudioProfiles profiles(&set);
        profiles.create("Estudio");
        profiles.update("packages", QVariantList{standardPackage()});
        profiles.update("makeupPrice", 10000);
        Session s = photos(8);
        PhotoModel model;
        model.setSession(&s, "/f");
        DealController deal(&profiles, &model);
        deal.setSession(&s);
        QVERIFY(!deal.bill().value("hasDeal").toBool());

        QSignalSpy edited(&deal, &DealController::edited);
        QVERIFY(deal.apply(
            {{"type", "Book"}, {"package", "Estándar"}, {"advance", 20000}, {"makeup", "due"}}));
        QCOMPARE(edited.count(), 1);
        QVERIFY(s.deal.has_value());
        QCOMPARE(s.deal->package.price, 50000);
        QVERIFY(!deal.apply({{"package", "No existe"}}));

        QSignalSpy notice(&model, &PhotoModel::notice);
        for (int i = 0; i < 4; ++i) model.togglePicked(i);
        QCOMPARE(notice.last().at(0).toString(), QString("4 de 5 elegidas · quedan 1"));
        model.togglePicked(4);
        QCOMPARE(notice.last().at(0).toString(), QString("Paquete completo · 5 de 5"));
        model.togglePicked(5);
        QCOMPARE(notice.last().at(0).toString(),
                 QString("Foto extra · 6 de 5 · Excedente $3.000 · Total $63.000"));
        const QVariantMap bill = deal.bill();
        QCOMPARE(bill.value("summary").toString(),
                 QString("ESTÁNDAR 6 / 5 · 1 extra ($3.000) · Total $63.000 · Falta $43.000"));
        QVERIFY(bill.value("over").toBool());

        // Precios ocultos: solo cantidades.
        profiles.update("showPrices", false);
        model.togglePicked(6);
        QCOMPARE(notice.last().at(0).toString(), QString("Foto extra · 7 de 5"));
        QCOMPARE(deal.bill().value("summary").toString(), QString("ESTÁNDAR 7 / 5 · 2 extra"));

        // «Todo el paquete» como anticipo.
        QVERIFY(deal.apply({{"type", "Book"}, {"package", "Estándar"}, {"allPackage", true}}));
        QCOMPARE(s.deal->advance, 50000);
        deal.clear();
        QVERIFY(!s.deal.has_value());
    }

    // Paquete sin precio, solo con cantidad de fotos: dentro del límite sale como
    // siempre; al pasarse se dice el excedente según la regla configurada.
    void packageWithoutPriceChargesOnlyTheExcess() {
        QSettings set(dir_.filePath("n.ini"), QSettings::IniFormat);
        StudioProfiles profiles(&set);
        profiles.create("Estudio");
        // Como lo guarda Ajustes: sin precio, base por foto y un tramo desde 3 extras.
        profiles.update("packages",
                        QVariantList{QVariantMap{
                            {"name", "Libre"},
                            {"included", 5},
                            {"extraBase", 3000},
                            {"tiers", QVariantList{QVariantMap{
                                          {"from", 3}, {"percent", false}, {"value", 2000}}}}}});
        Session s = photos(8);
        PhotoModel model;
        model.setSession(&s, "/f");
        DealController deal(&profiles, &model);
        deal.setSession(&s);
        QVERIFY(deal.apply({{"type", "Book"}, {"package", "Libre"}}));
        QSignalSpy notice(&model, &PhotoModel::notice);
        for (int i = 0; i < 5; ++i) model.togglePicked(i);
        QCOMPARE(notice.last().at(0).toString(), QString("Paquete completo · 5 de 5"));
        QCOMPARE(deal.bill().value("totalText").toString(), QString("$0"));
        QVERIFY(!deal.bill().value("summary").toString().contains("extra ("));

        model.togglePicked(5);  // 1 extra al precio base
        QCOMPARE(notice.last().at(0).toString(), QString("Foto extra · 6 de 5 · Excedente $3.000"));
        model.togglePicked(6);
        model.togglePicked(7);  // 3 extras: el tramo se aplica a las tres
        QCOMPARE(notice.last().at(0).toString(), QString("Foto extra · 8 de 5 · Excedente $6.000"));
        QCOMPARE(deal.bill().value("extraText").toString(), QString("$6.000"));
        QCOMPARE(deal.bill().value("dueText").toString(), QString("$6.000"));
        QCOMPARE(deal.bill().value("summary").toString(),
                 QString("LIBRE 8 / 5 · 3 extra ($6.000) · Total $6.000 · Falta $6.000"));

        profiles.update("showPrices", false);
        QCOMPARE(deal.bill().value("summary").toString(), QString("LIBRE 8 / 5 · 3 extra"));
    }

    void exportListHasHeaderAndBill() {
        QSettings set(dir_.filePath("x.ini"), QSettings::IniFormat);
        StudioProfiles profiles(&set);
        profiles.create("Estudio");
        profiles.update("packages", QVariantList{standardPackage()});
        Session s = photos(7);
        s.name = "Ana";
        s.createdAt = QDateTime(QDate(2026, 11, 29), QTime(10, 0));
        for (int i = 1; i <= 7; ++i) s.setPicked(QString("DSC%1.JPG").arg(i), true);
        PhotoModel model;
        model.setSession(&s, "/f");
        DealController deal(&profiles, &model);
        deal.setSession(&s);
        deal.apply({{"type", "Book"}, {"package", "Estándar"}, {"advance", 20000}});
        const QString text = deal.exportList({{"picked", true},
                                              {"stars", QVariantList{}},
                                              {"grouping", "single"},
                                              {"separator", "comma"},
                                              {"naming", "number"},
                                              {"includeBill", true}});
        QCOMPARE(text, QString("Ana · Book · 29-11-2026\n\n1, 2, 3, 4, 5, 6, 7\n\n"
                               "Paquete Estándar · 5 incluidas · $50.000\n"
                               "2 extra × $3.000 = $6.000\n"
                               "Total $56.000 · Pagado $20.000 · Falta $36.000\n"));
        // Sin la cuenta, sin pie.
        QVERIFY(!deal.exportList({{"picked", true}, {"naming", "jpg"}}).contains("Total"));
    }

    void changingProfilePricesKeepsTheSessionCopy() {
        QSettings set(dir_.filePath("k.ini"), QSettings::IniFormat);
        StudioProfiles profiles(&set);
        profiles.create("Estudio");
        profiles.update("packages", QVariantList{standardPackage()});
        Session s = photos(1);
        PhotoModel model;
        model.setSession(&s, "/f");
        DealController deal(&profiles, &model);
        deal.setSession(&s);
        deal.apply({{"type", "Book"}, {"package", "Estándar"}});
        QVariantMap dearer = standardPackage();
        dearer["price"] = 90000;
        profiles.update("packages", QVariantList{dearer});
        QCOMPARE(s.deal->package.price, 50000);
    }
};

QTEST_MAIN(TstDealController)
#include "tst_deal_controller.moc"

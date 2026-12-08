#include <QtTest>

#include "core/export/CategoryExport.h"

using namespace tetherstudio;
using namespace tetherstudio::CategoryExport;

// Exportar por categorías (informe de Windows, G): Elegidas y ★5…★1, agrupadas
// con títulos o en una sola lista sin repetidas.
class TstCategoryExport : public QObject {
    Q_OBJECT

    static Session sample() {
        Session s;
        for (int i = 1; i <= 6; ++i) s.addPhoto(QString("DSC0000%1.JPG").arg(i), {});
        s.setPicked("DSC00001.JPG", true);
        s.setPicked("DSC00002.JPG", true);
        s.setRating("DSC00002.JPG", 5);
        s.setRating("DSC00003.JPG", 5);
        s.setRating("DSC00004.JPG", 2);
        return s;
    }

private slots:
    void groupedByCategoryWithTitles() {
        Options o;
        o.picked = true;
        o.stars = {5, 2};
        o.naming = Naming::Arw;
        o.header = "Ana · Book · 29-11-2026";
        QCOMPARE(build(sample(), o), QString("Ana · Book · 29-11-2026\n\n"
                                             "Elegidas (2)\nDSC00001.ARW\nDSC00002.ARW\n\n"
                                             "★5 (2)\nDSC00002.ARW\nDSC00003.ARW\n\n"
                                             "★2 (1)\nDSC00004.ARW\n"));
    }

    void singleListWithoutRepeatsAndCommas() {
        Options o;
        o.picked = true;
        o.stars = {5};
        o.grouping = Grouping::SingleList;
        o.separator = Separator::Comma;
        o.naming = Naming::NumberOnly;
        QCOMPARE(build(sample(), o), QString("1, 2, 3\n"));
    }

    void namingVariants() {
        Options o;
        o.stars = {2};
        o.picked = false;
        o.grouping = Grouping::SingleList;
        o.naming = Naming::Bare;
        QCOMPARE(build(sample(), o), QString("DSC00004\n"));
        o.naming = Naming::Both;
        QCOMPARE(build(sample(), o), QString("DSC00004.JPG\nDSC00004.ARW\n"));
        o.naming = Naming::Jpg;
        QCOMPARE(build(sample(), o), QString("DSC00004.JPG\n"));
    }

    void emptyCategoriesAreSkippedAndFooterGoesLast() {
        Options o;
        o.picked = false;
        o.stars = {4, 2};
        o.naming = Naming::Jpg;
        o.footer = "Total $50.000";
        QCOMPARE(build(sample(), o), QString("★2 (1)\nDSC00004.JPG\n\nTotal $50.000\n"));
    }

    void numberComesFromTheName() {
        QCOMPARE(Session::numberFromName("DSC00042.JPG", 7), 42);
        QCOMPARE(Session::numberFromName("retrato.jpg", 7), 7);
        QCOMPARE(Session::numberFromName("DSC0042-2.JPG", 1), 42);
    }
};

QTEST_GUILESS_MAIN(TstCategoryExport)
#include "tst_category_export.moc"

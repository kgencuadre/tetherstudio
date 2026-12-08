#include <QtTest>

#include "core/export/SelectionExport.h"

using namespace tetherstudio;

class TstSelectionExport : public QObject {
    Q_OBJECT

    static Session sample() {
        Session s;
        for (const auto& n : {"DSC0001.JPG", "DSC0002.JPG", "DSC0003.JPG", "DSC0004.JPG"})
            s.addPhoto(n, {});
        s.setPicked("DSC0002.JPG", true);
        s.setPicked("DSC0004.JPG", true);
        s.setRating("DSC0003.JPG", 4);
        return s;
    }

private slots:
    void linesWithOriginalExtension() {
        SelectionExport::Options o;
        o.filter = PhotoFilter::Picked;
        QCOMPARE(SelectionExport::build(sample(), o), QString("DSC0002.JPG\nDSC0004.JPG\n"));
    }

    void extensionModes_data() {
        QTest::addColumn<int>("mode");
        QTest::addColumn<QString>("expected");
        QTest::newRow("stem") << int(SelectionExport::Extension::None) << "DSC0002\nDSC0004\n";
        QTest::newRow("arw") << int(SelectionExport::Extension::Arw)
                             << "DSC0002.ARW\nDSC0004.ARW\n";
        QTest::newRow("jpg") << int(SelectionExport::Extension::Jpg)
                             << "DSC0002.JPG\nDSC0004.JPG\n";
        QTest::newRow("both") << int(SelectionExport::Extension::JpgAndArw)
                              << "DSC0002.JPG\nDSC0002.ARW\nDSC0004.JPG\nDSC0004.ARW\n";
    }
    void extensionModes() {
        QFETCH(int, mode);
        QFETCH(QString, expected);
        SelectionExport::Options o;
        o.filter = PhotoFilter::Picked;
        o.extension = static_cast<SelectionExport::Extension>(mode);
        QCOMPARE(SelectionExport::build(sample(), o), expected);
    }

    void commaSeparatedForLightroom() {
        SelectionExport::Options o;
        o.filter = PhotoFilter::Picked;
        o.extension = SelectionExport::Extension::None;
        o.format = SelectionExport::Format::Comma;
        QCOMPARE(SelectionExport::build(sample(), o), QString("DSC0002, DSC0004"));
    }

    void ratedFilterAndMinimumStars() {
        SelectionExport::Options o;
        o.filter = PhotoFilter::Rated;
        QCOMPARE(SelectionExport::build(sample(), o), QString("DSC0003.JPG\n"));
        o.minRating = 5;
        QCOMPARE(SelectionExport::build(sample(), o), QString());
    }

    void emptySelectionGivesEmptyText() {
        Session s;
        QCOMPARE(SelectionExport::build(s, {}), QString());
    }

    void duplicateStemsAreListedOnce() {
        // DSC0001.JPG y DSC0001-2.JPG (renombrado por colisión) apuntan al mismo
        // original en la tarjeta: con extensión ARW deben salir una sola vez.
        Session s;
        s.addPhoto("DSC0001.JPG", {});
        s.addPhoto("DSC0001-2.JPG", {});
        s.addPhoto("DSC0001.ARW", {});
        SelectionExport::Options o;
        o.extension = SelectionExport::Extension::Arw;
        QCOMPARE(SelectionExport::build(s, o), QString("DSC0001.ARW\nDSC0001-2.ARW\n"));
    }
};

QTEST_GUILESS_MAIN(TstSelectionExport)
#include "tst_selection_export.moc"

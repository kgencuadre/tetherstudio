#include <QtTest>

#include "core/session/Session.h"

using namespace tetherstudio;

class TstSession : public QObject {
    Q_OBJECT

private slots:
    void addPhotoAppendsInArrivalOrder() {
        Session s;
        const QDateTime t = QDateTime::fromString("2026-11-27T10:00:00Z", Qt::ISODate);
        QVERIFY(s.addPhoto("DSC0001.JPG", t));
        QVERIFY(s.addPhoto("DSC0002.JPG", t.addSecs(2)));
        QCOMPARE(s.photos().size(), 2);
        QCOMPARE(s.photos().at(0).file, QString("DSC0001.JPG"));
        QCOMPARE(s.photos().at(1).arrivedAt, t.addSecs(2));
    }

    void addPhotoRejectsDuplicatesAndEmpty() {
        Session s;
        QVERIFY(s.addPhoto("A.JPG", QDateTime::currentDateTimeUtc()));
        QVERIFY(!s.addPhoto("A.JPG", QDateTime::currentDateTimeUtc()));
        QVERIFY(!s.addPhoto("", QDateTime::currentDateTimeUtc()));
        QCOMPARE(s.photos().size(), 1);
    }

    void ratingIsClampedAndPersistsPerPhoto() {
        Session s;
        s.addPhoto("A.JPG", {});
        QVERIFY(s.setRating("A.JPG", 4));
        QCOMPARE(s.photo("A.JPG")->rating, 4);
        QVERIFY(s.setRating("A.JPG", 9));
        QCOMPARE(s.photo("A.JPG")->rating, 5);
        QVERIFY(s.setRating("A.JPG", -3));
        QCOMPARE(s.photo("A.JPG")->rating, 0);
        QVERIFY(!s.setRating("NOPE.JPG", 3));
    }

    void pickToggles() {
        Session s;
        s.addPhoto("A.JPG", {});
        QVERIFY(s.setPicked("A.JPG", true));
        QVERIFY(s.photo("A.JPG")->picked);
        QVERIFY(s.togglePicked("A.JPG"));
        QVERIFY(!s.photo("A.JPG")->picked);
        QVERIFY(!s.togglePicked("NOPE.JPG"));
    }

    void filterSelectsExpectedPhotos_data() {
        QTest::addColumn<int>("filter");
        QTest::addColumn<QStringList>("expected");
        QTest::newRow("all") << int(PhotoFilter::All) << QStringList{"A", "B", "C", "D"};
        QTest::newRow("picked") << int(PhotoFilter::Picked) << QStringList{"B", "D"};
        QTest::newRow("rated") << int(PhotoFilter::Rated) << QStringList{"C", "D"};
        QTest::newRow("both") << int(PhotoFilter::PickedAndRated) << QStringList{"D"};
        QTest::newRow("either") << int(PhotoFilter::PickedOrRated) << QStringList{"B", "C", "D"};
    }
    void filterSelectsExpectedPhotos() {
        QFETCH(int, filter);
        QFETCH(QStringList, expected);
        Session s;
        for (const auto& n : {"A", "B", "C", "D"}) s.addPhoto(n, {});
        s.setPicked("B", true);
        s.setRating("C", 3);
        s.setPicked("D", true);
        s.setRating("D", 5);
        QStringList got;
        for (const auto& p : s.filtered(static_cast<PhotoFilter>(filter))) got << p.file;
        QCOMPARE(got, expected);
    }

    void countsSummarizeSelection() {
        Session s;
        for (const auto& n : {"A", "B", "C"}) s.addPhoto(n, {});
        s.setPicked("A", true);
        s.setRating("B", 2);
        QCOMPARE(s.pickedCount(), 1);
        QCOMPARE(s.ratedCount(), 1);
    }

    void markUnrenderableKeepsPhoto() {
        Session s;
        s.addPhoto("BAD.ARW", {});
        QVERIFY(s.setRenderable("BAD.ARW", false));
        QCOMPARE(s.photos().size(), 1);
        QVERIFY(!s.photo("BAD.ARW")->renderable);
    }

    void removePhotoDropsIt() {
        Session s;
        s.addPhoto("A", {});
        s.addPhoto("B", {});
        QVERIFY(s.removePhoto("A"));
        QVERIFY(!s.removePhoto("A"));
        QCOMPARE(s.photos().size(), 1);
        QVERIFY(!s.photo("A"));
    }
};

QTEST_GUILESS_MAIN(TstSession)
#include "tst_session.moc"

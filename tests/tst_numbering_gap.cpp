#include <QtTest>

#include "core/session/NumberingGap.h"

using namespace tetherstudio;

// P056a: fotos disparadas durante un corte quedan en la tarjeta; el salto en la
// numeración de la cámara dice cuáles.
class TstNumberingGap : public QObject {
    Q_OBJECT

private slots:
    void findsTheMissingRange() {
        const auto gap = findNumberingGap("DSC09871.JPG", "DSC09885.JPG");
        QVERIFY(gap);
        QCOMPARE(gap->first, QString("DSC09872"));
        QCOMPARE(gap->last, QString("DSC09884"));
        QCOMPARE(gap->count, 13);
    }
    void oneMissingPhoto() {
        const auto gap = findNumberingGap("DSC00009.JPG", "DSC00011.ARW");
        QVERIFY(gap);
        QCOMPARE(gap->first, QString("DSC00010"));
        QCOMPARE(gap->last, QString("DSC00010"));
        QCOMPARE(gap->count, 1);
    }
    void noGap_data() {
        QTest::addColumn<QString>("previous");
        QTest::addColumn<QString>("next");
        QTest::newRow("seguidas") << "DSC09871.JPG" << "DSC09872.JPG";
        QTest::newRow("RAW y JPEG de la misma") << "DSC09871.ARW" << "DSC09871.JPG";
        QTest::newRow("la numeración vuelve a empezar") << "DSC09999.JPG" << "DSC00001.JPG";
        QTest::newRow("otro prefijo") << "DSC09871.JPG" << "KEV09880.JPG";
        QTest::newRow("otro ancho") << "DSC09871.JPG" << "DSC009880.JPG";
        QTest::newRow("copia renombrada") << "DSC09871.JPG" << "DSC09880-2.JPG";
        QTest::newRow("sin número") << "retrato.JPG" << "DSC09880.JPG";
        QTest::newRow("sin anterior") << "" << "DSC09880.JPG";
    }
    void noGap() {
        QFETCH(QString, previous);
        QFETCH(QString, next);
        QVERIFY(!findNumberingGap(previous, next));
    }
    void knowsWhichNamesCarryTheCameraNumber() {
        QVERIFY(hasCameraNumber("DSC09871.JPG"));
        QVERIFY(!hasCameraNumber("DSC09871-2.JPG"));
        QVERIFY(!hasCameraNumber("retrato.JPG"));
    }
    void describesItForThePhotographer() {
        QCOMPARE(describeMissing({"Sony a7C", "DSC09872", "DSC09884", 13}),
                 QString("Faltan 13 fotos de Sony a7C (DSC09872–DSC09884): quedaron en la "
                         "tarjeta de la cámara"));
        QCOMPARE(describeMissing({"", "DSC00010", "DSC00010", 1}),
                 QString("Falta 1 foto (DSC00010): quedó en la tarjeta de la cámara"));
    }
};

QTEST_GUILESS_MAIN(TstNumberingGap)
#include "tst_numbering_gap.moc"

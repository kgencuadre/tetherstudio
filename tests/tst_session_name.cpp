#include <QtTest>

#include "core/session/SessionName.h"

using namespace tetherstudio;

class TstSessionName : public QObject {
    Q_OBJECT

private slots:
    void sanitize_data() {
        QTest::addColumn<QString>("input");
        QTest::addColumn<QString>("expected");
        QTest::newRow("plain") << "Retrato Ana" << "Retrato Ana";
        QTest::newRow("accents kept") << "Sesión Núñez" << "Sesión Núñez";
        QTest::newRow("slashes") << "a/b\\c" << "a-b-c";
        QTest::newRow("traversal") << "../../etc" << "etc";
        QTest::newRow("reserved") << "a:b*c?d\"e<f>g|h" << "a-b-c-d-e-f-g-h";
        QTest::newRow("trim dots spaces") << "  .hola.  " << "hola";
        QTest::newRow("collapse") << "a   --  b" << "a - b";
        QTest::newRow("control") << QString("a\tb\nc") << "a b c";
        QTest::newRow("empty") << "   " << "Sesión";
        QTest::newRow("only dots") << "..." << "Sesión";
        QTest::newRow("windows reserved") << "CON" << "CON-sesión";
    }
    void sanitize() {
        QFETCH(QString, input);
        QFETCH(QString, expected);
        QCOMPARE(SessionName::sanitize(input), expected);
    }

    void longNamesAreCut() {
        const QString s = SessionName::sanitize(QString(300, 'x'));
        QCOMPARE(s.size(), SessionName::kMaxLength);
    }

    void folderNameHasDatePrefix() {
        const QDateTime t = QDateTime::fromString("2026-11-27T10:00:00", Qt::ISODate);
        QCOMPARE(SessionName::folderName("Ana", t), QString("2026-11-27 Ana"));
    }

    void isSafeFileName_data() {
        QTest::addColumn<QString>("name");
        QTest::addColumn<bool>("safe");
        QTest::newRow("ok") << "DSC0001.JPG" << true;
        QTest::newRow("empty") << "" << false;
        QTest::newRow("dot") << "." << false;
        QTest::newRow("dotdot") << ".." << false;
        QTest::newRow("slash") << "a/b.JPG" << false;
        QTest::newRow("backslash") << "a\\b.JPG" << false;
        QTest::newRow("nul") << QString("a") + QChar(0) + "b" << false;
        QTest::newRow("colon") << "a:b.JPG" << false;
        QTest::newRow("control") << QString("a") + QChar(0x1F) + "b" << false;
        QTest::newRow("trailing dot") << "DSC." << false;
        // Windows: nombres de dispositivo (con cualquier extensión) y caracteres prohibidos.
        QTest::newRow("nul device") << "NUL.jpg" << false;
        QTest::newRow("com device") << "com1.ARW" << false;
        QTest::newRow("bare device") << "LPT9" << false;
        QTest::newRow("not a device") << "CONCIERTO.JPG" << true;
        QTest::newRow("angle") << "a<b>.JPG" << false;
        QTest::newRow("pipe") << "a|b.JPG" << false;
        QTest::newRow("question") << "a?.JPG" << false;
        QTest::newRow("star") << "a*.JPG" << false;
        QTest::newRow("quote") << "a\"b.JPG" << false;
        QTest::newRow("trailing space") << "DSC.JPG " << false;
        QTest::newRow("200 bytes") << QString(196, 'a') + ".JPG" << true;
        QTest::newRow("201 bytes") << QString(197, 'a') + ".JPG" << false;
        QTest::newRow("long utf8") << QString(101, QChar(0x00F1)) << false;  // 202 bytes
    }
    void isSafeFileName() {
        QFETCH(QString, name);
        QFETCH(bool, safe);
        QCOMPARE(SessionName::isSafeFileName(name), safe);
    }
};

QTEST_GUILESS_MAIN(TstSessionName)
#include "tst_session_name.moc"

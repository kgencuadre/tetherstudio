#include <QtTest>

#include "app/SessionListModel.h"

using namespace tetherstudio;

class TstSessionListModel : public QObject {
    Q_OBJECT

    static QVector<SessionSummary> three() {
        const QDateTime base(QDate(2026, 11, 1), QTime(10, 0));
        // Los tres últimos campos (elegidas, tipo y perfil) van vacíos.
        return {{"/r/a", "1", "Vieja", base, 3, 1, "/r/a/photos/A.JPG", {}, {}, {}, {}},
                {"/r/b", "2", "Nueva", base.addDays(5), 0, 0, {}, {}, {}, {}, {}},
                {"/r/c", "", "Rota", {}, 0, 0, {}, "session.json dañado", {}, {}, {}}};
    }

private slots:
    void newestFirstThenPinnedOnTop() {
        SessionListModel m;
        m.setSessions(three(), {});
        QCOMPARE(m.rowCount(), 3);
        QCOMPARE(m.data(m.index(0), SessionListModel::NameRole).toString(), QString("Nueva"));

        QVERIFY(m.togglePinned("/r/a"));
        QCOMPARE(m.data(m.index(0), SessionListModel::NameRole).toString(), QString("Vieja"));
        QVERIFY(m.data(m.index(0), SessionListModel::PinnedRole).toBool());
        QVERIFY(!m.togglePinned("/r/a"));
        QCOMPARE(m.data(m.index(0), SessionListModel::NameRole).toString(), QString("Nueva"));
    }

    void rolesForCoverAndErrors() {
        SessionListModel m;
        m.setSessions(three(), {"/r/c"});
        const QModelIndex broken = m.index(0);  // fijada
        QCOMPARE(m.data(broken, SessionListModel::ErrorRole).toString(),
                 QString("session.json dañado"));
        QVERIFY(m.data(broken, SessionListModel::DateRole).toString().isEmpty());
        QVERIFY(m.data(broken, SessionListModel::CoverRole).toString().isEmpty());
        const int old = 2;
        QVERIFY(m.data(m.index(old), SessionListModel::CoverRole)
                    .toString()
                    .startsWith("image://photo/"));
        QCOMPARE(m.data(m.index(old), SessionListModel::PhotoCountRole).toInt(), 3);
        QVERIFY(!m.data(m.index(7), SessionListModel::NameRole).isValid());
        QVERIFY(m.roleNames().values().contains("cover"));
    }
};

QTEST_GUILESS_MAIN(TstSessionListModel)
#include "tst_session_list_model.moc"

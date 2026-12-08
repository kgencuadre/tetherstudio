#include <QtTest>

#include "core/camera/MockBackend.h"

using namespace tetherstudio;

class TstMockBackend : public QObject {
    Q_OBJECT

private slots:
    void detectAndOpenReportModel() {
        MockBackend mock;
        const auto found = mock.detect();
        QVERIFY(found.has_value());
        QCOMPARE(found->size(), 1);
        const auto info = mock.open();
        QVERIFY(info.has_value());
        QCOMPARE(info->model, QString("Cámara de prueba"));
        QVERIFY(mock.isOpen());
        mock.close();
        QVERIFY(!mock.isOpen());
    }

    void pollWithoutOpenFails() {
        MockBackend mock;
        const auto r = mock.poll(10);
        QVERIFY(!r.has_value());
        QCOMPARE(int(r.error().kind), int(CameraError::Kind::NoCamera));
    }

    void scriptedStepsAreReturnedInOrder() {
        MockBackend mock;
        mock.script({MockBackend::Step::photo("A.JPG"), MockBackend::Step::idle(),
                     MockBackend::Step::error(CameraError::Kind::Io),
                     MockBackend::Step::photo("B.JPG")});
        QVERIFY(mock.open());

        auto r = mock.poll(0);
        QVERIFY(r.has_value());
        QCOMPARE(r->size(), 1);
        QCOMPARE(r->first().name, QString("A.JPG"));
        QVERIFY(!r->first().data.isEmpty());

        r = mock.poll(0);
        QVERIFY(r.has_value());
        QVERIFY(r->isEmpty());

        r = mock.poll(0);
        QVERIFY(!r.has_value());
        QCOMPARE(int(r.error().kind), int(CameraError::Kind::Io));

        r = mock.poll(0);
        QVERIFY(r.has_value());
        QCOMPARE(r->first().name, QString("B.JPG"));

        // Guion agotado: ya no llegan fotos.
        r = mock.poll(0);
        QVERIFY(r.has_value());
        QVERIFY(r->isEmpty());
    }

    void generatedPhotosAreValidJpegs() {
        MockBackend mock;
        mock.script({MockBackend::Step::photo("A.JPG")});
        QVERIFY(mock.open());
        const auto r = mock.poll(0);
        QVERIFY(r && !r->isEmpty());
        QImage img;
        QVERIFY(img.loadFromData(r->first().data, "JPG"));
        QVERIFY(img.width() > img.height());
    }

    void captureProducesPhotoWithIncreasingNames() {
        MockBackend mock;
        QVERIFY(mock.supportsCapture());
        QVERIFY(mock.open());
        const auto a = mock.capture();
        const auto b = mock.capture();
        QVERIFY(a && b);
        QVERIFY(a->name != b->name);
        QVERIFY(a->name.endsWith(".JPG"));
    }

    void openCanFailWhenScripted() {
        MockBackend mock;
        mock.failOpenWith(CameraError::Kind::Claimed);
        const auto r = mock.open();
        QVERIFY(!r.has_value());
        QCOMPARE(int(r.error().kind), int(CameraError::Kind::Claimed));
        QVERIFY(!mock.isOpen());
    }

    void autoModeEmitsEveryInterval() {
        MockBackend mock;
        mock.setAutoInterval(0);  // una foto por cada poll
        QVERIFY(mock.open());
        for (int i = 0; i < 3; ++i) {
            const auto r = mock.poll(0);
            QVERIFY(r && r->size() == 1);
        }
    }

    void demoIncludesPortraits() {
        QImage landscape;
        QImage portrait;
        QVERIFY(landscape.loadFromData(MockBackend::makeJpeg(1)));
        QVERIFY(portrait.loadFromData(MockBackend::makeJpeg(3)));
        QVERIFY(landscape.width() > landscape.height());
        QVERIFY(portrait.height() > portrait.width());
    }
};

QTEST_GUILESS_MAIN(TstMockBackend)
#include "tst_mock_backend.moc"

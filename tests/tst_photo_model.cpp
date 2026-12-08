#include <QtTest>

#include "app/PhotoImageProvider.h"
#include "app/PhotoModel.h"

using namespace tetherstudio;

class TstPhotoModel : public QObject {
    Q_OBJECT

    static Session fivePhotos() {
        Session s;
        for (int i = 1; i <= 5; ++i)
            s.addPhoto(QStringLiteral("DSC%1.JPG").arg(i),
                       QDateTime(QDate(2026, 11, 27), QTime(17, 19 + i)));
        return s;
    }

private slots:
    void exposesRolesInArrivalOrder() {
        Session s = fivePhotos();
        PhotoModel m;
        m.setSession(&s, "/fotos");
        QCOMPARE(m.rowCount(), 5);
        QCOMPARE(m.total(), 5);
        const QModelIndex first = m.index(0);
        QCOMPARE(m.data(first, PhotoModel::FileRole).toString(), QString("DSC1.JPG"));
        QCOMPARE(m.data(first, PhotoModel::PathRole).toString(), QString("/fotos/DSC1.JPG"));
        QCOMPARE(m.data(first, PhotoModel::NumberRole).toInt(), 1);
        QVERIFY(m.data(first, PhotoModel::SourceRole).toString().startsWith("image://photo/"));
        QVERIFY(!m.data(m.index(9), PhotoModel::FileRole).isValid());
        QVERIFY(m.roleNames().values().contains("picked"));
    }

    void editsEmitEditedAndCounts() {
        Session s = fivePhotos();
        PhotoModel m;
        m.setSession(&s, "/f");
        QSignalSpy edited(&m, &PhotoModel::edited);
        QSignalSpy changed(&m, &QAbstractItemModel::dataChanged);
        m.togglePicked(1);
        m.setRating(2, 9);  // se limita a 5
        m.setRating(2, 5);  // sin cambio: no avisa
        QCOMPARE(edited.count(), 2);
        QCOMPARE(changed.count(), 2);
        QCOMPARE(m.pickedCount(), 1);
        QCOMPARE(m.data(m.index(2), PhotoModel::RatingRole).toInt(), 5);
        m.togglePicked(99);  // fuera de rango: nada
        QCOMPARE(edited.count(), 2);
    }

    void filterKeepsArrivalNumbersAndDropsUnmatched() {
        Session s = fivePhotos();
        s.setPicked("DSC2.JPG", true);
        s.setPicked("DSC4.JPG", true);
        PhotoModel m;
        m.setSession(&s, "/f");
        m.setFilter(PhotoModel::Picked);
        QCOMPARE(m.rowCount(), 2);
        QCOMPARE(m.total(), 5);
        QCOMPARE(m.data(m.index(1), PhotoModel::NumberRole).toInt(), 4);  // N.º de llegada
        QCOMPARE(m.rowOf("DSC4.JPG"), 1);
        QCOMPARE(m.rowOf("DSC3.JPG"), -1);

        QSignalSpy removed(&m, &QAbstractItemModel::rowsRemoved);
        m.togglePicked(0);  // deja de cumplir el filtro
        QCOMPARE(removed.count(), 1);
        QCOMPARE(m.rowCount(), 1);
        QCOMPARE(m.fileAt(0), QString("DSC4.JPG"));

        m.setFilter(42);  // se limita al último filtro válido
        QCOMPARE(m.filter(), int(PhotoModel::Stars5));
    }

    void cameraFilterUsesThePrefixAndCombinesWithMarks() {
        Session s;
        const QDateTime at(QDate(2026, 12, 5), QTime(10, 0));
        s.addPhoto("AAA00001.JPG", at);
        s.addPhoto("BBB00001.JPG", at);
        s.addPhoto("_AAA00002.JPG", at);  // espacio Adobe RGB: mismo prefijo
        s.addPhoto("BBB00002.JPG", at);
        s.setPicked("BBB00002.JPG", true);
        PhotoModel m;
        m.setSession(&s, "/f");
        QCOMPARE(m.cameraPrefixes(), QStringList({"AAA", "BBB"}));

        QSignalSpy changed(&m, &PhotoModel::filterChanged);
        m.setCameraFilter("BBB");
        QCOMPARE(changed.count(), 1);
        QCOMPARE(m.rowCount(), 2);
        QCOMPARE(m.fileAt(0), QString("BBB00001.JPG"));
        m.setFilter(PhotoModel::Picked);  // se combina con elegidas
        QCOMPARE(m.rowCount(), 1);
        QCOMPARE(m.fileAt(0), QString("BBB00002.JPG"));
        m.setFilter(PhotoModel::All);

        m.setCameraFilter("AAA");
        QCOMPARE(m.rowCount(), 2);
        s.addPhoto("BBB00003.JPG", at);
        m.photoAppended();  // de otra cámara: no entra
        QCOMPARE(m.rowCount(), 2);

        // Otra sesión empieza con todas las cámaras.
        Session other;
        other.addPhoto("DSC00001.JPG", at);
        m.setSession(&other, "/f");
        QCOMPARE(m.cameraFilter(), QString());
        QCOMPARE(m.cameraPrefixes(), QStringList({"DSC"}));
        QCOMPARE(m.rowCount(), 1);
    }

    void appendedPhotoAppearsOnlyIfItMatches() {
        Session s = fivePhotos();
        PhotoModel m;
        m.setSession(&s, "/f");
        QSignalSpy inserted(&m, &QAbstractItemModel::rowsInserted);
        s.addPhoto("DSC6.JPG", {});
        m.photoAppended();
        QCOMPARE(inserted.count(), 1);
        QCOMPARE(m.rowCount(), 6);

        m.setFilter(PhotoModel::Picked);
        s.addPhoto("DSC7.JPG", {});
        m.photoAppended();
        QCOMPARE(inserted.count(), 1);  // no elegida: no entra con este filtro
        QCOMPARE(m.total(), 7);
    }

    void sameStarAgainClearsIt() {
        Session s = fivePhotos();
        PhotoModel m;
        m.setSession(&s, "/f");
        m.rate(0, 4);
        QCOMPARE(m.data(m.index(0), PhotoModel::RatingRole).toInt(), 4);
        m.rate(0, 4);  // la misma otra vez la quita
        QCOMPARE(m.data(m.index(0), PhotoModel::RatingRole).toInt(), 0);
        m.rate(0, 2);
        m.rate(0, 5);  // otra la cambia
        QCOMPARE(m.data(m.index(0), PhotoModel::RatingRole).toInt(), 5);
    }

    void removingKeepsArrivalOrderAndFilter() {
        Session s = fivePhotos();
        s.setPicked("DSC2.JPG", true);
        s.setPicked("DSC4.JPG", true);
        PhotoModel m;
        m.setSession(&s, "/f");
        QSignalSpy removed(&m, &QAbstractItemModel::rowsRemoved);
        QVERIFY(m.removeFile("DSC3.JPG"));
        QCOMPARE(removed.count(), 1);
        QCOMPARE(m.rowCount(), 4);
        QCOMPARE(m.fileAt(2), QString("DSC4.JPG"));
        m.setFilter(PhotoModel::Picked);
        QVERIFY(m.removeFile("DSC2.JPG"));
        QCOMPARE(m.rowCount(), 1);
        QCOMPARE(m.fileAt(0), QString("DSC4.JPG"));
        QVERIFY(!m.removeFile("NOPE.JPG"));
        QCOMPARE(m.total(), 3);
    }

    void numberComesFromTheFileName() {
        QCOMPARE(PhotoModel::numberFromName("DSC00042.JPG", 7), 42);
        QCOMPARE(PhotoModel::numberFromName("DSC09369.JPG", 7), 9369);
        QCOMPARE(PhotoModel::numberFromName("DSC00042-2.JPG", 7), 42);  // copia con sufijo
        QCOMPARE(PhotoModel::numberFromName("retrato.JPG", 7), 7);      // sin número: posición
    }

    void groupSelectionActions() {
        Session s = fivePhotos();
        PhotoModel m;
        m.setSession(&s, "/f");
        QSignalSpy edited(&m, &PhotoModel::edited);
        m.toggleSelected(0);
        m.selectRange(3, 2);  // en cualquier orden
        QCOMPARE(m.selectedCount(), 3);
        QCOMPARE(m.selectedFiles(), (QStringList{"DSC1.JPG", "DSC3.JPG", "DSC4.JPG"}));
        QVERIFY(m.data(m.index(2), PhotoModel::SelectedRole).toBool());

        m.rateSelected(4);
        QCOMPARE(m.selectedRating(), 4);
        m.rateSelected(4);  // todas tenían 4: se quita
        QCOMPARE(m.selectedRating(), 0);
        m.setRating(0, 2);
        QCOMPARE(m.selectedRating(), -1);  // difieren

        m.pickSelected(true);
        QVERIFY(m.selectedAllPicked());
        QCOMPARE(m.pickedCount(), 3);
        QVERIFY(edited.count() >= 4);

        // Con «Elegidas», quitar la elegida a todas las saca de la vista y de la selección.
        m.setFilter(PhotoModel::Picked);
        QCOMPARE(m.selectedCount(), 3);
        m.pickSelected(false);
        QCOMPARE(m.rowCount(), 0);
        QCOMPARE(m.selectedCount(), 0);  // nada invisible queda seleccionado (CAP-36)

        m.setFilter(PhotoModel::All);
        m.selectAll();
        QCOMPARE(m.selectedCount(), 5);
        m.setFilter(PhotoModel::Rated);  // el filtro oculta: deja de estar seleccionada
        QCOMPARE(m.selectedCount(), m.rowCount());
        m.clearSelection();
        QCOMPARE(m.selectedCount(), 0);
    }

    void starFiltersMatchTheExactNumber() {
        Session s = fivePhotos();
        s.setRating("DSC1.JPG", 3);
        s.setRating("DSC2.JPG", 4);
        s.setRating("DSC3.JPG", 3);
        PhotoModel m;
        m.setSession(&s, "/f");
        m.setFilter(PhotoModel::Stars3);
        QCOMPARE(m.rowCount(), 2);  // exactamente 3, no «3 o más»
        QCOMPARE(m.fileAt(1), QString("DSC3.JPG"));
        // Recuentos de cada opción: [sin estrellas, ★1 … ★5].
        QCOMPARE(m.starCounts(), (QVariantList{2, 0, 0, 2, 1, 0}));
    }

    void leavingTheFilterSelectsTheNeighbourNotTheLast() {
        Session s = fivePhotos();
        for (int i = 1; i <= 5; ++i) s.setRating(QString("DSC%1.JPG").arg(i), 1);
        PhotoModel m;
        m.setSession(&s, "/f");
        m.setFilter(PhotoModel::Stars1);
        QSignalSpy next(&m, &PhotoModel::currentSuggested);
        m.rate(1, 2);  // DSC2 pasa a ★2 y sale de ★1
        QCOMPARE(m.rowCount(), 4);
        QCOMPARE(next.count(), 1);
        QCOMPARE(next.first().at(0).toInt(), 1);  // la vecina: DSC3 ocupa su sitio
        QCOMPARE(m.fileAt(1), QString("DSC3.JPG"));
        m.rate(3, 2);  // la última que queda (DSC5): la vecina es la anterior
        QCOMPARE(next.last().at(0).toInt(), 2);
    }

    void sessionModuleShowsEverythingWithoutFilter() {
        Session s = fivePhotos();
        s.setPicked("DSC2.JPG", true);
        PhotoModel m;
        m.setSession(&s, "/f");
        m.setFilter(PhotoModel::Picked);
        QCOMPARE(m.rowCount(), 1);
        m.setSelectionModule(false);  // «Sesión»: lista completa
        QCOMPARE(m.rowCount(), 5);
        QCOMPARE(m.filter(), int(PhotoModel::Picked));  // el filtro se recuerda
        m.setSelectionModule(true);
        QCOMPARE(m.rowCount(), 1);
    }

    void noticesSayWhatWasDoneAndTheTotal() {
        Session s = fivePhotos();
        s.setRating("DSC1.JPG", 3);
        s.setRating("DSC2.JPG", 2);
        PhotoModel m;
        m.setSession(&s, "/f");
        QSignalSpy notice(&m, &PhotoModel::notice);
        m.rate(2, 3);
        QCOMPARE(notice.last().at(0).toString(), QString("2 fotos valoradas con 3 estrellas"));
        m.rate(3, 1);
        QCOMPARE(notice.last().at(0).toString(), QString("1 foto valorada con 1 estrella"));
        m.rate(1, 2);  // la misma estrella la quita
        QCOMPARE(notice.last().at(0).toString(),
                 QString("Valoración quitada · 0 fotos valoradas con 2 estrellas"));
        m.togglePicked(0);
        QCOMPARE(notice.last().at(0).toString(), QString("1 foto elegida"));
        m.togglePicked(0);
        QCOMPARE(notice.last().at(0).toString(), QString("Elegida quitada · 0 fotos elegidas"));

        m.selectRange(0, 4);
        m.rateSelected(1);
        QCOMPARE(notice.last().at(0).toString(),
                 QString("5 fotos valoradas con 1 estrella · 5 en total"));
        m.clearSelection();
        m.selectRange(0, 1);
        m.pickSelected(true);
        QCOMPARE(notice.last().at(0).toString(), QString("2 fotos elegidas · 2 en total"));
    }

    void undoRestoresStarsAndPicksButNotDeletions() {
        Session s = fivePhotos();
        PhotoModel m;
        m.setSession(&s, "/f");
        QVERIFY(!m.canUndo());
        m.rate(0, 3);
        m.togglePicked(1);
        m.selectRange(2, 4);
        m.rateSelected(5);
        QVERIFY(m.canUndo());

        QSignalSpy edited(&m, &PhotoModel::edited);
        m.undo();  // las tres ★5 a la vez
        QCOMPARE(s.photo("DSC3.JPG")->rating, 0);
        QCOMPARE(s.photo("DSC5.JPG")->rating, 0);
        QCOMPARE(edited.count(), 1);
        m.undo();
        QVERIFY(!s.photo("DSC2.JPG")->picked);
        m.undo();
        QCOMPARE(s.photo("DSC1.JPG")->rating, 0);
        QVERIFY(!m.canUndo());

        // Una foto borrada no vuelve con deshacer, y el resto sí se deshace.
        m.rate(0, 2);
        m.rate(1, 4);
        m.removeFile("DSC2.JPG");
        m.undo();  // el ★4 de la borrada se descarta: deshace el ★2 de DSC1
        QCOMPARE(s.photo("DSC1.JPG")->rating, 0);
        QVERIFY(!s.photo("DSC2.JPG"));
    }

    void undoKeepsAtMostFiftySteps() {
        Session s = fivePhotos();
        PhotoModel m;
        m.setSession(&s, "/f");
        for (int i = 0; i < 60; ++i) m.togglePicked(0);
        int steps = 0;
        while (m.canUndo()) {
            m.undo();
            ++steps;
        }
        QCOMPARE(steps, 50);
        // Cambiar de sesión vacía el historial.
        m.rate(0, 1);
        m.setSession(&s, "/f");
        QVERIFY(!m.canUndo());
    }

    void compareActsByFileEvenOutsideTheFilter() {
        Session s = fivePhotos();
        s.setRating("DSC1.JPG", 1);
        s.setRating("DSC2.JPG", 1);
        PhotoModel m;
        m.setSession(&s, "/f");
        m.setFilter(PhotoModel::Stars1);
        m.rateFile("DSC1.JPG", 3);  // sale del filtro ★1
        QCOMPARE(m.rowCount(), 1);
        QCOMPARE(m.infoOf("DSC1.JPG").value("rating").toInt(), 3);
        m.rateFile("DSC1.JPG", 1);  // vuelve
        QCOMPARE(m.rowCount(), 2);
        m.togglePickedFile("DSC1.JPG");
        QVERIFY(m.infoOf("DSC1.JPG").value("picked").toBool());
        QVERIFY(m.infoOf("DSC1.JPG").value("source").toString().startsWith("image://photo/"));
        QCOMPARE(m.infoOf("DSC1.JPG").value("number").toInt(), 1);
        QVERIFY(m.infoOf("no-existe.JPG").isEmpty());
        m.undo();
        QVERIFY(!s.photo("DSC1.JPG")->picked);
    }

    void emptyModelIsSafe() {
        PhotoModel m;
        QCOMPARE(m.rowCount(), 0);
        QCOMPARE(m.total(), 0);
        QVERIFY(m.pathAt(0).isEmpty());
        QVERIFY(m.sourceAt(0).isEmpty());
        m.togglePicked(0);
        m.setRating(0, 3);
        m.photoAppended();
    }

    void sourceRoundTripsAnyPath() {
        const QString path = QString::fromUtf8(
            "/Users/a b/Fotos con REA/2026-11-27 Boda Lucía & Pablo #1/photos/DSC%20.JPG");
        const QString source = PhotoModel::sourceFor(path);
        QVERIFY(!source.contains(' '));
        QCOMPARE(PhotoImageProvider::pathFromId(source.mid(QString("image://photo/").size())),
                 path);
        QVERIFY(PhotoImageProvider::pathFromId("@@no-es-base64@@").isEmpty());
        // Con radio de esquinas: la ruta no cambia y el radio se lee.
        const QString id = source.mid(QString("image://photo/").size()) + "?r=12";
        QCOMPARE(PhotoImageProvider::pathFromId(id), path);
        QCOMPARE(PhotoImageProvider::radiusFromId(id), 12);
        QCOMPARE(PhotoImageProvider::radiusFromId("abc"), 0);
        QVERIFY(!PhotoImageProvider::coversFromId(id));
        QVERIFY(PhotoImageProvider::coversFromId(source.mid(QString("image://photo/").size()) +
                                                 "?cover"));
        QImage square(40, 40, QImage::Format_RGB32);
        square.fill(Qt::red);
        const QImage round = PhotoImageProvider::rounded(square, 10);
        QCOMPARE(qAlpha(round.pixel(0, 0)), 0);      // esquina transparente
        QCOMPARE(qAlpha(round.pixel(20, 20)), 255);  // centro intacto
    }
};

QTEST_GUILESS_MAIN(TstPhotoModel)
#include "tst_photo_model.moc"

#pragma once

#include <QAbstractListModel>
#include <QSet>
#include <QStringList>
#include <QVector>
#include <functional>

#include "core/session/Session.h"

namespace tetherstudio {

/// Fotos de la sesión abierta, filtradas, para la galería y el visor.
/// No posee la sesión: AppController la mantiene viva mientras está abierta.
/// Los cambios (selección, estrellas) pasan por aquí y emiten `edited()` para
/// que se guarde session.json.
class PhotoModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ rowCount NOTIFY countsChanged)
    Q_PROPERTY(int total READ total NOTIFY countsChanged)
    Q_PROPERTY(int pickedCount READ pickedCount NOTIFY countsChanged)
    Q_PROPERTY(int ratedCount READ ratedCount NOTIFY countsChanged)
    Q_PROPERTY(int filter READ filter WRITE setFilter NOTIFY filterChanged)
    /// [sin estrellas, ★1 … ★5]: el número de cada opción del filtro.
    /// Prefijos de archivo de la sesión («AAA», «DSC»…): uno por cámara.
    Q_PROPERTY(QStringList cameraPrefixes READ cameraPrefixes NOTIFY countsChanged)
    /// Prefijo que se muestra; vacío = todas las cámaras.
    Q_PROPERTY(QString cameraFilter READ cameraFilter WRITE setCameraFilter NOTIFY filterChanged)
    Q_PROPERTY(QVariantList starCounts READ starCounts NOTIFY countsChanged)
    /// Módulo «Selección» (true) o «Sesión» (false). En «Sesión» la lista no se
    /// filtra, aunque el filtro elegido se recuerda para volver.
    Q_PROPERTY(
        bool selectionModule READ selectionModule WRITE setSelectionModule NOTIFY filterChanged)
    // Selección múltiple (CAP-30–36): temporal, nunca se guarda.
    Q_PROPERTY(int selectedCount READ selectedCount NOTIFY selectionChanged)
    /// Estrellas comunes de las seleccionadas, o -1 si difieren.
    Q_PROPERTY(int selectedRating READ selectedRating NOTIFY selectionChanged)
    Q_PROPERTY(bool selectedAllPicked READ selectedAllPicked NOTIFY selectionChanged)
    /// Hay estrellas o elegidas que deshacer (Ctrl+Z).
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY countsChanged)

public:
    enum Role {
        FileRole = Qt::UserRole + 1,
        PathRole,
        SourceRole,  ///< URL del proveedor de imágenes
        NumberRole,  ///< número del final del nombre (DSC00042 → 42) o, si no hay, la posición
        TimeRole,    ///< «17:20»
        RatingRole,
        PickedRole,
        RenderableRole,
        SelectedRole,  ///< marcada para una acción en grupo
    };
    Q_ENUM(Role)

    /// Mismo orden que PhotoFilter, para usarlo desde QML.
    enum Filter {
        All,
        Picked,
        Rated,
        PickedAndRated,
        PickedOrRated,
        Stars1,
        Stars2,
        Stars3,
        Stars4,
        Stars5
    };
    Q_ENUM(Filter)

    explicit PhotoModel(QObject* parent = nullptr);

    /// `photosDir` sirve para construir rutas absolutas. Con nullptr, vacía.
    /// `folder`: la carpeta de la sesión, donde las versiones antiguas dejan las fotos.
    void setSession(Session* session, const QString& photosDir, const QString& folder = {});
    /// Avisa de una foto ya añadida a la sesión (al final).
    void photoAppended();
    /// Las marcas cambiaron desde otro puesto: rehace las filas según el filtro.
    void marksMerged();

    int rowCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    int total() const;
    int pickedCount() const;
    int ratedCount() const;
    int filter() const { return int(filter_); }
    void setFilter(int filter);
    QVariantList starCounts() const;
    QStringList cameraPrefixes() const;
    QString cameraFilter() const { return cameraFilter_; }
    void setCameraFilter(const QString& prefix);
    /// «AAA00042.JPG» → «AAA»: lo que va antes de las cifras, sin el «_» del Adobe RGB.
    static QString prefixOf(const QString& file);
    bool selectionModule() const { return selectionModule_; }
    void setSelectionModule(bool on);

    Q_INVOKABLE void togglePicked(int row);
    Q_INVOKABLE void setRating(int row, int rating);
    /// Regla única de las estrellas (CAP-55): pulsar la que ya tiene la quita (0),
    /// otra la pone. La usan teclas, barra, panel y visor.
    Q_INVOKABLE void rate(int row, int stars);
    /// Quita de la sesión (y de la vista) la foto `file`. El archivo lo mueve
    /// AppController antes; aquí solo cambia la lista. false si no estaba.
    bool removeFile(const QString& file);
    Q_INVOKABLE QString fileAt(int row) const;
    Q_INVOKABLE QString pathAt(int row) const;
    Q_INVOKABLE QString sourceAt(int row) const;
    /// Fila del archivo con el filtro actual, o -1.
    Q_INVOKABLE int rowOf(const QString& file) const;

    // --- Selección múltiple -------------------------------------------------
    int selectedCount() const { return int(selected_.size()); }
    int selectedRating() const;
    bool selectedAllPicked() const;
    Q_INVOKABLE bool isSelected(int row) const;
    Q_INVOKABLE void toggleSelected(int row);
    /// Añade el rango entre `from` y `to` (inclusive), en cualquier orden.
    Q_INVOKABLE void selectRange(int from, int to);
    Q_INVOKABLE void selectAll();
    Q_INVOKABLE void clearSelection();
    /// Elegir o quitar la elegida a todas las seleccionadas.
    Q_INVOKABLE void pickSelected(bool picked);
    /// Misma regla que una foto: si todas tienen ya `stars`, se les quita.
    Q_INVOKABLE void rateSelected(int stars);
    /// Seleccionadas en orden de llegada (solo visibles).
    Q_INVOKABLE QStringList selectedFiles() const;

    // --- Por nombre de archivo (comparar): vale aunque el filtro la oculte ---
    /// {source, rating, picked, number}; vacío si no está en la sesión.
    Q_INVOKABLE QVariantMap infoOf(const QString& file) const;
    /// Misma regla que `rate`: la misma estrella la quita.
    Q_INVOKABLE void rateFile(const QString& file, int stars);
    Q_INVOKABLE void togglePickedFile(const QString& file);

    /// Texto del aviso al elegir cuando la sesión tiene paquete; vacío = el de siempre.
    void setPickNotice(std::function<QString(bool picked, int changed)> hook) {
        pickNotice_ = std::move(hook);
    }

    // --- Deshacer -----------------------------------------------------------
    /// Hasta 50 pasos de estrellas y elegidas. Borrar una foto no se deshace.
    static constexpr int kUndoSteps = 50;
    bool canUndo() const { return !undo_.isEmpty(); }
    Q_INVOKABLE void undo();

    /// «DSC00042.JPG» → 42; sin dígitos, `fallback`.
    static int numberFromName(const QString& file, int fallback);

    /// URL «image://photo/…» de una ruta, con la ruta en base64 para que los
    /// espacios y los caracteres raros no dependan de cómo QML codifica la URL.
    static QString sourceFor(const QString& path);

signals:
    void countsChanged();
    void filterChanged();
    /// Hubo un cambio que hay que guardar.
    void edited();
    void selectionChanged();
    /// Aviso breve tras valorar o elegir: lo hecho y el total de esa categoría.
    void notice(const QString& text);
    /// La foto actual salió del filtro: conviene pasar a esta fila (la vecina).
    void currentSuggested(int row);

private:
    void rebuild();
    const Photo* photoAt(int row) const;
    void afterEdit(int row);
    void afterBulkEdit();
    void pruneSelection();
    PhotoFilter effectiveFilter() const;
    /// Cumple el filtro de marcas y el de cámara.
    bool shows(const Photo& photo) const;
    /// Guarda cómo estaban `files` antes de un cambio, como un paso de deshacer.
    void remember(const QStringList& files);
    void reconcile();
    void noticeRating(int stars, int changed, bool removed, int previous);
    void noticePick(bool picked, int changed);

    Session* session_ = nullptr;
    QString photosDir_;
    QString folder_;
    QString pathOf(const QString& file) const;
    PhotoFilter filter_ = PhotoFilter::All;
    QString cameraFilter_;
    bool selectionModule_ = true;
    QVector<qsizetype> rows_;  ///< índices en session_->photos()
    QSet<QString> selected_;
    struct Mark {
        QString file;
        int rating = 0;
        bool picked = false;
    };
    QVector<QVector<Mark>> undo_;
    std::function<QString(bool, int)> pickNotice_;  ///< el último paso al final
};

}  // namespace tetherstudio

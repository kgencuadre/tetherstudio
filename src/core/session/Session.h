#pragma once

#include <QDateTime>
#include <QHash>
#include <QString>
#include <QVector>
#include <optional>

#include "core/business/Pricing.h"
#include "core/session/NumberingGap.h"

namespace tetherstudio {

/// Una foto de la sesión. `file` es solo el nombre, relativo a la carpeta de fotos.
struct Photo {
    QString file;
    QDateTime arrivedAt;
    int rating = 0;  ///< 0 = sin valorar, 1–5 estrellas
    bool picked = false;
    bool renderable = true;  ///< false: el archivo llegó pero no se puede mostrar
    QString camera{};        ///< cámara que la sacó; vacío si no se sabe
};

/// PickedOrRated: lo que el cliente marcó de alguna forma (para exportar «ambas»).
/// Los filtros de estrellas piden el número exacto (★3 = tres, no «tres o más»).
enum class PhotoFilter {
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

/// Dónde y con qué perfil se creó la sesión. Vacío en las sesiones viejas y en
/// las de la versión anterior de Windows.
struct SessionOrigin {
    QString profileId;
    QString stationId;    ///< id del equipo (el de sync.json)
    QString stationName;  ///< para mostrar («Puesto 1»)
};

/// Estado de una sesión: fotos en orden de llegada, selección y valoraciones.
/// Es un valor sin dependencias de disco; SessionStore lo persiste.
class Session {
public:
    static constexpr int kMaxRating = 5;

    QString id;
    QString name;
    QDateTime createdAt;
    /// Paquete acordado (copia), anticipo, tipo y maquillaje; sin paquete, vacío.
    std::optional<business::Deal> deal;
    SessionOrigin origin;
    /// Fotos que la cámara numeró y no llegaron (quedaron en la tarjeta).
    QVector<MissingPhotos> missing;

    /// Añade una foto al final. Devuelve false si el nombre está vacío o ya existe.
    bool addPhoto(const QString& file, const QDateTime& arrivedAt);
    bool removePhoto(const QString& file);

    bool setRating(const QString& file, int rating);
    bool setPicked(const QString& file, bool picked);
    bool togglePicked(const QString& file);
    bool setRenderable(const QString& file, bool renderable);
    /// Guarda el nombre limpio (sin caracteres de control, 80 como mucho).
    bool setCamera(const QString& file, const QString& cameraName);

    const QVector<Photo>& photos() const { return photos_; }
    const Photo* photo(const QString& file) const;
    QVector<Photo> filtered(PhotoFilter filter) const;

    int pickedCount() const;
    int ratedCount() const;
    /// Fotos con exactamente `stars` estrellas (0 = sin valorar).
    int countWithRating(int stars) const;

    static bool matches(const Photo& photo, PhotoFilter filter);
    /// «DSC00042.JPG» → 42 (las copias «DSC0042-2» también dan 42); sin cifras, `fallback`.
    static int numberFromName(const QString& file, int fallback);

private:
    Photo* find(const QString& file);
    void reindex();

    QVector<Photo> photos_;
    QHash<QString, qsizetype> index_;
};

}  // namespace tetherstudio

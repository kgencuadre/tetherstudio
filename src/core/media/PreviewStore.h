#pragma once

#include <QByteArray>
#include <QString>

#include "core/util/Result.h"

namespace tetherstudio::PreviewStore {

/// Calidad JPEG de las vistas previas que se mandan al móvil.
inline constexpr int kQuality = 85;

/// Vista previa ya codificada y si salió de la caché del disco.
struct Preview {
    QByteArray jpeg;
    bool fromCache = false;
};

/// Solo dos tamaños de lado largo: 1024 y 2048.
bool isAllowedSize(int size);
/// Un photoId se usa en el nombre del archivo: solo letras, cifras y guiones.
bool isSafePhotoId(const QString& photoId);
/// `<sesión>/.tetherstudio/previews/<photoId>-<size>.jpg`.
QString pathFor(const QString& sessionFolder, const QString& photoId, int size);

/// JPEG con el lado largo `size` (sin ampliar), girado según la orientación EXIF;
/// de un RAW sale de su JPEG incrustado. Se guarda en la sesión y se reutiliza
/// mientras la foto no cambie. Bloquea: llamarla fuera del hilo de la interfaz.
Result<Preview> get(const QString& sessionFolder, const QString& photoPath,
                    const QString& photoId, int size);

}  // namespace tetherstudio::PreviewStore

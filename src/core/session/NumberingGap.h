#pragma once

#include <QString>
#include <optional>

namespace tetherstudio {

/// Fotos que la cámara numeró pero no llegaron: tras un corte quedan en la
/// tarjeta y en «PC Remote» no se pueden traer (P053, hallazgo 3).
struct MissingPhotos {
    QString camera;  ///< nombre de la cámara; vacío si no se sabe
    QString first;   ///< «DSC09872», sin extensión
    QString last;    ///< «DSC09884»
    int count = 0;
};

/// Salto en la numeración entre la foto anterior de la cámara y la que acaba de
/// llegar. Sin salto, con otro prefijo u otro ancho, con la numeración vuelta a
/// empezar o con copias renombradas («-2»), no hay nada que avisar.
std::optional<MissingPhotos> findNumberingGap(const QString& previous, const QString& next);

/// «DSC09871.JPG» sí; «DSC09871-2.JPG» (copia renombrada) o «retrato.JPG», no.
bool hasCameraNumber(const QString& file);

/// «Faltan 13 fotos de Sony a7C (DSC09872–DSC09884): quedaron en la tarjeta de la cámara».
QString describeMissing(const MissingPhotos& missing);

}  // namespace tetherstudio

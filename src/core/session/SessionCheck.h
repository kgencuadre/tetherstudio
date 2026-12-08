#pragma once

#include <QStringList>
#include <QVector>

#include "core/session/SessionStore.h"

namespace tetherstudio {

/// Resultado de comparar session.json con la carpeta photos/.
struct CheckReport {
    QStringList missing;              ///< en el manifiesto pero sin archivo
    QStringList orphans;              ///< archivo de imagen que el manifiesto no tiene
    QStringList partials;             ///< restos `.part` de una escritura cortada
    QVector<QStringList> duplicates;  ///< grupos de archivos con el mismo contenido

    bool ok() const {
        return missing.isEmpty() && orphans.isEmpty() && partials.isEmpty() && duplicates.isEmpty();
    }
    QString summary() const;
};

namespace SessionCheck {

/// Revisa una sesión sin cambiar nada. Buscar repetidas lee los archivos que
/// coinciden en tamaño: al abrir una sesión se omite (`findDuplicates = false`).
CheckReport run(const OpenedSession& opened, bool findDuplicates = true);

/// Añade al manifiesto (en memoria) las fotos huérfanas, por fecha del archivo.
/// Pasa si la app se cerró entre escribir la foto y anotarla. Devuelve cuántas.
int adoptOrphans(OpenedSession& opened, const CheckReport& report);

}  // namespace SessionCheck

}  // namespace tetherstudio

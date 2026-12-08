#pragma once

#include <QByteArray>
#include <QString>

#include "core/util/Result.h"

namespace tetherstudio::AtomicFile {

/// Escribe `data` en `path` de forma atómica (temporal + rename). Un corte a
/// mitad de escritura nunca deja el archivo final a medias.
Status write(const QString& path, const QByteArray& data);

/// `dir/name` si no existe; si no, `dir/stem-2.ext`, `dir/stem-3.ext`…
QString uniquePath(const QString& dir, const QString& name);

/// Escribe un archivo nuevo sin pisar ninguno existente: `.part` y luego rename.
/// Devuelve la ruta final.
Result<QString> writeNew(const QString& dir, const QString& name, const QByteArray& data);

/// Busca en `dir/name`, `dir/stem-2.ext`… un archivo con exactamente `data`.
/// Devuelve su ruta o vacío. Sirve para no guardar dos veces la misma foto
/// cuando la cámara la entrega de nuevo.
QString findIdentical(const QString& dir, const QString& name, const QByteArray& data);

}  // namespace tetherstudio::AtomicFile

#pragma once

#include <QString>

#include "core/util/Result.h"

namespace tetherstudio::FolderAccess {

/// Crea la carpeta si falta y prueba a escribir y borrar un archivo dentro.
/// Sirve para saber antes de la sesión si las fotos se podrán guardar: en Windows,
/// «Acceso controlado a carpetas» bloquea Imágenes y Documentos y la app solo lo
/// nota al escribir.
Status checkWritable(const QString& folder);

/// Qué hacer cuando la carpeta está bloqueada, listo para mostrar.
QString blockedHint();

}  // namespace tetherstudio::FolderAccess

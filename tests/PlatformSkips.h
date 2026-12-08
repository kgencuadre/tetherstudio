#pragma once

#include <QtTest>

// Pruebas que dependen de permisos de Unix. En Windows, QFile::setPermissions solo
// pone o quita el atributo «solo lectura»: no impide escribir en una carpeta ni leer
// un archivo. Esas pruebas se cubren en macOS y Linux.
#if defined(Q_OS_WIN)
#define TETHERSTUDIO_SKIP_WITHOUT_UNIX_PERMISSIONS() \
    QSKIP("Windows no puede quitar permisos con QFile::setPermissions")
#define TETHERSTUDIO_SKIP_WITHOUT_SHELL() \
    QSKIP("La herramienta falsa de esta prueba es un script de sh")
#else
#define TETHERSTUDIO_SKIP_WITHOUT_UNIX_PERMISSIONS() \
    do {                                             \
    } while (false)
#define TETHERSTUDIO_SKIP_WITHOUT_SHELL() \
    do {                                  \
    } while (false)
#endif

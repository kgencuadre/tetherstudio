# Compilación cruzada para Windows (x86_64, UCRT) desde macOS o Linux.
#
# Necesita:
#   - MinGW-w64 con UCRT (Homebrew: `brew install mingw-w64`).
#   - Los paquetes de MSYS2 UCRT64 abiertos en TETHERSTUDIO_WIN_SYSROOT (la carpeta
#     que contiene `ucrt64/`). Ver packaging/windows/cross-zip.sh.
#   - Qt del equipo con la misma versión mayor y menor que la de MSYS2, para moc,
#     rcc y las herramientas de QML (QT_HOST_PATH).
set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR x86_64)

if(NOT DEFINED ENV{TETHERSTUDIO_WIN_SYSROOT})
    message(FATAL_ERROR "Define TETHERSTUDIO_WIN_SYSROOT (carpeta con ucrt64/ de MSYS2)")
endif()
set(TETHERSTUDIO_WIN_PREFIX "$ENV{TETHERSTUDIO_WIN_SYSROOT}/ucrt64")

set(_mingw "$ENV{TETHERSTUDIO_MINGW_BIN}")
if(_mingw)
    set(_mingw "${_mingw}/")
endif()
set(CMAKE_C_COMPILER "${_mingw}x86_64-w64-mingw32-gcc")
set(CMAKE_CXX_COMPILER "${_mingw}x86_64-w64-mingw32-g++")
set(CMAKE_RC_COMPILER "${_mingw}x86_64-w64-mingw32-windres")

set(CMAKE_FIND_ROOT_PATH "${TETHERSTUDIO_WIN_PREFIX}")
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
set(CMAKE_PREFIX_PATH "${TETHERSTUDIO_WIN_PREFIX}")

# pkg-config del equipo, leyendo los .pc de MSYS2 (prefix=/ucrt64 → sysroot/ucrt64).
set(ENV{PKG_CONFIG_LIBDIR} "${TETHERSTUDIO_WIN_PREFIX}/lib/pkgconfig")
set(ENV{PKG_CONFIG_SYSROOT_DIR} "$ENV{TETHERSTUDIO_WIN_SYSROOT}")
set(ENV{PKG_CONFIG_PATH} "")

# Herramientas de Qt que corren en este equipo. El Qt de MSYS2 es nativo de Windows:
# sus moc, rcc y qmlcachegen son .exe. Se usan los del equipo, de la misma versión
# mayor y menor (el último número puede cambiar: QT_NO_PACKAGE_VERSION_CHECK).
if(NOT DEFINED QT_HOST_PATH)
    set(QT_HOST_PATH "$ENV{TETHERSTUDIO_QT_HOST}" CACHE PATH "Qt del equipo para moc, rcc y QML")
endif()
if(NOT QT_HOST_PATH)
    message(FATAL_ERROR "Define TETHERSTUDIO_QT_HOST (Qt del equipo, p. ej. /opt/homebrew/opt/qt)")
endif()
set(QT_NO_PACKAGE_VERSION_CHECK TRUE)
foreach(_tools CoreTools GuiTools WidgetsTools DBusTools QmlTools QuickTools)
    set(Qt6${_tools}_DIR "${QT_HOST_PATH}/lib/cmake/Qt6${_tools}" CACHE PATH "" FORCE)
endforeach()

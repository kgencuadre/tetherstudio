# Núcleo sin interfaz gráfica: todo lo que se prueba con ctest.
file(GLOB_RECURSE TETHERSTUDIO_CORE_SOURCES CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/*.cpp ${CMAKE_CURRENT_SOURCE_DIR}/*.h)
add_library(tetherstudio_core STATIC ${TETHERSTUDIO_CORE_SOURCES})
target_include_directories(tetherstudio_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(tetherstudio_core
    PUBLIC Qt6::Core Qt6::Gui Qt6::Concurrent Qt6::Network
    PRIVATE Qt6::HttpServer PkgConfig::GPHOTO2 PkgConfig::LIBEXIF qrcodegen)
# Windows: SetupAPI para ver qué controlador usa una cámara USB (UsbDriverCheck).
if(WIN32)
    target_link_libraries(tetherstudio_core PRIVATE setupapi)
endif()
tetherstudio_warnings(tetherstudio_core)

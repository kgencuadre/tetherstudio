# qrcodegen 1.8.0 (Nayuki, MIT), copiada tal cual: solo biblioteca estándar.
# Sin las advertencias estrictas del proyecto: no es código nuestro.
add_library(qrcodegen STATIC qrcodegen.cpp qrcodegen.hpp)
target_include_directories(qrcodegen SYSTEM PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
set_target_properties(qrcodegen PROPERTIES POSITION_INDEPENDENT_CODE ON)

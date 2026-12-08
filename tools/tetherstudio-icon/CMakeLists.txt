add_executable(tetherstudio-icon main.cpp)
target_link_libraries(tetherstudio-icon PRIVATE Qt6::Gui)
set_target_properties(tetherstudio-icon PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")

add_executable(tetherstudio-demo main.cpp)
target_link_libraries(tetherstudio-demo PRIVATE tetherstudio_core)
tetherstudio_warnings(tetherstudio-demo)
set_target_properties(tetherstudio-demo PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")

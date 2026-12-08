add_executable(tama_hid tama_hid.cpp)
target_link_libraries(tama_hid PRIVATE app_components)
target_compile_definitions(tama_hid PRIVATE TAMA_HID_DEFAULT_CONFIG="${CMAKE_SOURCE_DIR}/config/tama_hid.conf")
set_target_properties(tama_hid PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

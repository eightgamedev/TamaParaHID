add_library(app_components STATIC
    hello/hello.cpp
    tama_hid/tama_sha256.cpp
    tama_hid/tama_pdlo.cpp
    tama_hid/tama_serial.cpp
    tama_hid/tama_loader.cpp
    tama_hid/tama_protocol.cpp
    tama_hid/tama_keymap.cpp
    tama_hid/tama_uinput.cpp
)
target_include_directories(app_components PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/hello"
    "${CMAKE_CURRENT_SOURCE_DIR}/tama_hid"
    "${CMAKE_SOURCE_DIR}/firmware"
)

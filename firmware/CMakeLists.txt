add_custom_target(tama_hid_firmware
    COMMAND "${CMAKE_CURRENT_SOURCE_DIR}/build.sh" "${CMAKE_BINARY_DIR}/firmware/tama_hid.bin"
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
    COMMENT "Building the Tamagotchi HID firmware"
    VERBATIM
)

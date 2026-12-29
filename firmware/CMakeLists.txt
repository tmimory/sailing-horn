cmake_minimum_required(VERSION 3.13)

# Pico 2 (RP2350). Must be set before pico_sdk_import.cmake.
set(PICO_BOARD pico2 CACHE STRING "Board type")
set(PICO_PLATFORM rp2350 CACHE STRING "Platform")

include(pico_sdk_import.cmake)

project(sailing_horn C CXX ASM)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

pico_sdk_init()

add_executable(sailing_horn
    src/main.c
    src/buttons.c
    src/config.c
    src/config_store.c
    src/crc32.c
    src/horn.c
    src/leds.c
    src/protocol.c
    src/sequence.c
)

target_include_directories(sailing_horn PRIVATE src)

target_link_libraries(sailing_horn
    pico_stdlib
    pico_unique_id
    pico_flash          # flash_safe_execute
    hardware_flash
    hardware_sync
)

target_compile_options(sailing_horn PRIVATE -Wall -Wextra)

# The configuration app talks over USB CDC. UART stdio is left off so the
# protocol has the port to itself.
pico_enable_stdio_usb(sailing_horn 1)
pico_enable_stdio_uart(sailing_horn 0)

# How the app picks this device out of the user's serial ports.
target_compile_definitions(sailing_horn PRIVATE
    USBD_MANUFACTURER="sailing-horn"
    USBD_PRODUCT="Sailing Horn Controller"
)

# .uf2 alongside the .elf, for dragging onto the BOOTSEL volume.
pico_add_extra_outputs(sailing_horn)

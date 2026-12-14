# Controller bridge firmware for the original ESP32 (BR/EDR + LE): Bluepad32 on the chip's radio, the bridge's binary
# frames (../firmware/protocol.h) on UART0, which the board's USB-to-serial chip carries to the PC.
# See ../README.md, "ESP32 firmware".
#
#   IDF_PATH        ESP-IDF 5.5 (export.bat / export.ps1 sets it)
#   BLUEPAD32_ROOT  a Bluepad32 checkout with external/btstack populated and Bluepad32's BTstack patch applied
cmake_minimum_required(VERSION 3.16)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

if(NOT DEFINED BLUEPAD32_ROOT)
    set(BLUEPAD32_ROOT $ENV{BLUEPAD32_ROOT})
endif()
file(TO_CMAKE_PATH "${BLUEPAD32_ROOT}" BLUEPAD32_ROOT) # Windows backslashes break BTstack's cmake
if(NOT EXISTS "${BLUEPAD32_ROOT}/src/components/bluepad32")
    message(FATAL_ERROR "Set BLUEPAD32_ROOT to a Bluepad32 checkout")
endif()
set(ENV{BTSTACK_ROOT} ${BLUEPAD32_ROOT}/external/btstack)
set(EXTRA_COMPONENT_DIRS ${BLUEPAD32_ROOT}/src/components)

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
include($ENV{BTSTACK_ROOT}/port/esp32/components/btstack/cmake/BTstack_project.cmake)

project(controller_bridge_esp32)

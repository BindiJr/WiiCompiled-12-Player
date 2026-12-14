# bridge_app.c and protocol.c are shared with the Pico firmware; port_esp32.c and main.c are this board's.
idf_component_register(
    SRCS "main.c" "port_esp32.c" "../../firmware/bridge_app.c" "../../firmware/protocol.c"
    INCLUDE_DIRS "." "../../firmware"
    REQUIRES "bluepad32" "btstack" "esp_driver_uart" "esp_driver_gpio" "esp_timer" "efuse")
# Debug build (-D BRIDGE_DEBUG=1 with sdkconfig.debug): the console may share UART0 with the frames.
if(BRIDGE_DEBUG)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE BRIDGE_DEBUG_CONSOLE_ON_UART0)
endif()

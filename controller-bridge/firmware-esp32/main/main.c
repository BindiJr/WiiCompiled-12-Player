// Controller bridge firmware for the original ESP32: Bluepad32 controllers in, bridge frames out on UART0, which
// the board's USB-to-serial chip (CP2102 / CH340) carries to the PC as a COM port.
//
// Two contexts, as on the Pico (../../firmware/main.c):
//   - the BTstack context: app_main's task after btstack_run_loop_execute(); every Bluepad32 callback, the timers
//     and every call into Bluepad32 / BTstack. bridge_app.c runs there and queues frames.
//   - the UART task (core 1): drains that queue into UART0, reads host frames and hands commands to BTstack.
//
// Unlike the Pico's USB CDC, a USB-to-serial chip does not tell the board when a program opens the port (its DTR
// and RTS lines drive the board's reset and boot pins instead). So frames always flow; a host that opens the port
// sends HELLO_REQUEST (0x85) and gets HELLO and a PAD_UP for every connected pad, the same as a Pico sends when
// DTR rises.
#include <btstack_port_esp32.h>
#include <btstack_run_loop.h>
#include <driver/uart.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <uni.h>

#include "bridge_app.h"
#include "sdkconfig.h"

#ifndef CONFIG_BLUEPAD32_PLATFORM_CUSTOM
#error "Must use BLUEPAD32_PLATFORM_CUSTOM"
#endif
#if CONFIG_ESP_CONSOLE_UART_NUM == 0 && !defined(BRIDGE_DEBUG_CONSOLE_ON_UART0)
#error "UART0 carries bridge frames: the console must be on UART1 (sdkconfig.defaults)"
#endif

void bridge_port_esp32_init(void);

// 921600 baud is 92 KB/s; four pads of 28-byte PAD_STATE frames at 250 reports/s each are 28 KB/s.
#define BRIDGE_UART UART_NUM_0
#define BRIDGE_BAUD 921600
#define BRIDGE_UART_TX_BUFFER 8192
#define BRIDGE_UART_RX_BUFFER 1024

static void uart_task(void* arg) {
    (void)arg;
    uint8_t out[256];
    uint8_t in[64];
    for (;;) {
        size_t n;
        while ((n = bridge_app_take_output(out, sizeof(out))) != 0) {
            // Blocks only while the 8 KB driver buffer is full (the line runs at its fixed rate, read or not).
            uart_write_bytes(BRIDGE_UART, out, n);
        }
        // Up to 1 ms waiting for host bytes is this loop's period.
        const int got = uart_read_bytes(BRIDGE_UART, in, sizeof(in), 1);
        if (got > 0) {
            bridge_app_host_bytes(in, (size_t)got);
        }
        bridge_app_poll();
    }
}

int app_main(void) {
    const uart_config_t config = {
        .baud_rate = BRIDGE_BAUD,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT,
    };
    ESP_ERROR_CHECK(uart_driver_install(BRIDGE_UART, BRIDGE_UART_RX_BUFFER, BRIDGE_UART_TX_BUFFER, 0, NULL, 0));
    ESP_ERROR_CHECK(uart_param_config(BRIDGE_UART, &config));
    // GPIO1 / GPIO3 are UART0's usual pins (wired to the USB-to-serial chip); with the console moved to UART1 the
    // startup code no longer routes them, so route them here.
    ESP_ERROR_CHECK(uart_set_pin(BRIDGE_UART, 1, 3, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE));
    bridge_port_esp32_init();

    // BTstack on the ESP32's VHCI controller; the radio's tasks are on core 0, the UART task on core 1.
    btstack_init();
    bridge_app_init();
    uni_platform_set_custom(bridge_app_platform());
    uni_init(0, NULL);
    xTaskCreatePinnedToCore(uart_task, "bridge_uart", 4096, NULL, 5, NULL, 1);

    // The BTstack context; does not return.
    btstack_run_loop_execute();
    return 0;
}

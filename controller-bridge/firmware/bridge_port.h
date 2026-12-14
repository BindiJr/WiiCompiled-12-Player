#pragma once

// What bridge_app.c needs from the board. One implementation per board: port_pico.c (Pico 2 W),
// ../firmware-esp32/main/port_esp32.c (original ESP32).

#include <stdbool.h>
#include <stdint.h>

// Monotonic time since boot (wraps).
uint32_t bridge_port_time_us(void);
uint32_t bridge_port_time_ms(void);
// The module ID sent in HELLO: 8 bytes that stay the same for this board.
void bridge_port_unique_id(uint8_t id[8]);
// The board's status LED: on while any pad is connected. Called in the BTstack context.
void bridge_port_set_led(bool on);

// bridge_port.h for the Pico 2 W.
#include "bridge_port.h"

#include <string.h>

#include <pico/cyw43_arch.h>
#include <pico/time.h>
#include <pico/unique_id.h>

uint32_t bridge_port_time_us(void) { return time_us_32(); }

uint32_t bridge_port_time_ms(void) { return to_ms_since_boot(get_absolute_time()); }

void bridge_port_unique_id(uint8_t id[8]) {
    pico_unique_board_id_t board;
    pico_get_unique_board_id(&board);
    memcpy(id, board.id, 8); // the board's 64-bit ID, first byte first
}

void bridge_port_set_led(bool on) { cyw43_arch_gpio_put(CYW43_WL_GPIO_LED_PIN, on); }

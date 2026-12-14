// bridge_port.h for the original ESP32.
#include "bridge_port.h"

#include <string.h>

#include <driver/gpio.h>
#include <esp_mac.h>
#include <esp_timer.h>

// Most ESP32 dev boards (DevKitC-style WROOM-32U/UE boards included) have a user LED on GPIO2, if any. GPIO2 is a
// boot strapping pin, but driving it after boot is harmless.
#define BRIDGE_LED_GPIO GPIO_NUM_2

uint32_t bridge_port_time_us(void) { return (uint32_t)esp_timer_get_time(); }

uint32_t bridge_port_time_ms(void) { return (uint32_t)(esp_timer_get_time() / 1000); }

void bridge_port_unique_id(uint8_t id[8]) {
    // The factory MAC (eFuse), then two zero bytes: unique per chip and stable.
    memset(id, 0, 8);
    esp_efuse_mac_get_default(id);
}

void bridge_port_set_led(bool on) { gpio_set_level(BRIDGE_LED_GPIO, on ? 1 : 0); }

void bridge_port_esp32_init(void) {
    gpio_reset_pin(BRIDGE_LED_GPIO);
    gpio_set_direction(BRIDGE_LED_GPIO, GPIO_MODE_OUTPUT);
    gpio_set_level(BRIDGE_LED_GPIO, 0);
}

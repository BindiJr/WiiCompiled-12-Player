// The bridge's Bluepad32 platform: controller events to bridge frames, host commands to Bluepad32 calls.
// Everything here runs in the BTstack context except the functions marked "main loop" (see main.c). Shared by the
// Pico 2 W and the ESP32 firmware; the board's own parts are behind bridge_port.h.
#include "bridge_app.h"

#include <string.h>

#include <btstack.h>
#include <btstack_run_loop.h>
#include <uni.h>

#include "bridge_port.h"
#include "protocol.h"
#include "sdkconfig.h"

#define MAX_PADS CONFIG_BLUEPAD32_MAX_DEVICES

// ---------------------------------------------------------------------------------------------------------------
// Frames to the host: a byte queue with one writer (BTstack context) and one reader (main loop). A frame is
// queued whole or not at all; when the host is not reading, new frames are dropped and counted.
// ---------------------------------------------------------------------------------------------------------------
#define OUT_SIZE 8192u // power of two
static uint8_t g_out[OUT_SIZE];
// Single writer, single reader, possibly on two cores (ESP32): the indices are published with release / read with
// acquire so the bytes are visible before the index that covers them.
static uint32_t g_out_head; // writer
static uint32_t g_out_tail; // reader
static uint32_t g_dropped;

static bool queue_write(void* context, const uint8_t* bytes, size_t length) {
    (void)context;
    const uint32_t head = g_out_head;
    if (length > OUT_SIZE - (head - __atomic_load_n(&g_out_tail, __ATOMIC_ACQUIRE))) {
        ++g_dropped;
        return false;
    }
    for (size_t i = 0; i < length; ++i) {
        g_out[(head + i) & (OUT_SIZE - 1u)] = bytes[i];
    }
    __atomic_store_n(&g_out_head, head + (uint32_t)length, __ATOMIC_RELEASE);
    return true;
}

static void send(uint8_t type, const uint8_t* payload, uint8_t length) {
    bridge_write_frame(queue_write, NULL, type, payload, length);
}

size_t bridge_app_take_output(uint8_t* buffer, size_t capacity) { // main loop
    const uint32_t tail = g_out_tail;
    uint32_t n = __atomic_load_n(&g_out_head, __ATOMIC_ACQUIRE) - tail;
    if (n > capacity) {
        n = (uint32_t)capacity;
    }
    for (uint32_t i = 0; i < n; ++i) {
        buffer[i] = g_out[(tail + i) & (OUT_SIZE - 1u)];
    }
    __atomic_store_n(&g_out_tail, tail + n, __ATOMIC_RELEASE);
    return n;
}

static void put16(uint8_t* p, uint16_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static void put32(uint8_t* p, uint32_t v) { put16(p, (uint16_t)v); put16(p + 2, (uint16_t)(v >> 16)); }

// ---------------------------------------------------------------------------------------------------------------
// Pads. The handle is Bluepad32's device index (0 .. MAX_PADS-1), reused after PAD_DOWN.
// ---------------------------------------------------------------------------------------------------------------
typedef struct pad {
    bool up;            // PAD_UP sent, PAD_DOWN not yet
    bool down_pending;  // disconnected; PAD_DOWN waits for the HCI disconnect reason (at most 1 s)
    uint16_t con_handle; // HCI connection, for the RSSI reads and the disconnect reason
    int8_t rssi;         // last HCI Read RSSI answer, 127 = none yet
    uint32_t down_ms;
    uint16_t sequence;  // of the next PAD_STATE
    uint16_t reports;   // PAD_STATE frames since the last LINK_STATS
    uint32_t last_us;   // time of the last report, 0 = none yet in this interval
    uint32_t max_gap_us;
} pad_t;
static pad_t g_pads[MAX_PADS];

static void send_hello(void) {
    uint8_t p[19];
    p[0] = BRIDGE_PROTOCOL_VERSION;
    p[1] = BRIDGE_FW_MAJOR;
    p[2] = BRIDGE_FW_MINOR;
    p[3] = BRIDGE_FW_PATCH;
    bridge_port_unique_id(&p[4]);
    p[12] = MAX_PADS;
    bd_addr_t local;
    gap_local_bd_addr(local);
    memcpy(&p[13], local, 6);
    send(BRIDGE_HELLO, p, sizeof(p));
}

static void send_pad_up(int handle, uni_hid_device_t* d) {
    uint8_t p[12 + 31];
    p[0] = (uint8_t)handle;
    memcpy(&p[1], d->conn.btaddr, 6);
    put16(&p[7], uni_hid_device_get_vendor_id(d));
    put16(&p[9], uni_hid_device_get_product_id(d));
    size_t name = strnlen(d->name, sizeof(d->name));
    if (name > 31) {
        name = 31;
    }
    p[11] = (uint8_t)name;
    memcpy(&p[12], d->name, name);
    send(BRIDGE_PAD_UP, p, (uint8_t)(12 + name));
}

// PAD_DOWN: handle, reason (0 normal, 1 link loss), HCI disconnect reason (0xFF unknown). Bluepad32 reports the
// disconnect (from the L2CAP channels closing) before BTstack's HCI disconnection event, which carries the
// reason, arrives; so the frame waits for that event, or 1 s.
static void send_pad_down(int handle, uint8_t hci_reason) {
    pad_t* pad = &g_pads[handle];
    if (!pad->down_pending) {
        return;
    }
    pad->down_pending = false;
    // 0x08 connection timeout, 0x22 LMP / LL response timeout, 0x3E connection failed to be established
    const uint8_t lost = hci_reason == 0x08 || hci_reason == 0x22 || hci_reason == 0x3E;
    const uint8_t p[3] = {(uint8_t)handle, lost, hci_reason};
    send(BRIDGE_PAD_DOWN, p, sizeof(p));
}

static btstack_packet_callback_registration_t g_hci_events;

static void on_hci_event(uint8_t packet_type, uint16_t channel, uint8_t* packet, uint16_t size) {
    (void)channel;
    (void)size;
    if (packet_type != HCI_EVENT_PACKET) {
        return;
    }
    if (hci_event_packet_get_type(packet) == GAP_EVENT_RSSI_MEASUREMENT) {
        const uint16_t con = gap_event_rssi_measurement_get_con_handle(packet);
        for (int i = 0; i < MAX_PADS; ++i) {
            if (g_pads[i].up && g_pads[i].con_handle == con) {
                g_pads[i].rssi = (int8_t)gap_event_rssi_measurement_get_rssi(packet);
            }
        }
        return;
    }
    if (hci_event_packet_get_type(packet) != HCI_EVENT_DISCONNECTION_COMPLETE) {
        return;
    }
    const uint16_t con = hci_event_disconnection_complete_get_connection_handle(packet);
    for (int i = 0; i < MAX_PADS; ++i) {
        if (g_pads[i].down_pending && g_pads[i].con_handle == con) {
            send_pad_down(i, hci_event_disconnection_complete_get_reason(packet));
        }
    }
}

static void update_led(void) {
    bool any = false;
    for (int i = 0; i < MAX_PADS; ++i) {
        any = any || g_pads[i].up;
    }
    bridge_port_set_led(any);
}

// ---------------------------------------------------------------------------------------------------------------
// Commands from the host. The main loop decodes frames and queues them; the BTstack context runs them.
// ---------------------------------------------------------------------------------------------------------------
typedef struct command {
    uint8_t type; // a host frame type, or CMD_RESYNC
    uint8_t length;
    uint8_t payload[8];
} command_t;
#define CMD_RESYNC 0xFFu
#define CMD_SIZE 16u // power of two
static command_t g_cmd[CMD_SIZE];
// Single writer (main loop), single reader (BTstack context); sequentially consistent atomics because the
// "scheduled" flag and the head are a store-then-load handshake between the two sides.
static uint32_t g_cmd_head; // main loop
static uint32_t g_cmd_tail; // BTstack context
static bool g_cmd_scheduled;
static btstack_context_callback_registration_t g_cmd_callback;
static uint32_t g_pairing_until_ms; // 0 = no timed window open

static uni_hid_device_t* device_of(uint8_t handle) {
    if (handle >= MAX_PADS || !g_pads[handle].up) {
        return NULL;
    }
    return uni_hid_device_get_instance_for_idx(handle);
}

static void run_command(const command_t* c) {
    const uint8_t* p = c->payload;
    switch (c->type) {
        case CMD_RESYNC:
        case BRIDGE_HELLO_REQUEST:
            send_hello();
            for (int i = 0; i < MAX_PADS; ++i) {
                uni_hid_device_t* d = g_pads[i].up ? uni_hid_device_get_instance_for_idx(i) : NULL;
                if (d != NULL) {
                    send_pad_up(i, d);
                }
            }
            break;
        case BRIDGE_RUMBLE: { // handle, weak, strong, duration ms u16
            uni_hid_device_t* d = c->length == 5 ? device_of(p[0]) : NULL;
            if (d != NULL && d->report_parser.play_dual_rumble != NULL) {
                d->report_parser.play_dual_rumble(d, 0, (uint16_t)(p[3] | (p[4] << 8)), p[1], p[2]);
            }
            break;
        }
        case BRIDGE_PLAYER: { // handle, player hint (0 off, 1-12)
            uni_hid_device_t* d = c->length == 2 ? device_of(p[0]) : NULL;
            if (d != NULL && d->report_parser.set_player_leds != NULL) {
                // 1-4 light one LED each; above that the number in binary (four LEDs can't show 5-12 one-hot)
                const uint8_t n = p[1];
                d->report_parser.set_player_leds(d, n == 0 ? 0 : n <= 4 ? (uint8_t)(1u << (n - 1u)) : (uint8_t)(n & 0x0Fu));
            }
            break;
        }
        case BRIDGE_PAIRING: { // duration seconds u16, 0 stops
            if (c->length != 2) {
                break;
            }
            const uint16_t seconds = (uint16_t)(p[0] | (p[1] << 8));
            if (seconds == 0) {
                g_pairing_until_ms = 0;
                uni_bt_stop_scanning_unsafe();
            } else {
                g_pairing_until_ms = bridge_port_time_ms() + seconds * 1000u;
                if (g_pairing_until_ms == 0) {
                    g_pairing_until_ms = 1;
                }
                uni_bt_start_scanning_and_autoconnect_unsafe();
            }
            break;
        }
        case BRIDGE_FORGET: { // Bluetooth address; FF:FF:FF:FF:FF:FF = every stored key
            if (c->length != 6) {
                break;
            }
            static const uint8_t all[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
            if (memcmp(p, all, 6) == 0) {
                uni_bt_del_keys_unsafe();
            } else {
                bd_addr_t addr;
                memcpy(addr, p, 6);
                gap_drop_link_key_for_bd_addr(addr); // Classic bonds; an LE bond is only removed by "forget all"
            }
            break;
        }
        default:
            break;
    }
}

static void run_commands(void* context) {
    (void)context;
    __atomic_store_n(&g_cmd_scheduled, false, __ATOMIC_SEQ_CST);
    uint32_t tail = g_cmd_tail;
    while (tail != __atomic_load_n(&g_cmd_head, __ATOMIC_SEQ_CST)) {
        run_command(&g_cmd[tail & (CMD_SIZE - 1u)]);
        ++tail;
        __atomic_store_n(&g_cmd_tail, tail, __ATOMIC_SEQ_CST);
    }
}

static void queue_command(uint8_t type, const uint8_t* payload, uint8_t length) { // main loop
    if (length > sizeof(g_cmd[0].payload) || g_cmd_head - __atomic_load_n(&g_cmd_tail, __ATOMIC_SEQ_CST) >= CMD_SIZE) {
        return;
    }
    command_t* c = &g_cmd[g_cmd_head & (CMD_SIZE - 1u)];
    c->type = type;
    c->length = length;
    if (length != 0) {
        memcpy(c->payload, payload, length);
    }
    __atomic_store_n(&g_cmd_head, g_cmd_head + 1u, __ATOMIC_SEQ_CST);
    if (!__atomic_load_n(&g_cmd_scheduled, __ATOMIC_SEQ_CST)) {
        __atomic_store_n(&g_cmd_scheduled, true, __ATOMIC_SEQ_CST);
        g_cmd_callback.callback = run_commands;
        btstack_run_loop_execute_on_main_thread(&g_cmd_callback);
    }
}

void bridge_app_host_attached(void) { // main loop
    queue_command(CMD_RESYNC, NULL, 0);
}

// Host frames: the same framing as ours (sync, length, type, payload, CRC-8); garbage and bad frames are skipped.
void bridge_app_host_bytes(const uint8_t* bytes, size_t length) { // main loop
    static uint8_t buf[BRIDGE_MAX_FRAME];
    static size_t have;
    for (size_t i = 0; i < length; ++i) {
        if (have == 0 && bytes[i] != BRIDGE_SYNC_BYTE) {
            continue;
        }
        buf[have++] = bytes[i];
        if (have >= 2 && (buf[1] < 1 || buf[1] > BRIDGE_MAX_PAYLOAD + 1u)) {
            have = 0;
            continue;
        }
        if (have >= 2 && have == (size_t)buf[1] + 3u) {
            if (bridge_crc8(&buf[1], (size_t)buf[1] + 1u) == buf[have - 1]) {
                queue_command(buf[2], &buf[3], (uint8_t)(buf[1] - 1u));
            }
            have = 0;
        }
    }
}

void bridge_app_poll(void) { // main loop
}

// ---------------------------------------------------------------------------------------------------------------
// Timer, 4 times a second: HEARTBEAT; every fourth tick a LINK_STATS per pad; the pairing window's end.
// ---------------------------------------------------------------------------------------------------------------
static btstack_timer_source_t g_tick;
static uint8_t g_tick_count;

static void on_tick(btstack_timer_source_t* ts) {
    send(BRIDGE_HEARTBEAT, NULL, 0);
    if ((++g_tick_count & 3u) == 0) {
        for (int i = 0; i < MAX_PADS; ++i) {
            pad_t* pad = &g_pads[i];
            if (!pad->up) {
                continue;
            }
            uint8_t p[6];
            p[0] = (uint8_t)i;
            put16(&p[1], pad->reports);
            const uint32_t gap_ms = pad->max_gap_us / 1000u;
            put16(&p[3], gap_ms > 0xFFFFu ? 0xFFFFu : (uint16_t)gap_ms);
            p[5] = (uint8_t)pad->rssi; // the answer to last second's read
            send(BRIDGE_LINK_STATS, p, sizeof(p));
            pad->reports = 0;
            pad->max_gap_us = 0;
            gap_read_rssi(pad->con_handle); // answers with GAP_EVENT_RSSI_MEASUREMENT
        }
    }
    const uint32_t now_ms = bridge_port_time_ms();
    for (int i = 0; i < MAX_PADS; ++i) {
        if (g_pads[i].down_pending && now_ms - g_pads[i].down_ms >= 1000u) {
            send_pad_down(i, 0xFF);
        }
    }
    if (g_pairing_until_ms != 0 && (int32_t)(now_ms - g_pairing_until_ms) >= 0) {
        g_pairing_until_ms = 0;
        uni_bt_stop_scanning_unsafe();
    }
    btstack_run_loop_set_timer(ts, 250);
    btstack_run_loop_add_timer(ts);
}

// ---------------------------------------------------------------------------------------------------------------
// Bluepad32 platform
// ---------------------------------------------------------------------------------------------------------------
static void platform_init(int argc, const char** argv) {
    (void)argc;
    (void)argv;
}

static void platform_on_init_complete(void) {
    // Stage 1B: pairing is open from power-on, so the module works before any host tool can send PAIRING.
    // Stored keys are kept (the stock example deleted them at every start).
    uni_bt_start_scanning_and_autoconnect_unsafe();
    bridge_port_set_led(false);
    g_hci_events.callback = on_hci_event;
    hci_add_event_handler(&g_hci_events);
    send_hello();
    btstack_run_loop_set_timer_handler(&g_tick, on_tick);
    btstack_run_loop_set_timer(&g_tick, 250);
    btstack_run_loop_add_timer(&g_tick);
}

static uni_error_t platform_on_device_discovered(bd_addr_t addr, const char* name, uint16_t cod, uint8_t rssi) {
    (void)addr;
    (void)name;
    (void)cod;
    (void)rssi;
    return UNI_ERROR_SUCCESS;
}

static void platform_on_device_connected(uni_hid_device_t* d) {
    (void)d;
}

static void platform_on_device_disconnected(uni_hid_device_t* d) {
    const int handle = uni_hid_device_get_idx_for_instance(d);
    if (handle < 0 || handle >= MAX_PADS || !g_pads[handle].up) {
        return;
    }
    g_pads[handle].up = false;
    g_pads[handle].down_pending = true;
    g_pads[handle].con_handle = d->conn.handle;
    g_pads[handle].down_ms = bridge_port_time_ms();
    update_led();
}

static uni_error_t platform_on_device_ready(uni_hid_device_t* d) {
    const int handle = uni_hid_device_get_idx_for_instance(d);
    if (handle < 0 || handle >= MAX_PADS) {
        return UNI_ERROR_NO_SLOTS;
    }
    send_pad_down(handle, 0xFF); // a quick reconnect: the old PAD_DOWN goes first
    memset(&g_pads[handle], 0, sizeof(g_pads[handle]));
    g_pads[handle].up = true;
    g_pads[handle].con_handle = d->conn.handle;
    g_pads[handle].rssi = 127;
    send_pad_up(handle, d);
    update_led();
    // LE pads: ask for a 7.5-15 ms connection interval. BTstack connects with 10-30 ms and the radio picks within
    // that: the Pico 2 W's CYW43439 took 30 ms, the ESP32 15 ms, and an Xbox pad on LE sends at most one report per
    // two connection events, so that alone halved the Pico's report rate (doc 72, section 9). The pad may refuse.
    if (gap_get_connection_type(d->conn.handle) == GAP_CONNECTION_LE) {
        gap_update_connection_parameters(d->conn.handle, 6, 12, 0, 400); // 1.25 ms units; 4 s supervision timeout
    }
    return UNI_ERROR_SUCCESS;
}

static void platform_on_controller_data(uni_hid_device_t* d, uni_controller_t* ctl) {
    const int handle = uni_hid_device_get_idx_for_instance(d);
    if (handle < 0 || handle >= MAX_PADS || !g_pads[handle].up || ctl->klass != UNI_CONTROLLER_CLASS_GAMEPAD) {
        return;
    }
    pad_t* pad = &g_pads[handle];
    const uni_gamepad_t* gp = &ctl->gamepad;
    const uint32_t now = bridge_port_time_us();
    if (pad->last_us != 0 && now - pad->last_us > pad->max_gap_us) {
        pad->max_gap_us = now - pad->last_us;
    }
    pad->last_us = now != 0 ? now : 1;
    ++pad->reports;

    // Canonical buttons (README): Bluepad32's bits 0-9 are already South, East, West, North, L1, R1, L2 click,
    // R2 click, L3, R3; then its D-pad (up, down, right, left) and misc buttons (system, select, start, capture).
    const uint32_t buttons = (gp->buttons & 0x3FFu) | ((uint32_t)(gp->dpad & 0x0Fu) << 10) |
                             ((uint32_t)(gp->misc_buttons & 0x0Fu) << 14);
    uint8_t p[24];
    p[0] = (uint8_t)handle;
    put16(&p[1], pad->sequence++);
    put32(&p[3], now);
    put32(&p[7], buttons);
    put16(&p[11], (uint16_t)(int16_t)gp->axis_x);
    put16(&p[13], (uint16_t)(int16_t)gp->axis_y);
    put16(&p[15], (uint16_t)(int16_t)gp->axis_rx);
    put16(&p[17], (uint16_t)(int16_t)gp->axis_ry);
    put16(&p[19], (uint16_t)gp->brake);
    put16(&p[21], (uint16_t)gp->throttle);
    p[23] = ctl->battery == UNI_CONTROLLER_BATTERY_NOT_AVAILABLE
                ? 0xFFu
                : (uint8_t)(((uint32_t)ctl->battery - 1u) * 100u / 254u);
    send(BRIDGE_PAD_STATE, p, sizeof(p));
}

static const uni_property_t* platform_get_property(uni_property_idx_t idx) {
    (void)idx;
    return NULL;
}

static void platform_on_oob_event(uni_platform_oob_event_t event, void* data) {
    (void)event;
    (void)data;
}

void bridge_app_init(void) { // main loop, before Bluepad32 starts
    memset(g_pads, 0, sizeof(g_pads));
}

struct uni_platform* bridge_app_platform(void) {
    static struct uni_platform platform = {
        .name = "WiiCompiled controller bridge",
        .init = platform_init,
        .on_init_complete = platform_on_init_complete,
        .on_device_discovered = platform_on_device_discovered,
        .on_device_connected = platform_on_device_connected,
        .on_device_disconnected = platform_on_device_disconnected,
        .on_device_ready = platform_on_device_ready,
        .on_oob_event = platform_on_oob_event,
        .on_controller_data = platform_on_controller_data,
        .get_property = platform_get_property,
    };
    return &platform;
}

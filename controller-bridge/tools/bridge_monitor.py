#!/usr/bin/env python3
"""Decode the controller bridge v1 stream from serial ports (Pico USB CDC or an ESP32 board's USB-to-serial chip)."""

from __future__ import annotations

import argparse
import csv
import queue
import struct
import sys
import threading
import time
from dataclasses import dataclass

SYNC = 0xB5
MAX_LENGTH = 65


def crc8(data: bytes) -> int:
    crc = 0
    for value in data:
        crc ^= value
        for _ in range(8):
            crc = ((crc << 1) ^ 0x07) & 0xFF if crc & 0x80 else (crc << 1) & 0xFF
    return crc


@dataclass(frozen=True)
class Frame:
    kind: int
    payload: bytes


class FrameDecoder:
    """Incremental parser that recovers after garbage, truncation, or bad CRC."""

    def __init__(self) -> None:
        self._buffer = bytearray()
        self.bad_crc = 0
        self.bad_length = 0

    def feed(self, chunk: bytes) -> list[Frame]:
        self._buffer.extend(chunk)
        frames: list[Frame] = []
        while True:
            try:
                start = self._buffer.index(SYNC)
            except ValueError:
                self._buffer.clear()
                break
            if start:
                del self._buffer[:start]
            if len(self._buffer) < 2:
                break
            length = self._buffer[1]
            if length < 1 or length > MAX_LENGTH:
                self.bad_length += 1
                del self._buffer[0]
                continue
            frame_size = length + 3
            if len(self._buffer) < frame_size:
                break
            candidate = self._buffer[:frame_size]
            if crc8(candidate[1:-1]) != candidate[-1]:
                self.bad_crc += 1
                del self._buffer[0]
                continue
            frames.append(Frame(candidate[2], bytes(candidate[3:-1])))
            del self._buffer[:frame_size]
        return frames


def encode(kind: int, payload: bytes = b"") -> bytes:
    """One frame for the module (the same framing as its own)."""
    body = bytes([len(payload) + 1, kind]) + payload
    return bytes([SYNC]) + body + bytes([crc8(body)])


def _need(payload: bytes, size: int, kind: int) -> bool:
    if len(payload) != size:
        print(f"type=0x{kind:02x}: malformed payload ({len(payload)} bytes, expected {size})")
        return False
    return True


def describe(frame: Frame) -> str:
    p = frame.payload
    if frame.kind == 0x01:
        if not _need(p, 19, frame.kind):
            return ""
        protocol, major, minor, patch = p[:4]
        unique_id, max_pads = struct.unpack_from("<QB", p, 4)
        radio = ":".join(f"{b:02X}" for b in p[13:19])
        return (f"HELLO protocol={protocol} firmware={major}.{minor}.{patch} "
                f"module={unique_id:016X} max_pads={max_pads} radio={radio}")
    if frame.kind == 0x02:
        if len(p) < 12 or len(p) != 12 + p[11]:
            return f"PAD_UP malformed ({len(p)} bytes)"
        handle = p[0]
        address = ":".join(f"{b:02X}" for b in p[1:7])
        vendor, product = struct.unpack_from("<HH", p, 7)
        name = p[12:].decode("utf-8", errors="replace")
        return f"PAD_UP handle={handle} address={address} vid:pid={vendor:04X}:{product:04X} name={name!r}"
    if frame.kind == 0x03:
        if not _need(p, 24, frame.kind):
            return ""
        handle, sequence, timestamp, buttons = struct.unpack_from("<BHII", p)
        axes = struct.unpack_from("<4h2H", p, 11)
        battery = p[23]
        battery_text = "?" if battery == 0xFF else f"{battery}%"
        return (f"PAD_STATE handle={handle} seq={sequence} board_us={timestamp} "
                f"buttons=0x{buttons:08X} axes={axes} battery={battery_text}")
    if frame.kind == 0x04:
        # handle, reason (0 normal, 1 link loss); firmware 0.2+ adds the HCI disconnect reason (0xFF unknown)
        if len(p) not in (2, 3):
            return f"PAD_DOWN malformed ({len(p)} bytes)"
        hci = ""
        if len(p) == 3:
            names = {0x08: "connection timeout", 0x13: "controller ended it", 0x15: "controller low power / off",
                     0x16: "the module ended it", 0x22: "response timeout", 0xFF: "unknown"}
            hci = f" hci=0x{p[2]:02X} ({names.get(p[2], 'see the Bluetooth spec')})"
        return f"PAD_DOWN handle={p[0]} reason={p[1]}{hci}"
    if frame.kind == 0x05:
        return "HEARTBEAT" if _need(p, 0, frame.kind) else ""
    if frame.kind == 0x06:
        if not _need(p, 6, frame.kind):
            return ""
        handle, reports, gap_ms, rssi = struct.unpack("<BHHb", p)
        rssi_text = "?" if rssi == 127 else f"{rssi}dBm"
        return f"LINK_STATS handle={handle} reports/s={reports} max_gap={gap_ms}ms rssi={rssi_text}"
    return f"unknown frame type=0x{frame.kind:02x} payload={p.hex()}"


@dataclass
class Controller:
    port: str
    module: str
    handle: int
    address: str
    name: str
    last_seen: float
    sequence_gaps: int = 0
    max_host_gap_ms: float = 0.0


def _read_port(port: str, baud: int, events: queue.Queue[tuple], outgoing: queue.Queue[bytes]) -> None:
    try:
        import serial  # type: ignore[import-not-found]
    except ImportError:
        events.put(("error", port, "Install pyserial first: python -m pip install pyserial"))
        return

    decoder = FrameDecoder()
    try:
        # ESP32 boards wire the USB-to-serial chip's RTS to the chip's reset (EN) and DTR to its boot pin (IO0):
        # opening with both lines raised the usual way resets the board and drops every pad. So open with both
        # low, then raise DTR alone: a Pico needs DTR to start sending; on an ESP32 board DTR without RTS only
        # holds IO0, which matters at reset, not while running.
        stream = serial.Serial()
        stream.port = port
        stream.baudrate = baud
        stream.timeout = 0.05
        stream.dtr = False
        stream.rts = False
        stream.open()
        stream.dtr = True
        with stream:
            events.put(("opened", port))
            # HELLO_REQUEST: a module that cannot see DTR (ESP32 behind a USB-to-serial chip) answers with HELLO and
            # its connected pads; a Pico already did that on DTR and answers again.
            stream.write(encode(0x85))
            while True:
                while not outgoing.empty():
                    stream.write(outgoing.get_nowait())
                chunk = stream.read(512)
                for frame in decoder.feed(chunk):
                    events.put(("frame", port, frame, time.monotonic()))
                if decoder.bad_crc or decoder.bad_length:
                    events.put(("decoder", port, decoder.bad_crc, decoder.bad_length))
                    decoder.bad_crc = decoder.bad_length = 0
    except OSError as error:
        events.put(("error", port, f"serial error: {error}"))


@dataclass
class LinkLog:
    """One controller's LINK_STATS over the whole run (the module's own per-second counts)."""
    address: str
    name: str
    seconds: list = None  # (reports, largest gap ms, rssi or None)
    downs: list = None    # PAD_DOWN descriptions

    def __post_init__(self) -> None:
        self.seconds = []
        self.downs = []


def print_link_report(logs: dict[str, LinkLog], controllers: dict) -> None:
    """The comparison numbers: report rate, largest gaps, RSSI and dropouts per controller."""
    if not logs:
        return
    print("Link report (module's LINK_STATS, one row per second):")
    for log in sorted(logs.values(), key=lambda entry: entry.address):
        rows = log.seconds[1:] if len(log.seconds) > 1 else log.seconds  # the first second is partial
        print(f"  {log.address}  {log.name}")
        if rows:
            rates = sorted(row[0] for row in rows)
            gaps = sorted(row[1] for row in rows)
            rssi = [row[2] for row in rows if row[2] is not None]
            median = rates[len(rates) // 2]
            print(f"      seconds={len(rows)} reports/s mean={sum(rates) / len(rates):.1f} median={median} "
                  f"min={rates[0]}  largest gap={gaps[-1]}ms p95 gap={gaps[min(len(gaps) - 1, int(len(gaps) * 0.95))]}ms")
            print(f"      seconds with a gap over 20 ms={sum(g > 20 for g in gaps)} over 50 ms={sum(g > 50 for g in gaps)} "
                  f"over 100 ms={sum(g > 100 for g in gaps)}")
            if rssi:
                print(f"      rssi mean={sum(rssi) / len(rssi):.1f} min={min(rssi)} max={max(rssi)} (HCI Read RSSI)")
            else:
                print("      rssi unknown")
        controller = controllers.get(log.address)
        seq = controller.sequence_gaps if controller is not None else "?"
        print(f"      dropouts={len(log.downs)} {'; '.join(log.downs)}  lost frames (sequence gaps)={seq}")
    print(flush=True)


def run(ports: list[str], baud: int, show_states: bool, summary_interval: float,
        show_buttons: bool = False, rumble_on_south: bool = False, seconds: float = 0.0,
        csv_path: str | None = None) -> int:
    events: queue.Queue[tuple] = queue.Queue()
    outgoing: dict[str, queue.Queue[bytes]] = {port: queue.Queue() for port in ports}
    last_buttons: dict[tuple[str, int], int] = {}
    last_state: dict[tuple[str, int], tuple] = {}   # buttons, axes (LX LY RX RY LT RT), battery
    last_stats: dict[tuple[str, int], tuple] = {}   # reports in the last second, largest gap ms (module's count)
    totals = {"frames": 0, "states": 0, "bad_crc": 0, "bad_length": 0}
    link_logs: dict[str, LinkLog] = {}
    started = time.monotonic()
    csv_file = open(csv_path, "w", newline="", encoding="utf-8") if csv_path else None
    csv_out = csv.writer(csv_file) if csv_file else None
    if csv_out:
        csv_out.writerow(["seconds", "port", "module", "handle", "address", "name", "reports", "largest_gap_ms", "rssi_dbm"])
    stop_at = time.monotonic() + seconds if seconds > 0 else None
    threads = [threading.Thread(target=_read_port, args=(port, baud, events, outgoing[port]), daemon=True)
               for port in ports]
    for thread in threads:
        thread.start()

    module_ids: dict[str, str] = {}
    # Bluetooth address is the identity; handles are temporary and module-local.
    controllers: dict[str, Controller] = {}
    handles: dict[tuple[str, int], str] = {}
    sequences: dict[tuple[str, int], tuple[int, float]] = {}
    next_summary = time.monotonic() + summary_interval
    print(f"Listening on {', '.join(ports)} (Ctrl+C to stop)")

    def module_label(port: str) -> str:
        return module_ids.get(port, port)

    def print_summary() -> None:
        print(f"\nConnected controllers: {len(controllers)}")
        for controller in sorted(controllers.values(), key=lambda c: c.address):
            age = time.monotonic() - controller.last_seen
            print(f"  {controller.module} ({controller.port}) h={controller.handle} "
                  f"{controller.address}  {controller.name}  "
                  f"last_state={age:.1f}s seq_gaps={controller.sequence_gaps} "
                  f"max_host_gap={controller.max_host_gap_ms:.1f}ms")
            key = (controller.port, controller.handle)
            if key in last_state:
                buttons, axes, battery = last_state[key]
                print(f"      buttons=0x{buttons:08X} sticks=({axes[0]},{axes[1]}) ({axes[2]},{axes[3]}) "
                      f"triggers={axes[4]},{axes[5]} battery={'?' if battery == 0xFF else str(battery) + '%'}")
            if key in last_stats:
                print(f"      module's last second: {last_stats[key][0]} reports, largest gap {last_stats[key][1]} ms")
        print(f"  frames={totals['frames']} states={totals['states']} bad_crc={totals['bad_crc']} "
              f"bad_length={totals['bad_length']}")
        print(flush=True)

    try:
        while True:
            try:
                event = events.get(timeout=min(0.1, summary_interval))
            except queue.Empty:
                event = None

            if event is not None:
                if event[0] == "error":
                    _, port, message = event
                    for key in [key for key in handles if key[0] == port]:
                        address = handles.pop(key)
                        controller = controllers.get(address)
                        if controller is not None and controller.port == port:
                            controllers.pop(address, None)
                        sequences.pop(key, None)
                        last_buttons.pop(key, None)
                    print(f"[{port}] {message}", file=sys.stderr, flush=True)
                elif event[0] == "opened":
                    _, port = event
                    print(f"[{port}] serial connected", flush=True)
                elif event[0] == "decoder":
                    _, port, bad_crc, bad_length = event
                    totals["bad_crc"] += bad_crc
                    totals["bad_length"] += bad_length
                    print(f"[{module_label(port)}] decoder: bad_crc={bad_crc} bad_length={bad_length}",
                          file=sys.stderr, flush=True)
                else:
                    _, port, frame, now = event
                    line = describe(frame)
                    totals["frames"] += 1
                    if frame.kind == 0x06 and len(frame.payload) == 6:
                        last_stats[(port, frame.payload[0])] = struct.unpack_from("<HH", frame.payload, 1)
                        handle, reports, gap_ms, rssi = struct.unpack("<BHHb", frame.payload)
                        address = handles.get((port, handle))
                        if address is not None:
                            name = controllers[address].name if address in controllers else ""
                            log = link_logs.setdefault(address, LinkLog(address, name))
                            log.seconds.append((reports, gap_ms, None if rssi == 127 else rssi))
                            if csv_out:
                                csv_out.writerow([f"{now - started:.2f}", port, module_label(port), handle, address,
                                                  name, reports, gap_ms, "" if rssi == 127 else rssi])
                    if frame.kind == 0x01 and len(frame.payload) == 19:
                        unique_id = struct.unpack_from("<Q", frame.payload, 4)[0]
                        module_ids[port] = f"{unique_id:016X}"
                        line += f" port={port}"
                    elif (frame.kind == 0x02 and len(frame.payload) >= 12
                          and len(frame.payload) == 12 + frame.payload[11]):
                        p = frame.payload
                        handle = p[0]
                        address = ":".join(f"{b:02X}" for b in p[1:7])
                        name = p[12:].decode("utf-8", errors="replace")
                        key = (port, handle)
                        old_address = handles.get(key)
                        old_controller = controllers.get(old_address) if old_address else None
                        if (old_address != address and old_controller is not None
                                and (old_controller.port, old_controller.handle) == key):
                            controllers.pop(old_address, None)
                        previous = controllers.get(address)
                        if previous is not None and previous.port != port:
                            print(f"[{module_label(port)}/{port}] controller {address} "
                                  f"moved from {previous.module}/{previous.port}", flush=True)
                        controllers[address] = Controller(
                            port, module_label(port), handle, address, name, now,
                            sequence_gaps=previous.sequence_gaps if previous else 0,
                            max_host_gap_ms=previous.max_host_gap_ms if previous else 0.0)
                        handles[key] = address
                    elif frame.kind == 0x03 and len(frame.payload) == 24:
                        handle, sequence = struct.unpack_from("<BH", frame.payload)
                        key = (port, handle)
                        previous = sequences.get(key)
                        lost = 0
                        gap = 0.0
                        if previous is not None:
                            expected = (previous[0] + 1) & 0xFFFF
                            if sequence != expected:
                                lost = (sequence - expected) & 0xFFFF
                                line += f" SEQUENCE_GAP={lost}"
                            gap = (now - previous[1]) * 1000.0
                            if gap > 50:
                                line += f" HOST_GAP={gap:.1f}ms"
                        address = handles.get(key)
                        controller = controllers.get(address) if address else None
                        if controller is not None and (controller.port, controller.handle) == key:
                            controller.sequence_gaps += lost
                            controller.max_host_gap_ms = max(controller.max_host_gap_ms, gap)
                        sequences[key] = (sequence, now)
                        if controller is not None and (controller.port, controller.handle) == key:
                            controller.last_seen = now
                        buttons = struct.unpack_from("<I", frame.payload, 7)[0]
                        totals["states"] += 1
                        last_state[key] = (buttons, struct.unpack_from("<4h2H", frame.payload, 11), frame.payload[23])
                        before = last_buttons.get(key, 0)
                        last_buttons[key] = buttons
                        if rumble_on_south and (buttons & 1) and not (before & 1):
                            # RUMBLE: handle, weak, strong, duration ms
                            outgoing[port].put(encode(0x81, struct.pack("<BBBH", handle, 128, 128, 250)))
                            print(f"[{module_label(port)}/{port}] -> RUMBLE handle={handle} (South pressed)", flush=True)
                        if not show_states and not (show_buttons and buttons != before):
                            line = ""
                    elif frame.kind == 0x04 and len(frame.payload) in (2, 3):
                        handle = frame.payload[0]
                        key = (port, handle)
                        address = handles.pop(key, None)
                        if address is not None and address in link_logs:
                            link_logs[address].downs.append(f"{now - started:.0f}s: {line.split(' ', 2)[-1]}")
                        controller = controllers.get(address) if address else None
                        if controller is not None and (controller.port, controller.handle) == key:
                            controllers.pop(address, None)
                        sequences.pop(key, None)
                        last_buttons.pop(key, None)

                    if line:
                        print(f"[{module_label(port)}/{port}] {line}", flush=True)

            now = time.monotonic()
            if stop_at is not None and now >= stop_at:
                print_summary()
                print_link_report(link_logs, controllers)
                return 0
            if now >= next_summary:
                print_summary()
                next_summary = now + summary_interval
    except KeyboardInterrupt:
        print_link_report(link_logs, controllers)
        return 0
    finally:
        if csv_file:
            csv_file.close()


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("ports", nargs="+", help="one or more serial ports, such as COM5 COM6")
    parser.add_argument("--baud", type=int, default=115200)
    parser.add_argument("--states", action="store_true",
                        help="print every PAD_STATE frame (high-volume diagnostic output)")
    parser.add_argument("--summary-interval", type=float, default=5.0,
                        help="seconds between combined controller summaries (default: 5)")
    parser.add_argument("--buttons", action="store_true",
                        help="print a PAD_STATE frame whenever its buttons change")
    parser.add_argument("--rumble-on-south", action="store_true",
                        help="send RUMBLE to a pad when its South button goes down (tests the PC-to-module path)")
    parser.add_argument("--seconds", type=float, default=0.0,
                        help="stop after this many seconds (default: run until Ctrl+C)")
    parser.add_argument("--csv", metavar="FILE",
                        help="write every LINK_STATS (reports, largest gap, RSSI per pad per second) to a CSV file")
    args = parser.parse_args()
    if args.summary_interval <= 0:
        parser.error("--summary-interval must be positive")
    return run(args.ports, args.baud, args.states, args.summary_interval, args.buttons, args.rumble_on_south,
               args.seconds, args.csv)


if __name__ == "__main__":
    raise SystemExit(main())

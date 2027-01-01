#!/usr/bin/env python3
"""
HA E-Ink Tile — CLI & esptool NVS Provisioning Tool

Supports three provisioning & inspection modes without storing secrets in config.h:
  1. Direct NVS Flash (--flash-nvs):
     Builds an ESP-IDF NVS v2 partition image (namespace "eink_tile") and flashes
     it directly to ESP32 flash offset 0x9000 via esptool.py.
  2. Direct NVS Readback (--read-nvs):
     Reads the 20 KB NVS partition at 0x9000 via esptool.py and decodes all stored
     keys in namespace "eink_tile" (passwords masked unless --show-passwords).
  3. Live USB Serial (--serial):
     Reads or updates configuration on the running firmware over /dev/ttyACM0 using
     the single-line JSON protocol ("GET_CONFIG" / "CONFIG {...}").
"""

import argparse
import glob
import json
import os
import shutil
import struct
import subprocess
import sys
import tempfile
import time
import zlib

NVS_PARTITION_OFFSET = 0x9000
NVS_PARTITION_SIZE = 0x5000  # 20480 bytes (5 x 4096-byte pages)
NVS_PAGE_SIZE = 4096
NVS_NAMESPACE = "eink_tile"

# NVS v2 constants
NVS_VERSION_2 = 0xFE
PAGE_STATE_EMPTY = 0xFFFFFFFF
PAGE_STATE_ACTIVE = 0xFFFFFFFE

TYPE_U8 = 0x01
TYPE_I8 = 0x11
TYPE_U16 = 0x02
TYPE_I16 = 0x12
TYPE_U32 = 0x04
TYPE_I32 = 0x14
TYPE_SZ = 0x21

ALLOWED_BUTTON_GPIOS = (-1, 4, 16, 17, 18, 19, 23, 33)
ALLOWED_TOUCH_GPIOS = (-1, 4, 12, 32, 33)
ALL_VALID_BUTTON_GPIOS = tuple(sorted(set(ALLOWED_BUTTON_GPIOS) | set(ALLOWED_TOUCH_GPIOS)))
ALLOWED_HISTORY_MINUTES = (0, 60, 180, 360, 720, 1440)

DEFAULT_CONFIG = {
    "device_name": "HA E-Ink Tile",
    "hostname": "ha-eink-tile",
    "locale": "de",
    "display_type": "auto",
    "flip_display": False,
    "sensor_type": "auto",
    "wifi_ssid": "",
    "wifi_password": "",
    "mqtt_host": "",
    "mqtt_port": 1883,
    "mqtt_user": "",
    "mqtt_password": "",
    "temp_offset_c": 0.0,
    "humid_offset_pct": 0.0,
    "temp_history_min": 60,
    "humid_history_min": 60,
    "button_mode": "gpio",
    "btn1_gpio": -1,
    "btn1_name": "Button 1",
    "btn2_gpio": -1,
    "btn2_name": "Button 2",
    "btn3_gpio": -1,
    "btn3_name": "Button 3",
    "btn4_gpio": -1,
    "btn4_name": "Button 4",
}


def validate_button_gpios(cfg: dict):
    mode = str(cfg.get("button_mode", "gpio"))
    if mode not in ("gpio", "touch"):
        raise ValueError(f"Invalid button_mode '{mode}' (expected 'gpio' or 'touch')")
    allowed = ALLOWED_TOUCH_GPIOS if mode == "touch" else ALLOWED_BUTTON_GPIOS
    seen = {}
    for i in range(1, 5):
        pin = int(cfg.get(f"btn{i}_gpio", -1))
        if pin not in allowed:
            raise ValueError(
                f"Invalid GPIO {pin} for Button {i} in '{mode}' mode (allowed: {', '.join(map(str, allowed))})"
            )
        if pin >= 0:
            if pin in seen:
                raise ValueError(f"Duplicate GPIO {pin} assigned to Button {seen[pin]} and Button {i}")
            seen[pin] = i


def nvs_crc32(data: bytes) -> int:
    """Compute ESP-IDF NVS CRC32 (init=0xFFFFFFFF, bitwise-inverted standard zlib CRC32)."""
    return zlib.crc32(data, 0xFFFFFFFF) & 0xFFFFFFFF


def encode_key(key: str) -> bytes:
    raw = key.encode("utf-8")
    if len(raw) > 15:
        raise ValueError(f"NVS key '{key}' exceeds 15 characters")
    return raw.ljust(16, b"\x00")


def make_entry(ns_idx: int, dtype: int, span: int, key: str, data8: bytes) -> bytes:
    assert len(data8) == 8
    head = struct.pack("<BBBB", ns_idx, dtype, span, 0xFF)
    key_bytes = encode_key(key)
    crc = nvs_crc32(head + key_bytes + data8)
    return head + struct.pack("<I", crc) + key_bytes + data8


def build_nvs_partition(cfg: dict) -> bytes:
    """Build a 20 KB (0x5000) ESP-IDF NVS v2 binary image for namespace 'eink_tile'."""
    entries = []

    # Entry 0: Namespace definition (ns_index=0, type=U8, key="eink_tile", value=1)
    ns_id = 1
    entries.append(
        make_entry(0, TYPE_U8, 1, NVS_NAMESPACE, struct.pack("<B", ns_id) + b"\xFF" * 7)
    )

    def add_u8(key: str, val: int):
        data8 = struct.pack("<B", val & 0xFF) + b"\xFF" * 7
        entries.append(make_entry(ns_id, TYPE_U8, 1, key, data8))

    def add_u16(key: str, val: int):
        data8 = struct.pack("<H", val & 0xFFFF) + b"\xFF" * 6
        entries.append(make_entry(ns_id, TYPE_U16, 1, key, data8))

    def add_i16(key: str, val: int):
        data8 = struct.pack("<h", int(val)) + b"\xFF" * 6
        entries.append(make_entry(ns_id, TYPE_I16, 1, key, data8))

    def add_sz(key: str, val: str):
        raw = val.encode("utf-8") + b"\x00"
        size = len(raw)
        data_entries_count = (size + 31) // 32
        span = 1 + data_entries_count
        data_crc = nvs_crc32(raw)
        data8 = struct.pack("<HHI", size, 0xFFFF, data_crc)
        entries.append(make_entry(ns_id, TYPE_SZ, span, key, data8))
        padded = raw.ljust(data_entries_count * 32, b"\xFF")
        for i in range(data_entries_count):
            entries.append(padded[i * 32 : (i + 1) * 32])

    add_sz("dev_name", str(cfg.get("device_name", DEFAULT_CONFIG["device_name"])))
    add_sz("hostname", str(cfg.get("hostname", DEFAULT_CONFIG["hostname"])))
    add_sz("locale", str(cfg.get("locale", DEFAULT_CONFIG["locale"])))
    add_sz("disp_type", str(cfg.get("display_type", DEFAULT_CONFIG["display_type"])))
    add_u8("flip_180", 1 if cfg.get("flip_display", False) else 0)
    add_sz("sensor", str(cfg.get("sensor_type", DEFAULT_CONFIG["sensor_type"])))
    add_sz("wifi_ssid", str(cfg.get("wifi_ssid", "")))
    add_sz("wifi_pass", str(cfg.get("wifi_password", "")))
    add_sz("mqtt_host", str(cfg.get("mqtt_host", "")))
    add_u16("mqtt_port", int(cfg.get("mqtt_port", 1883)))
    add_sz("mqtt_user", str(cfg.get("mqtt_user", "")))
    add_sz("mqtt_pass", str(cfg.get("mqtt_password", "")))
    validate_button_gpios(cfg)
    add_i16("temp_c100", round(float(cfg.get("temp_offset_c", 0.0)) * 100.0))
    add_i16("hum_p100", round(float(cfg.get("humid_offset_pct", 0.0)) * 100.0))
    t_hist = int(cfg.get("temp_history_min", 60))
    h_hist = int(cfg.get("humid_history_min", 60))
    if t_hist not in ALLOWED_HISTORY_MINUTES or h_hist not in ALLOWED_HISTORY_MINUTES:
        raise ValueError(f"Invalid history window (allowed: {', '.join(map(str, ALLOWED_HISTORY_MINUTES))})")
    add_u16("t_hist_m", t_hist)
    add_u16("h_hist_m", h_hist)
    add_sz("btn_mode", str(cfg.get("button_mode", "gpio")))
    for i in range(1, 5):
        add_i16(f"btn{i}_pin", int(cfg.get(f"btn{i}_gpio", -1)))
        add_sz(f"btn{i}_name", str(cfg.get(f"btn{i}_name", f"Button {i}")))

    if len(entries) > 126:
        raise ValueError(f"Too many NVS entries for a single page ({len(entries)} > 126)")

    # Page 0 header (32 bytes)
    header_body = struct.pack("<IB", 0, NVS_VERSION_2) + (b"\xFF" * 19)
    header_crc = nvs_crc32(header_body)
    page_header = struct.pack("<I", PAGE_STATE_ACTIVE) + header_body + struct.pack("<I", header_crc)

    # Entry state bitmap (32 bytes): mark 0..len(entries)-1 as WRITTEN (0b10), rest EMPTY (0b11)
    bitmap = bytearray([0xFF] * 32)
    for idx in range(len(entries)):
        byte_idx = idx // 4
        bit_shift = (idx % 4) * 2
        # Clear bit_shift (changing 0b11 -> 0b10)
        bitmap[byte_idx] &= ~(1 << bit_shift)

    page = bytearray(page_header + bytes(bitmap))
    for e in entries:
        page.extend(e)
    page.extend(b"\xFF" * (NVS_PAGE_SIZE - len(page)))

    # Remaining 4 pages are uninitialized (0xFF)
    full_partition = bytes(page) + (b"\xFF" * (NVS_PARTITION_SIZE - NVS_PAGE_SIZE))
    return full_partition


def parse_nvs_partition(blob: bytes) -> dict:
    """Decode all active entries in namespace 'eink_tile' from an ESP-IDF NVS v2 partition."""
    raw_kv = {}
    ns_map = {}  # ns_name -> ns_id

    num_pages = len(blob) // NVS_PAGE_SIZE
    pages = []
    for p in range(num_pages):
        page = blob[p * NVS_PAGE_SIZE : (p + 1) * NVS_PAGE_SIZE]
        state, seq_no, _version = struct.unpack("<IIB", page[:9])
        if state in (0xFFFFFFFE, 0xFFFFFFFC):  # ACTIVE or FULL
            pages.append((seq_no, page))

    pages.sort(key=lambda x: x[0])

    for _, page in pages:
        bitmap = page[32:64]
        idx = 0
        while idx < 126:
            st = (bitmap[idx // 4] >> ((idx % 4) * 2)) & 0x03
            if st != 0x02:  # Only process WRITTEN (0b10) entries
                idx += 1
                continue

            entry_off = 64 + idx * 32
            entry = page[entry_off : entry_off + 32]
            ns_idx, dtype, span, _ = struct.unpack("<BBBB", entry[:4])
            if span < 1 or idx + span > 126:
                idx += 1
                continue

            key = entry[8:24].split(b"\x00", 1)[0].decode("utf-8", errors="replace")
            data8 = entry[24:32]

            if ns_idx == 0 and dtype == TYPE_U8:
                ns_map[key] = data8[0]
            elif ns_map.get(NVS_NAMESPACE) == ns_idx:
                if dtype == TYPE_U16:
                    raw_kv[key] = struct.unpack("<H", data8[:2])[0]
                elif dtype == TYPE_I16:
                    raw_kv[key] = struct.unpack("<h", data8[:2])[0]
                elif dtype == TYPE_U8:
                    raw_kv[key] = data8[0]
                elif dtype == TYPE_SZ:
                    str_size = struct.unpack("<H", data8[:2])[0]
                    raw_data = page[entry_off + 32 : entry_off + span * 32]
                    s_bytes = raw_data[: max(0, str_size - 1)]
                    raw_kv[key] = s_bytes.split(b"\x00", 1)[0].decode("utf-8", errors="replace")

            idx += span

    cfg = dict(DEFAULT_CONFIG)
    if "dev_name" in raw_kv:
        cfg["device_name"] = raw_kv["dev_name"]
    if "hostname" in raw_kv:
        cfg["hostname"] = raw_kv["hostname"]
    if "locale" in raw_kv:
        cfg["locale"] = raw_kv["locale"]
    if "disp_type" in raw_kv:
        cfg["display_type"] = raw_kv["disp_type"]
    if "flip_180" in raw_kv:
        cfg["flip_display"] = bool(raw_kv["flip_180"])
    if "sensor" in raw_kv:
        cfg["sensor_type"] = raw_kv["sensor"]
    if "wifi_ssid" in raw_kv:
        cfg["wifi_ssid"] = raw_kv["wifi_ssid"]
    if "wifi_pass" in raw_kv:
        cfg["wifi_password"] = raw_kv["wifi_pass"]
    if "mqtt_host" in raw_kv:
        cfg["mqtt_host"] = raw_kv["mqtt_host"]
    if "mqtt_port" in raw_kv:
        cfg["mqtt_port"] = int(raw_kv["mqtt_port"])
    if "mqtt_user" in raw_kv:
        cfg["mqtt_user"] = raw_kv["mqtt_user"]
    if "mqtt_pass" in raw_kv:
        cfg["mqtt_password"] = raw_kv["mqtt_pass"]
    if "temp_c100" in raw_kv:
        cfg["temp_offset_c"] = round(int(raw_kv["temp_c100"]) / 100.0, 2)
    if "hum_p100" in raw_kv:
        cfg["humid_offset_pct"] = round(int(raw_kv["hum_p100"]) / 100.0, 2)
    if "t_hist_m" in raw_kv and int(raw_kv["t_hist_m"]) in ALLOWED_HISTORY_MINUTES:
        cfg["temp_history_min"] = int(raw_kv["t_hist_m"])
    if "h_hist_m" in raw_kv and int(raw_kv["h_hist_m"]) in ALLOWED_HISTORY_MINUTES:
        cfg["humid_history_min"] = int(raw_kv["h_hist_m"])
    if "btn_mode" in raw_kv and raw_kv["btn_mode"] in ("gpio", "touch"):
        cfg["button_mode"] = raw_kv["btn_mode"]
    for i in range(1, 5):
        if f"btn{i}_pin" in raw_kv:
            cfg[f"btn{i}_gpio"] = int(raw_kv[f"btn{i}_pin"])
        if f"btn{i}_name" in raw_kv and raw_kv[f"btn{i}_name"]:
            cfg[f"btn{i}_name"] = raw_kv[f"btn{i}_name"]

    return cfg


def find_esptool_cmd() -> list:
    pio_python = os.path.expanduser("~/.platformio/penv/bin/python")
    py_exe = pio_python if os.path.isfile(pio_python) else sys.executable

    candidates = sorted(
        glob.glob(os.path.expanduser("~/.platformio/packages/tool-esptoolpy@*/esptool.py")),
        reverse=True,
    ) + [os.path.expanduser("~/.platformio/packages/tool-esptoolpy/esptool.py")]

    for script in candidates:
        if os.path.isfile(script):
            res = subprocess.run(
                [py_exe, script, "version"],
                stdout=subprocess.DEVNULL,
                stderr=subprocess.DEVNULL,
            )
            if res.returncode == 0:
                return [py_exe, script]

    for candidate in ("esptool.py", "esptool"):
        path = shutil.which(candidate)
        if path:
            return [path]
    raise RuntimeError(
        "Could not find working esptool.py (checked ~/.platformio/packages/tool-esptoolpy*/esptool.py and PATH)"
    )


def find_python_with_pyserial() -> str:
    pio_python = os.path.expanduser("~/.platformio/penv/bin/python")
    if os.path.isfile(pio_python):
        return pio_python
    return sys.executable


def detect_serial_port(requested_port: str | None = None) -> str:
    if requested_port:
        return requested_port
    candidates = sorted(glob.glob("/dev/ttyACM*") + glob.glob("/dev/ttyUSB*"))
    if candidates:
        return candidates[0]
    return "/dev/ttyACM0"


def mask_config_passwords(cfg: dict, show_passwords: bool = False) -> dict:
    out = dict(cfg)
    if not show_passwords:
        for k in ("wifi_password", "mqtt_password"):
            if out.get(k):
                out[k] = "********"
    return out


def read_nvs_from_flash(port: str, baud: int) -> dict:
    esptool_cmd = find_esptool_cmd()
    with tempfile.NamedTemporaryFile(prefix="eink_tile_nvs_read_", suffix=".bin", delete=False) as tf:
        tmp_path = tf.name
    try:
        cmd = esptool_cmd + [
            "--chip", "esp32",
            "--port", port,
            "--baud", str(baud),
            "read_flash",
            hex(NVS_PARTITION_OFFSET),
            hex(NVS_PARTITION_SIZE),
            tmp_path,
        ]
        subprocess.run(cmd, check=True)
        with open(tmp_path, "rb") as f:
            blob = f.read()
        return parse_nvs_partition(blob)
    finally:
        if os.path.exists(tmp_path):
            os.remove(tmp_path)


def write_nvs_to_flash(port: str, baud: int, cfg: dict):
    esptool_cmd = find_esptool_cmd()
    blob = build_nvs_partition(cfg)
    with tempfile.NamedTemporaryFile(prefix="eink_tile_nvs_write_", suffix=".bin", delete=False) as tf:
        tf.write(blob)
        tmp_path = tf.name
    try:
        cmd = esptool_cmd + [
            "--chip", "esp32",
            "--port", port,
            "--baud", str(baud),
            "write_flash",
            hex(NVS_PARTITION_OFFSET),
            tmp_path,
        ]
        subprocess.run(cmd, check=True)
    finally:
        if os.path.exists(tmp_path):
            os.remove(tmp_path)


def run_serial_command(port: str, updates: dict, get_only: bool):
    try:
        import serial  # type: ignore
    except ImportError:
        # Re-exec under PlatformIO's Python environment if pyserial isn't in system python
        pio_py = find_python_with_pyserial()
        if os.path.realpath(pio_py) != os.path.realpath(sys.executable):
            os.execv(pio_py, [pio_py] + sys.argv)
        raise RuntimeError("pyserial is required for --serial mode")

    ser = serial.Serial()
    ser.port = port
    ser.baudrate = 115200
    ser.timeout = 0.5
    ser.dtr = False
    ser.rts = False
    ser.open()
    with ser:
        ser.reset_input_buffer()
        if get_only or not updates:
            ser.write(b"GET_CONFIG\n")
        else:
            payload = json.dumps(updates)
            ser.write(f"CONFIG {payload}\n".encode())
        ser.flush()

        deadline = time.time() + 5.0
        while time.time() < deadline:
            raw = ser.readline()
            if not raw:
                continue
            line = raw.decode("utf-8", errors="replace").strip()
            if "[CFG-JSON]" in line:
                json_part = line.split("[CFG-JSON]", 1)[1].strip()
                parsed = json.loads(json_part)
                print(json.dumps(parsed, indent=2))
                return
            elif line.startswith("{") and line.endswith("}"):
                parsed = json.loads(line)
                print(json.dumps(parsed, indent=2))
                return
            elif line:
                print(f"[Serial] {line}")
        raise RuntimeError("Timed out waiting for JSON response from ESP32 over Serial")


def collect_cli_updates(args) -> dict:
    updates = {}
    if args.device_name is not None:
        updates["device_name"] = args.device_name
    if args.hostname is not None:
        updates["hostname"] = args.hostname
    if args.locale is not None:
        updates["locale"] = args.locale
    if args.display_type is not None:
        updates["display_type"] = args.display_type
    if args.flip_display is not None:
        updates["flip_display"] = args.flip_display
    if args.sensor_type is not None:
        updates["sensor_type"] = args.sensor_type
    if args.ssid is not None:
        updates["wifi_ssid"] = args.ssid
    if args.wifi_pass is not None:
        updates["wifi_password"] = args.wifi_pass
    if args.mqtt_host is not None:
        updates["mqtt_host"] = args.mqtt_host
    if args.mqtt_port is not None:
        updates["mqtt_port"] = args.mqtt_port
    if args.mqtt_user is not None:
        updates["mqtt_user"] = args.mqtt_user
    if args.mqtt_pass is not None:
        updates["mqtt_password"] = args.mqtt_pass
    if args.temp_offset is not None:
        updates["temp_offset_c"] = args.temp_offset
    if args.humid_offset is not None:
        updates["humid_offset_pct"] = args.humid_offset
    if args.temp_history_min is not None:
        updates["temp_history_min"] = args.temp_history_min
    if args.humid_history_min is not None:
        updates["humid_history_min"] = args.humid_history_min
    if args.button_mode is not None:
        updates["button_mode"] = args.button_mode
    for i in range(1, 5):
        g = getattr(args, f"btn{i}_gpio")
        n = getattr(args, f"btn{i}_name")
        if g is not None:
            updates[f"btn{i}_gpio"] = g
        if n is not None:
            updates[f"btn{i}_name"] = n
    return updates


def main():
    parser = argparse.ArgumentParser(
        description="Provision or inspect HA E-Ink Tile NVS configuration"
    )
    mode_group = parser.add_mutually_exclusive_group(required=True)
    mode_group.add_argument(
        "--flash-nvs",
        action="store_true",
        help="Build NVS binary image and flash directly to 0x9000 via esptool.py",
    )
    mode_group.add_argument(
        "--read-nvs",
        action="store_true",
        help="Read NVS partition at 0x9000 via esptool.py and print decoded JSON",
    )
    mode_group.add_argument(
        "--serial",
        action="store_true",
        help="Read or update configuration live over USB Serial (115200 baud)",
    )
    mode_group.add_argument(
        "--dump-nvs-bin",
        metavar="FILE",
        help="Write generated 20 KB NVS binary image to FILE without flashing",
    )

    parser.add_argument("--port", help="Serial port (default: auto-detect /dev/ttyACM0)")
    parser.add_argument("--baud", type=int, default=460800, help="esptool baud rate (default: 460800)")
    parser.add_argument("--get", action="store_true", help="With --serial, read current config")
    parser.add_argument(
        "--fresh",
        action="store_true",
        help="With --flash-nvs, start from factory defaults instead of merging existing NVS on flash",
    )
    parser.add_argument(
        "--show-passwords",
        action="store_true",
        help="With --read-nvs, display plaintext passwords instead of masking with ********",
    )

    # Configuration fields
    parser.add_argument("--device-name", help="Home Assistant device name")
    parser.add_argument("--hostname", help="Wi-Fi hostname")
    parser.add_argument("--locale", choices=["de", "en"], help="Display language ('de' or 'en')")
    parser.add_argument(
        "--display-type",
        choices=["auto", "e2266js0c1", "e2290js0f1"],
        help="Display panel type ('auto', 'e2266js0c1', or 'e2290js0f1')",
    )
    parser.add_argument(
        "--flip-display",
        action=argparse.BooleanOptionalAction,
        default=None,
        help="Rotate e-paper display 180 degrees (--flip-display / --no-flip-display)",
    )
    parser.add_argument(
        "--sensor-type",
        choices=["auto", "sht4x", "dht22", "epd"],
        help="Sensor mode ('auto', 'sht4x', 'dht22', or 'epd')",
    )
    parser.add_argument("--ssid", help="Wi-Fi SSID")
    parser.add_argument("--wifi-pass", help="Wi-Fi password")
    parser.add_argument("--mqtt-host", help="MQTT broker hostname or IP")
    parser.add_argument("--mqtt-port", type=int, help="MQTT broker port (default: 1883)")
    parser.add_argument("--mqtt-user", help="MQTT username")
    parser.add_argument("--mqtt-pass", help="MQTT password")
    parser.add_argument("--temp-offset", type=float, help="Temperature offset in °C (e.g. -0.5)")
    parser.add_argument("--humid-offset", type=float, help="Humidity offset in %% (e.g. 15.0)")
    parser.add_argument(
        "--temp-history-min",
        type=int,
        choices=list(ALLOWED_HISTORY_MINUTES),
        help="Temperature sparkline history window in minutes (0=off, 60, 180, 360, 720, 1440)",
    )
    parser.add_argument(
        "--humid-history-min",
        type=int,
        choices=list(ALLOWED_HISTORY_MINUTES),
        help="Humidity sparkline history window in minutes (0=off, 60, 180, 360, 720, 1440)",
    )
    parser.add_argument(
        "--button-mode",
        choices=["gpio", "touch"],
        help="Button input mode: 'gpio' (active-low INPUT_PULLUP) or 'touch' (ESP32 native touchRead)",
    )
    for i in range(1, 5):
        parser.add_argument(
            f"--btn{i}-gpio",
            type=int,
            choices=list(ALL_VALID_BUTTON_GPIOS),
            help=f"Button {i} GPIO (-1 = unused; gpio: 4,16,17,18,19,23,33 | touch: 4,12,32,33)",
        )
        parser.add_argument(f"--btn{i}-name", help=f"Button {i} Home Assistant display name")

    args = parser.parse_args()
    port = detect_serial_port(args.port)
    updates = collect_cli_updates(args)

    if args.dump_nvs_bin:
        cfg = dict(DEFAULT_CONFIG)
        cfg.update(updates)
        blob = build_nvs_partition(cfg)
        with open(args.dump_nvs_bin, "wb") as f:
            f.write(blob)
        print(f"Wrote {len(blob)} bytes NVS image to {args.dump_nvs_bin}")
        print(json.dumps(mask_config_passwords(cfg, args.show_passwords), indent=2))
        return

    if args.read_nvs:
        cfg = read_nvs_from_flash(port, args.baud)
        print(json.dumps(mask_config_passwords(cfg, args.show_passwords), indent=2))
        return

    if args.flash_nvs:
        cfg = dict(DEFAULT_CONFIG)
        if not args.fresh:
            try:
                existing = read_nvs_from_flash(port, args.baud)
                cfg.update(existing)
            except Exception as e:
                print(f"[WARN] Could not read existing NVS ({e}); starting from defaults.")
        cfg.update(updates)
        write_nvs_to_flash(port, args.baud, cfg)
        print("\n[OK] Flashed NVS configuration to 0x9000:")
        print(json.dumps(mask_config_passwords(cfg, args.show_passwords), indent=2))
        return

    if args.serial:
        run_serial_command(port, updates, args.get)
        return


if __name__ == "__main__":
    main()

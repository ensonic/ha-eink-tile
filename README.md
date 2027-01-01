# ha-eink-tile

[![Built with PlatformIO](https://img.shields.io/badge/Built%20with-PlatformIO-E37B0D?style=flat&logo=platformio&logoColor=white)](https://platformio.org/)
[![Built with Google Antigravity](https://img.shields.io/badge/Built%20with-Google%20Antigravity-c61e1e?style=flat&logo=google&logoColor=white)](https://antigravity.google)

ESP32 room climate display & Home Assistant sensor tile driving salvaged **3-color (Black/White/Red) Pervasive Displays e-paper panels** (`E2266JS0C1` 2.66" `296×152` or `E2290JS0F1` 2.90" HR `384×168`, auto-detected via SPI) with automatic sensor detection for **`SHT40`/`SHT41`/`SHT45`**, **`AM2303`/`DHT22`**, or the display's built-in temperature sensor.

![ha-eink-tile e-paper dashboard](docs/display.20261112.jpg)

## Features

- 🎨 **2-Pass Anti-Aliased E-Paper Rendering:**
  - Flicker-free fast differential B/W updates (`~1.1 s`) every minute while preserving the Red titlebar, paired with an automatic hourly full 3-color One-Time Programmable (OTP) factory-waveform refresh (`~17.4 s`).
  - Custom 2-pass waveform Look-Up Tables (LUTs) for 4-level Grayscale and Shades-of-Red anti-aliasing using pre-rasterized 2-bit `Roboto` fonts ([`include/roboto_2bpp.h`](include/roboto_2bpp.h), generated via [`scripts/gen_fonts.py`](scripts/gen_fonts.py)).
- 🌍 **Localized Dashboard (`de` / `en`):** Date, clock, temperature, humidity, comfort-zone smiley, Wi-Fi & Home Assistant status icons (turning **Red** when disconnected), and custom status text pushed from Home Assistant.
- 🌡️ **Multi-Sensor Auto-Detection & Fallback:** Automatically probes **`SHT40`/`SHT41`/`SHT45`** (I²C on `GPIO 21`/`22`) → **`AM2303`/`DHT22`** (`GPIO 32`) → the e-paper panel's built-in `UC8151`-family COG silicon temperature sensor (`0.5 °C` resolution, displaying `N/A` for humidity and omitting the comfort smiley). Can also be pinned manually in the Web UI or via `--sensor-type`.
- 🏠 **Home Assistant MQTT Auto-Discovery:** Automatically registers Temperature, Humidity, Wi-Fi RSSI, Display Refresh button, Display Status Text entity, configurable Pushbuttons (`event` entities + `device_automation` short/long-press triggers), a native **Firmware Update** entity (`Settings → Updates` with 1-click GitHub OTA), and a clickable **Visit** (`configuration_url`) link to the on-device Web UI.
- 🔘 **Up to 4 Optional Buttons (Mechanical or Capacitive Touch):** Configurable via Web UI or CLI (`--button-mode gpio|touch`, with duplicate-pin protection), supporting either active-low pushbuttons (`INPUT_PULLUP` on `4, 16, 17, 18, 19, 23, 33`) or zero-resistor ESP32 native capacitive touch pads/split-pins (`touchRead()` on `4, 12, 32, 33` with auto-calibrating baseline drift tracking), emitting debounced `short_press` and `long_press` (`≥ 600 ms`) MQTT events.
- 🔐 **Zero Hardcoded Secrets & Web OTA:** All Wi-Fi, MQTT, locale, hostname, and sensor calibration settings live in ESP32 NVS (`0x9000`) and survive firmware updates via Web UI OTA (`v1.2.0+`), PlatformIO, or `esptool.py`.
- ❄️ **Low-Heat Power Profile (`v1.4.0+`):** Runs the ESP32 at `80 MHz` with Wi-Fi `MAX_MODEM` sleep, `15 dBm` TX power, and throttled idle polling to reduce enclosure self-heating (~1.1 °C lower at the onboard sensor), automatically boosting to `240 MHz` + `WIFI_PS_NONE` during OTA checks and firmware flashing.
- 🖥️ **Multi-Panel Auto-Detection (`v1.5.0+`):** Safe half-duplex SPI display probe automatically identifies **`E2266JS0C1`** (2.66" BWR, `296×152`, 80-byte `0C` LUTs) and **`E2290JS0F1`** (2.90" HR BWR, `384×168`, 56-byte `0F` LUTs), adapts the responsive dashboard geometry, and reports the detected `<Panel> + <Sensor>` combination dynamically in Home Assistant.
- 📈 **Configurable Anti-Aliased Sparklines (`v1.6.0+` / `v1.7.0+`):** Compact 60-sample trend graphs rendered in 4-level Grayscale AA beside each metric label (with per-sensor time windows from `Off` / `1h` up to `24h` via bucket averaging, a subtle gray dotted lead-in while the buffer fills after boot, and minimum vertical spans of `2.0 °C` / `10 % RH` so steady rooms stay flat) that update silently during fast B/W refreshes.
- 🌐 **Tabbed Web UI with Live SVG Sparklines (`v1.7.0+`):** Organized into **`Live`** (auto-refreshing sensor cards with SVG sparklines & Min/Max stats, connectivity, and system diagnostics), **`Settings`** (auto-selected during First-Time SoftAP setup), and **`Updates`** (GitHub OTA with badge dot + manual `.bin` upload).
- 📖 **Technical Driver Documentation:** See [`docs/display-driver.md`](docs/display-driver.md) for the `E2266JS0C1` register map, 80-byte waveform LUT format, `VCOM_DC` kickback cancellation, 2-pass anti-aliasing, and half-duplex COG temperature readback.

## Display Layouts

The previews below are rendered directly from the real firmware [`src/dashboard.cpp`](src/dashboard.cpp) renderer via [`scripts/render_previews.py`](scripts/render_previews.py):

| 2.66" BWR (`E2266JS0C1`, `296×152`, `de`, comfort OK) | 2.90" HR BWR (`E2290JS0F1`, `384×168`, `en`, dry-air alert + OTA badge) |
| :---: | :---: |
| ![2.66 inch display layout preview](docs/preview_26.png) | ![2.90 inch display layout preview](docs/preview_29.png) |

## Hardware

- **[Waveshare E-Paper ESP32 Driver Board](https://www.waveshare.com/wiki/E-Paper_ESP32_Driver_Board)**
  - Set the onboard **`A/B` display current-sense switch to `A`** (`0.47 Ω`, required by the `E2266JS0C1` booster circuit).
  - Connects directly via the onboard 24-pin FPC connector (`SCK=13`, `MOSI=14`, `CS=15`, `BUSY=25`, `RST=26`, `DC=27`).
- **3-Color BWR E-Paper Panel (auto-detected via SPI, or selectable in Web UI / CLI):**
  - **2.66" BWR (`Pervasive Displays E2266JS0C1` / `SE2266JS0C1`, `152×296`)** — salvaged from a *VUSION 2.6 BWR GU440 (EDG2-0260-A)* shelf label
  - **2.90" High-Res BWR (`Pervasive Displays E2290JS0F1` / `SE2290JS0F1`, `168×384`)** — salvaged from a *VUSION 2.9 BWR* shelf label
- **Temperature & Humidity Sensor (optional — auto-detected):**
  - **Sensirion `SHT40` / `SHT41` / `SHT45`** I²C breakout *(recommended)*
  - **or `AM2303` / `DHT22`** 1-Wire sensor
  - **or none** *(uses the display's built-in COG temperature sensor)*

### Sensor Wiring

#### Option A: `SHT40` / `SHT41` / `SHT45` (I²C, Recommended)

| `SHT4x` Breakout Pin | Waveshare ESP32 Board | Notes |
| :--- | :--- | :--- |
| `VIN` | `3V3` | `3.3 V` supply |
| `GND` | `GND` | Ground |
| `SDA` | `GPIO 21` | `I2C_SDA_PIN` in [`include/config.h`](include/config.h) (address `0x44` / `0x45`) |
| `SCL` | `GPIO 22` | `I2C_SCL_PIN` in [`include/config.h`](include/config.h) |

#### Option B: `AM2303` / `DHT22` (1-Wire)

| `AM2303` / `DHT22` Pin | Waveshare ESP32 Board | Notes |
| :--- | :--- | :--- |
| `VCC` (`+`) | `5V` (`VIN`) | `5 V` supply *(use `3V3` instead if using a 3-pin breakout board that has an onboard pull-up to `VCC`)* |
| `DATA` (`OUT`) | `GPIO 32` | Configured via `DHT_PIN` in [`include/config.h`](include/config.h); uses the ESP32 internal `3.3 V` pull-up (no external pull-up required on short wires) |
| `GND` (`-`) | `GND` | Ground |

*(Avoid ESP32 input-only pins `34, 35, 36, 39` and e-paper SPI/control pins `13, 14, 15, 25, 26, 27`.)*

### Optional Buttons (Up to 4 — Mechanical or Capacitive Touch)

Select the input mode in the Web UI (`Buttons` card) or via `--button-mode gpio|touch` and `--btn1-gpio`..`--btn4-gpio` in [`scripts/configure.py`](scripts/configure.py):

- **Mechanical Pushbuttons (`button_mode = gpio`, default):** Wire each momentary switch between one of the safe `INPUT_PULLUP`-capable GPIOs (**`4, 16, 17, 18, 19, 23, 33`**) and **`GND`** (no external pull-up resistors needed).
- **Capacitive Touch Pads / Split-Pins (`button_mode = touch`):** Uses the ESP32's built-in hardware touch peripheral (`touchRead()`) with **zero external resistors or libraries** — wire 1 lead directly from each touch pad/split-pin to **`GPIO 4 (T0)`**, **`GPIO 12 (T5)`**, **`GPIO 32 (T9)`**, or **`GPIO 33 (T8)`**. *(Note: `GPIO 2 (T2)` is hardware-loaded on the Waveshare board; `GPIO 32` automatically disables DHT22 polling when assigned as a button; `GPIO 12` is safe with a floating pad that has no pull-up to `3.3 V`.)*
  - Baseline capacitance auto-calibrates on boot/reconfig and slowly tracks ambient drift; touch sampling pauses during e-paper refreshes to prevent booster noise.

- Each enabled button publishes non-retained `{"event_type":"short_press"}` or `{"event_type":"long_press"}` (`≥ 600 ms`) events to `<device_id>/btn/<1..4>/event`.
- Home Assistant automatically discovers both an **`event`** entity (visible on the Device Page) and native **`device_automation`** triggers (*short pressed* / *long pressed*). Setting a button back to `Unused` clears its discovery topics automatically.

## Building & Flashing

Built with [PlatformIO](https://platformio.org/). All three flashing methods preserve your NVS configuration at `0x9000`:

### 1. Build & Flash via PlatformIO (USB)
```bash
# Build only -> produces .pio/build/esp32dev/firmware.bin
pio run

# Build and upload over USB (/dev/ttyACM0)
pio run -t upload
```

### 2. Over-the-Air (OTA) Update via Home Assistant, Web UI, or `curl` (`v1.2.0+`)
Once a tile is running `v1.2.0` or newer, future updates require no USB cable:
- **Home Assistant (`v1.3.0+`):** Tiles automatically check GitHub Releases every 12 hours, display a red update icon in the footer when a newer version is published, and appear in **Settings → Updates** for 1-click installation.
- **Browser:** Open `http://<device-ip>/` (or `http://<hostname>.local/`), scroll to **Firmware Update (OTA)**, and either click **Check Updates / Install** (`v1.3.0+`) or upload `.pio/build/esp32dev/firmware.bin` manually.
- **CLI (`curl`):**
  ```bash
  curl -F "firmware=@.pio/build/esp32dev/firmware.bin" http://<device-ip>/api/ota
  ```

### 3. Flash Pre-Built `firmware.bin` via `esptool.py` (Another Computer, No PlatformIO)
To upgrade an already-flashed tile from another machine that only has `esptool.py` (no PlatformIO toolchain needed), copy `.pio/build/esp32dev/firmware.bin` and flash it directly to `app0` (`0x10000`):

```bash
# Flash firmware.bin to app0 (preserves bootloader, partition table, and NVS at 0x9000)
esptool.py --chip esp32 --port /dev/ttyACM0 --baud 460800 \
  write_flash -z --flash_mode dio --flash_freq 40m --flash_size 4MB \
  0x10000 firmware.bin
```

*(If the board previously booted an OTA update from `app1`, first reset `otadata` so the bootloader selects `app0` without touching NVS: `esptool.py --chip esp32 --port /dev/ttyACM0 erase_region 0xe000 0x2000`. Note: brand-new blank ESP32 boards should be flashed once with `pio run -t upload` so the bootloader at `0x1000` and partition table at `0x8000` are installed.)*

## Configuration & Provisioning

All credentials and device settings are stored in ESP32 Non-Volatile Storage (NVS, namespace `eink_tile`) at flash offset `0x9000` and survive firmware updates:

1. **CLI / `esptool.py` Direct NVS Flash (no phone AP switching needed):**
   ```bash
   ./scripts/configure.py --flash-nvs \
     --ssid "YourWiFi" --wifi-pass "YourPassword" \
     --hostname "ha-eink-tile-1" --locale de \
     --mqtt-host "YourMqttServer" --mqtt-port 1883 \
     --mqtt-user "mqtt-user" --mqtt-pass "YourMqttPassword"
   ```
2. **Inspect NVS or Update Live via USB Serial (`/dev/ttyACM0`):**
   ```bash
   # Read & decode NVS partition directly via esptool.py
   ./scripts/configure.py --read-nvs

   # Read or update single settings live over Serial without rebooting
   ./scripts/configure.py --serial --get
   ./scripts/configure.py --serial --locale en --humid-offset 15.0
   ```
3. **Web UI & First-Time SoftAP:**
   - When connected to Wi-Fi, open `http://<device-ip>/` in any browser (or click **Visit** on the device page in Home Assistant).
   - On an unconfigured device (or if Wi-Fi is unreachable at boot), the ESP32 starts an open AP named `HA-EINK-TILE-XXXX` and displays `AP: HA-EINK-TILE-XXXX | 192.168.4.1` on the e-paper status bar. Connect and browse to `http://192.168.4.1/`.

## Acknowledgments

Developed with the assistance of [Google Antigravity](https://antigravity.google).

## License & Disclaimer

Licensed under the [MIT License](LICENSE.md) (with pre-rasterized `Roboto` font bitmaps under Apache License 2.0; see [`NOTICE.md`](NOTICE.md)).

*Product and brand names mentioned in hardware compatibility notes (such as Waveshare, Pervasive Displays, and VUSION) are trademarks of their respective owners; this project is independent and not affiliated with or endorsed by them.*

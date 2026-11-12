# E2266JS0C1 Display Driver & Waveform Reference

Technical reference for the custom non-blocking e-paper driver in [`include/epd_e2266js0c1.h`](../include/epd_e2266js0c1.h) and [`src/epd_e2266js0c1.cpp`](../src/epd_e2266js0c1.cpp).

---

## 1. Panel Identification & Why Generic Libraries Fail

- **Panel Model:** `Pervasive Displays E2266JS0C1` (labeled `SE2266JS0C1` on panels salvaged from *VUSION 2.6 BWR GU440 / EDG2-0260-A* electronic shelf labels).
- **Physical Geometry:** `152 × 296` pixels (Portrait), 3-color Spectra **Black / White / Red (BWR)** (`5624` bytes per 1-bit plane).
- **Logical Geometry in Firmware:** `296 × 152` pixels (Landscape).
- **Chip-on-Glass (`COG`) Controller:** Internal Timing Controller (`iTC`) from the **UltraChip `UC8151` family** (`REV 0x70 = 0x00 0x01`).

### Why `GxEPD2` & Waveshare `epd2in66b` Do Not Work Out-of-the-Box

1. **Different Controller Family:** Waveshare's 2.66" B examples (`epd2in66b`) and `GxEPD2`'s 2.66"/2.9" 3-color classes target **Solomon Systech `SSD1680`** controllers (`0x11`, `0x44`, `0x45`, `0x24`, `0x26`, `0x20`).
2. **One-Time Programmable (OTP) Memory Waveform Activation Sequence:** Each panel stores factory-calibrated driving voltages and waveform Look-Up Tables (LUTs) in internal **OTP** memory on the COG die. Even generic `UC8151`/`IL0373` classes do not issue the `E2266JS0C1` temperature-table activation (`0xE5` → `0xE0 = 0x02`) and 2-byte Panel Setting Register (`0x00` → `{0xCF, 0x8D}`) required to load those OTP tables before streaming frame buffers.
3. **Waveshare ESP32 Board Custom SPI Routing:** The [Waveshare E-Paper ESP32 Driver Board](https://www.waveshare.com/wiki/E-Paper_ESP32_Driver_Board) wires the 24-pin FPC connector to non-default ESP32 GPIOs (`SCK=13`, `MOSI=14`), so `SPI.begin(13, -1, 14, -1)` must be called explicitly instead of `SPI.begin()`.

---

## 2. Electrical Interface & Pin Mapping

All 24 FPC pins of the `E2266JS0C1` match the Waveshare E-Paper ESP32 Driver Board 1-to-1 when the onboard current-sense switch is set to **`A`**:

| ESP32 GPIO | Signal | FPC Pin | Direction | Notes |
| :--- | :--- | :--- | :--- | :--- |
| `GPIO 13` | `SCK` (`SCL`) | Pin 13 | Host → EPD | SPI Mode 0 (`CPOL=0, CPHA=0`), up to `4 MHz` |
| `GPIO 14` | `MOSI` (`SDA`) | Pin 14 | Bidirectional | Write in hardware SPI; half-duplex `INPUT_PULLUP` for COG register readback |
| `GPIO 15` | `CS#` | Pin 12 | Host → EPD | Active `LOW` |
| `GPIO 27` | `D/C#` | Pin 11 | Host → EPD | `LOW` = Command index, `HIGH` = Data parameter |
| `GPIO 26` | `RST#` (`RES`) | Pin 10 | Host → EPD | Active `LOW` hardware reset (`5 ms HIGH → 10 ms LOW → 5 ms HIGH`) |
| `GPIO 25` | `BUSY` | Pin 9 | EPD → Host | **Active `LOW`** (`LOW` = COG busy / DC-DC or ADC active, `HIGH` = idle/ready) |
| Switch **`A`** | `RESE` | Pin 3 | Booster sense | Selects **`0.47 Ω`** sense resistor required by the `E2266JS0C1` inductive boost circuit |

---

## 3. Frame Buffer Geometry & Coordinate Mapping

Each bit-plane (`0x10 = DTM1` and `0x13 = DTM2`) is `152 × 296 / 8 = 5624` bytes (`19` bytes per physical 152-pixel row × `296` rows). To expose a natural `296 × 152` landscape canvas (`x ∈ [0..295]` left-to-right, `y ∈ [0..151]` top-to-bottom):

```cpp
int      physY   = (152 - 1) - y;                 // 0..151
uint32_t z       = (uint32_t)x * 19 + (physY >> 3);
uint8_t  bitMask = 1 << (7 - (physY & 7));
```

---

## 4. Command & Register Summary

| Cmd | Name | Bytes | Role in Driver |
| :--- | :--- | :--- | :--- |
| `0x00` | `PSR` (Panel Setting) | `1–2` | `{0x0E}` = Soft Reset; `{0xCF, 0x8D}` = Full 3-color BWR from OTP LUT; `{0xFF, 0x8D}` = 4-state `KW` mode using Register LUTs (`0x20..0x24`) |
| `0x02` | `POF` (Power Off) | `0` | Turns off high-voltage DC/DC charge pumps (`VDH`/`VDL`/`VDHR`); wait for `BUSY == HIGH` |
| `0x04` | `PON` (Power On) | `0` | Starts DC/DC charge pumps and loads OTP power registers; wait for `BUSY == HIGH` |
| `0x10` | `DTM1` (Data Plane 1) | `5624` | Full OTP mode: **Black** plane (`1` = Black). Register LUT mode: state bit `b10` |
| `0x12` | `DRF` (Display Refresh) | `0` | Executes active waveform LUT; holds `BUSY == LOW` until complete |
| `0x13` | `DTM2` (Data Plane 2) | `5624` | Full OTP mode: **Red** plane (`1` = Red). Register LUT mode: state bit `b13` |
| `0x20` | `LUTC` (VCOM LUT) | `80` | Custom `VCOM` waveform table (`10` rows × `8` bytes) |
| `0x21..0x24` | `LUTWW` / `LUTBW` / `LUTWB` / `LUTBB` | `80` ea | Custom pixel waveform tables indexed by `(b10, b13)` = `(0,0)`, `(1,0)`, `(0,1)`, `(1,1)` |
| `0x40` | `TSC` (Temp Sensor Read) | Read `2` | Triggers on-die ADC (`~20.8 ms` `BUSY == LOW`) and shifts out 9-bit `0.5 °C` signed temperature |
| `0x41` | `TSE` (Temp Sensor Enable) | `1` | `0x00` selects internal on-die silicon temperature sensor (`0 °C` offset) |
| `0x50` | `CDI` (VCOM/Data Interval) | `1` | `0x27` before writing register-LUT planes, `0x07` before refresh (floating border hold) |
| `0x70` / `0x71` | `REV` / `FLG` | Read `2`/`1` | Chip revision (`0x00 0x01`) and status flags (`0x13`) |
| `0x82` | `VDCS` (`VCOM_DC`) | `1` | Written **after** `0x04` (`PON`) completes: `0x0C` (`-0.70 V`) cancels TFT gate-drain kickback |
| `0xA2` | `ROTP` (Read OTP) | Read `N` | Reads factory OTP waveform and voltage tables |
| `0xE0` | `TSSET` Activate | `1` | `0x02` latches the host-supplied temperature written to `0xE5` |
| `0xE5` | `TSSET` Value | `1` | Ambient panel temperature in `°C` (`0..40`, integer) for OTP voltage/LUT selection |

---

## 5. Custom 80-Byte Waveform LUT Format (`0x20..0x24`)

Verified directly from OTP (`0xA2`), each LUT register (`0x20..0x24`) holds **10 groups (rows) of 8 bytes** (`80` bytes total; unused trailing rows are zero-filled):

```text
Byte:   0      1      2     3      4       5     6      7
      [ RP | Level | T0  | T1  | SR_AB |  T2  | T3  | SR_CD ]
```

- **`RP`:** Outer repeat count for the entire 4-phase row (`1..255`, `0` = end of table).
- **`Level`:** 2-bit voltage selectors for phases `0..3` packed MSB-first: `[ V0(7:6) | V1(5:4) | V2(3:2) | V3(1:0) ]`:
  - `00` = `0 V` (`VSS` passive hold)
  - `01` = `VDH` (`+15 V`, drives **Black** particles up)
  - `10` = `VDL` (`-15 V`, drives **White** particles up)
  - *(Note: In `PSR = {0xFF, 0x8D}` 4-state `KW` register-LUT mode, `11` (`VDHR`) is internally disconnected (`0 V`).)*
- **`T0`, `T1`, `T2`, `T3`:** Duration in frames for phases `A`, `B`, `C`, `D`.
- **`SR_AB`, `SR_CD`:** Sub-repeat counts for `(T0, T1)` and `(T2, T3)`.

---

## 6. Three-Mode Refresh Architecture

### Mode 1: Full 3-Color OTP Refresh (`~17.4 s`)

Used at boot, once per hour on the hour, or whenever **Red** artwork changes (date string or comfort smiley mood):

1. Write ambient temperature (`0xE5`, `0xE0 = 0x02`) and set `PSR = {0xCF, 0x8D}`.
2. Stream 1-bit `_blackBuf` to `0x10` and `_redBuf` to `0x13`.
3. Run `0x04` (`PON`) → `0x12` (`DRF`) → `0x02` (`POF`).

### Mode 2: Flicker-Free Fast Differential B/W Refresh (`~0.7 s`)

Used every minute when only Black/White/Gray pixels (such as the clock or sensor digits) change, **without flashing the screen or disturbing the Red titlebar**:

- **Kickback Cancellation (`0x82 = 0x0C`):** On a TFT backplane, gate turn-off capacitance pulls pixel electrodes slightly negative every frame. Writing `VCOM_DC = 0x0C` (`-0.70 V`) *after* `0x04` (`PON`) finishes loading OTP power settings matches VCOM to that kickback voltage so `0 V`-held **Red** and **White** pixels experience **zero net DC drift** across dozens of consecutive fast updates.
- **4-State `(b10, b13)` Mapping (`PSR = {0xFF, 0x8D}`):**
  - `(0, 0)` → **`0x21` (`Hold`):** `0 V` for `30` frames — leaves unchanged White, unchanged Gray AA, and **all Red pixels** completely undisturbed.
  - `(1, 0)` → **`0x22` (`B → W`):** `28` frames `VDL` (`-15 V`) — erases old Black (or changed Gray AA) cleanly to White.
  - `(0, 1)` → **`0x23` (`W → B`):** `22` frames `VDH` (`+15 V`) — drives crisp new Black pixels.
  - `(1, 1)` → **`0x24` (`B → B Keeper`):** `28` frames `0 V` + `2` frames `VDH` (`+15 V`) — keeps unchanged Black crisp without over-darkening or blooming.

### Mode 3: Automatic Pass-2 Grayscale & Shades-of-Red Anti-Aliasing (`~0.35 s`)

Whenever the frame contains sub-pixel anti-aliasing tones (`_needsAaPass2`), the state machine automatically chains a short `12`-frame (`~350 ms`) shaping pass (`PSR = {0xFF, 0x8D}`, `VCOM_DC = 0x0C`) right after Pass 1 powers off:

| `EpdTone` | `(b10, b13)` | LUT Slot | Pulse | On White Pass-1 Pixel | On Red Pass-1 Pixel |
| :--- | :--- | :--- | :--- | :--- | :--- |
| `TONE_NONE` (`0`) | `(0, 0)` | `0x21` | `12f 0 V` | Solid White / Solid Black untouched | Solid Red untouched |
| `TONE_GRAY_LIGHT` / `TONE_RED_DARK` (`1`) | `(1, 0)` | `0x22` | `3f VDH (+15 V)` + `9f 0 V` | **Light Gray** outer AA fringe | **Dark Red / Burgundy** |
| `TONE_GRAY_DARK` (`2`) | `(0, 1)` | `0x23` | `7f VDH (+15 V)` + `5f 0 V` | **Dark Gray** inner AA edge | *(unused)* |
| `TONE_RED_LIGHT` (`3`) | `(1, 1)` | `0x24` | `4f VDL (-15 V)` + `8f 0 V` | *(unused)* | **Light Red / Pink** AA fringe (pulls White into Red) |

- **Differential AA Protection:** After a Fast B/W Pass 1, `_activeAa10`/`13` are masked to *only* pixels whose Black or AA state changed (`changed & ~_redBuf`), so static anti-aliased icons, labels, and Red titlebar edges are never pulsed twice.
- **2bpp Font Pipeline:** [`scripts/gen_fonts.py`](../scripts/gen_fonts.py) rasterizes system `Roboto` TrueType fonts via FreeType/Pillow into packed 2-bit-per-pixel bitmaps in [`include/roboto_2bpp.h`](../include/roboto_2bpp.h), mapping coverage `1..3` onto `TONE_GRAY_LIGHT`, `TONE_GRAY_DARK`, and solid Black (or `TONE_RED_LIGHT` + solid White cutouts on the Red titlebar).

---

## 7. On-Die COG Temperature Sensor (`readInternalTemperatureC`)

Although undocumented in the panel's summary datasheet, the `UC8151`-family COG includes an internal silicon temperature sensor used as a fallback when no external `AM2303`/`DHT22` sensor is attached:

1. Ensure `_state == STATE_IDLE`, release ESP32 hardware SPI (`SPI.end()`), reset the COG, and send Soft Reset (`0x00, 0x0E`). *(High-voltage `0x04` `PON` is **not** required, so the screen image is completely untouched.)*
2. Write `0x41, 0x00` (`TSE` = internal sensor, `0 °C` offset).
3. Send command `0x40` (`TSC`). The COG pulls `BUSY` `LOW` for **`~20.8 ms`** while performing an on-die ADC conversion.
4. Once `BUSY` returns `HIGH`, switch `GPIO 14` (`SDA`) to `INPUT_PULLUP`, set `D/C = HIGH`, and clock out **2 bytes** (`b0`, `b1`) with `CS#` framed around each byte:
   - `b0` (`int8_t`): Signed integer temperature in `°C` (`TS[8:1]`).
   - `b1[7]`: `0.5 °C` fractional bit (`TS[0]`).
   - $\text{Temperature (°C)} = \frac{(\text{int8\_t}(b_0) \ll 1) \mid (b_1 \gg 7)}{2.0}$
5. Restore `GPIO 14` to `OUTPUT` and re-attach hardware SPI (`SPI.begin(13, -1, 14, -1)`).

---

## 8. Non-Blocking Driver State Machine

`EpdE2266JS0C1::loop()` advances refreshes asynchronously in `< 1 ms` per iteration so the HTTP configuration portal, Captive Portal DNS, and MQTT client remain responsive throughout `17 s` full refreshes:

```mermaid
stateDiagram-v2
    [*] --> STATE_IDLE
    STATE_IDLE --> STATE_POST_RESET_WAIT : startUpdate()
    STATE_POST_RESET_WAIT --> STATE_POST_SOFTRESET_WAIT : BUSY == HIGH -> 0x00, 0x0E
    STATE_POST_SOFTRESET_WAIT --> STATE_POST_POWERON_WAIT : Load OTP/LUTs + Planes -> 0x04 (PON)
    STATE_POST_POWERON_WAIT --> STATE_REFRESHING_WAIT : BUSY == HIGH -> [0x82=0x0C] -> 0x12 (DRF)
    STATE_REFRESHING_WAIT --> STATE_POST_POWEROFF_WAIT : BUSY == HIGH -> 0x02 (POF)
    STATE_POST_POWEROFF_WAIT --> STATE_PRE_AAPASS2_WAIT : !_inAaPass2 && _needsAaPass2
    STATE_POST_POWEROFF_WAIT --> STATE_IDLE : Done
    STATE_PRE_AAPASS2_WAIT --> STATE_POST_RESET_WAIT : 80 ms settle -> Pass-2 AA LUT
```

## General Idea
* Material: **PETG** (better elastic flex & fatigue resistance for snap-fits and display spring bars, plus higher heat tolerance near the ESP32)
* 2 orthogonal U-shaped parts to form the enclosure:
  * **Back U** (`Back + Left + Right` walls): holds ESP32 driver board, SHT41 sensor breakout, and full-depth thermal baffle
  * **Front U** (`Front + Top + Bottom` walls): holds the e-paper display pocket, 4× split-pin capacitive touch slot pairs, USB-C cutout, and top/bottom vents
* Print-friendly with zero supports: Front prints face-down; Back prints back-down.

## Hardware Placement & Dimensions
* **Waveshare ESP32 E-Paper Driver Board** (mounted vertically on the left side, chip side facing `-X` left wall across `6.6 mm` open cavity, 2× yellow-base pin header rows facing `+X` inward, USB-C down, 24-pin FPC front-lower):
  * Board size: **`48.3 × 29.5 mm`** caliper-verified (`1.6 mm` PCB, `5–6 mm` total stack → `~4.4 mm` chips on `-X` side; sits **flush to the back plate** in a full-length `1.8 mm` `+X` back guide rail + `-X` outer end tabs + asymmetric front-edge corner cradles + top/bottom snap barbs — **zero** middle ribs touching any chips, strictly clear of the `2.0 mm` yellow header bases!)
  * USB-C socket: fully centered on the `29.5 mm` bottom edge (`14.75 mm` from front/back PCB edges, non-protruding, on `-X` chip face)
  * Extra `~9 mm` clearance in front of the board for gentle FPC fold → outer enclosure depth `~42 mm` (`2.2` back + `30` ESP32 + `9` FPC/glass + `1.0` front bezel)
* **SHT41 Temperature & Humidity Breakout** (mounted vertically on the inner right wall, chip + 2× `6 × 3 mm` JST-SH connectors facing outward right into the right-side intake vents, 4-pin header inward near the back plate):
  * Board size: `25 × 18.5 mm` (`25 mm` tall Y × `18.5 mm` deep Z) on 4× M2.5 horizontal standoffs (`20.32 × 12.7 mm` centers, `3.6 mm` tall to clear the `3.0 mm` JST-SH connectors; lower pair has solid `45°` downward gussets, upper pair has clean cylinders with `0.5 mm` snap-off break-away support fins)
  * Separated from the ESP32 chamber by a **removable slide-in thermal baffle plate** (`enclosure_26_baffle.stl`, sliding into a low split guide groove on the back plate for unobstructed screwdriver access to the SHT41) with an open `12 × 6.5 mm` rear U-notch straddling the 4 I²C wires (adjustable `baffle_wire_notch_z`, easy to seal with tape)
* **2.66" BWR E-Paper Display (`E2266JS0C1`)** (mounted in front panel pocket):
  * Glass outline: `72 × 36.5 × 0.9 mm` (datasheet: `71.82 × 36.3 × 0.9 mm`)
  * Active screen area: `60.1 × 30.7 mm`
  * Non-display borders: `2 mm` top, bottom, and right; `8.5 mm` on the left (FPC cable side, `16 mm` wide ribbon fully centered)
  * Front bezel thinned to `1.0 mm` inside the recessed glass pocket (with deep centered FPC exit channel extending toward the ESP32) so the display sits close to the front surface
  * Held gently flat by 2× tool-free clip-in arched PETG spring bars (`enclosure_26_retainer.stl`) engaging bottom L-pockets + top snap-hooks on the inner front cover
* **Capacitive Touch Buttons** (4× silver split-pins directly on the front panel — zero resistors, zero protoboard!):
  * Wired directly to ESP32 native hardware touch pins `GPIO 4 (T0)`, `GPIO 12 (T5)`, `GPIO 32 (T9)`, `GPIO 33 (T8)` (verified on both PC USB and wall USB-C PSU)
  * Mounted `octacon`-style: 2× `3.5 × 0.6 mm` through-slots spaced `8.0 mm` apart vertically (`btn_row_y ± 4.0 mm`), legs folded inward toward center on the inside of the front plate
  * Spaced `2 left, 2 right` (`14 mm` pair pitch, `16 mm` center gap → `X = 30, 44, 60, 74 mm`), dead-center over the active display with all 4 pins clear to the left of the thermal baffle (`X = 77.3 mm`)

## Front Part (`enclosure_26_front.stl`)
* Display window cutout (`60.1 × 30.7 mm`) + recessed `1.0 mm` bezel glass pocket (`72.6 × 37.1 mm`) with deep centered `16 mm` FPC exit channel on the left and clip hooks for the 2× PETG retainer spring bars
* 4× split-pin capacitive touch slot pairs (`3.5 × 0.6 mm`, `8.0 mm` apart) centered above the display
* USB-C port cutout on the bottom wall + bottom-right intake vent slots under the SHT41 chamber + 2× rear-bottom screwdriver pry notches
* Exhaust vent slots on the top-left directly above the ESP32

## Back Part (`enclosure_26_back.stl`)
* Left side: Case-A drop-in 4-corner mount for the ESP32 driver board (zero middle ribs, `6.6 mm` open chip cavity toward `-X` wall, bridged `45°` arch over USB-C) + upper-left vent slots beside the ESP32-WROOM module
* Right side: 4× M2.5 side-wall standoffs (`3.6 mm` tall; lower pair `45°` gusseted, upper pair clean cylinders with `0.5 mm` snap-off break-away fins clearing the `6 × 3 mm` JST-SH connectors) + 3× centered intake vent slots right over the sensor chip + low back-plate guide groove for the slide-in thermal baffle (`enclosure_26_baffle.stl`)
* Rear face: 2× wall-mount keyhole cutouts (`36 mm` spacing, clear of baffle) and 4× internal asymmetric PETG snap-fit catch lugs for the front U-cover

## Measurements Checklist
- [x] **ESP32 USB-C port:** centered on the `30 mm` board side (`15 mm` from edges); rounded stadium cutout (`11.6 × 6.2 mm`) with `1.6 mm` solid collar on the left wall edge
- [x] **ESP32 board clearances:** `1.6 mm` PCB, `5–6 mm` total height from underside to tallest SMD part (measured); Case-A mount (chips facing `-X` across `6.6 mm` open cavity, headers facing `+X` inward)
- [x] **E-Paper FPC cable:** `16 mm` wide, fully centered along the left edge (measured); using the included `29 cm` FPC extension neatly tucked inside so the enclosure opens/closes easily (can swap to a shorter `5–10 cm` FPC extension later)
- [x] **Touch buttons:** 4× silver split-pins using proven `octacon` slot geometry (`3.5 × 0.6 mm`, `8.0 mm` apart) — verified on `GPIO 4, 12, 32, 33` with wall USB PSU
- [x] **SHT41 breakout:** verified `12.7 × 20.32 mm` (`0.50" × 0.80"`) M2.5 hole center-to-center spacing (`15.3 × 22.8 mm` inside-jaw outer-edge span minus `~2.5 mm` hole diameter)

## Open Design Decisions
- [x] **Material:** **PETG**
- [x] **Front ↔ Back fastening:** Integral 4-corner `45°` PETG snap-fit nubs + rear-bottom flat-screwdriver pry notches (plus `enclosure_26_test-snap.stl` corner calibration preset)
- [x] **Buttons:** 4× silver split-pin capacitive touch pads using ESP32 native `touchRead()` (eliminates protoboard, mechanical switches, U-fingers, and button standoffs)
- [ ] **FPC & touch wire serviceability:** confirm comfortable wire length / connector (e.g., 4-pin Dupont header on the touch wires) so Front U can open cleanly from Back U

/* Parametric 2-part U-shell enclosure for ha-eink-tile (2.66" E2266JS0C1 + SHT41)
 *
 * Layout (looking at the front face, +X = right, +Y = up, +Z = toward front):
 *   - Back U  (part=2): Back face + Left wall + Right wall
 *       * Left:  Case-A drop-in 4-corner mount for Waveshare ESP32 Driver Board (chips facing -X left wall, headers +X inward) + upper vents
 *       * Right: 4x M2.5 side-wall standoffs (break-away fins on upper pair clearing JST-SH connectors) for vertical SHT41 + baffle groove
 *       * Rear:  optional keyhole wall-mount slots + 4x internal snap-fit catch lugs
 *   - Front U (part=1): Front face + Top wall + Bottom wall
 *       * Lower: thinned 1.0 mm bezel pocket + centered 16 mm FPC ramp + active window for E2266JS0C1
 *       * Upper: 4x split-pin capacitive touch slot pairs (octacon style: 3.5 x 0.6 mm, 8 mm apart)
 *       * Bottom: USB-C cutout + bottom-right SHT41 intake vents + rear pry notches
 *       * Top:    ESP32 exhaust vents
 *   - Display Retainer (part=3): 2x clip-in arched PETG spring bars holding the 0.9 mm glass panel flat
 *   - Thermal Baffle (part=5): removable slide-in divider plate with U-notch for SHT41 I2C wires
 *
 * Shared hardware/geometry primitives live in enclosure_common.scad.
 */

use <enclosure_common.scad>

/* [ Print Selection ] */
part = 0; // [0:Assembly Preview, 1:Front Cover (U), 2:Back Shell (U), 3:Display Retainer, 4:Snap-Fit Test Slice, 5:Thermal Baffle Plate, 6:All Parts Print Plate]
// Show translucent hardware mockups in Assembly Preview
show_hardware = true;
// Explode front cover forward in Assembly Preview (mm)
explode_z = 0; // [0:1:40]

/* [ Enclosure Dimensions ] */
// Outer width (X)
enc_w = 104; // [85:1:140]
// Outer height (Y)
enc_h = 72; // [60:1:100]
// Outer depth (Z) — >= 30 (ESP32) + 5 (FPC fold) + 1 (EPD) + 2*wall
enc_d = 42; // [36:1:55]
// Main shell wall thickness
wall = 2.2; // [1.6:0.2:4.0]
// Outer corner rounding radius (XY)
corner_r = 3.0; // [0:0.5:8]
// Clearance for mating parts / rails
clearance = 0.3; // [0.1:0.05:0.6]

/* [ E-Paper Display (E2266JS0C1) ] */
// Glass panel outline width & height (datasheet: 71.82 x 36.3 x 0.9 mm)
epd_w = 72.0;
epd_h = 36.5;
epd_t = 0.9;
// Active display window size
epd_vis_w = 60.1;
epd_vis_h = 30.7;
// Non-display glass borders (left = FPC exit side)
epd_border_left   = 8.5;
epd_border_right  = 2.0;
epd_border_bottom = 2.0;
epd_border_top    = 2.0;
// Thinned front bezel thickness directly in front of the display glass (1.0 mm = 5 layers at 0.2 mm)
epd_bezel_t = 1.0; // [0.6:0.2:1.8]
// FPC ribbon width exiting centered on the left edge of the display glass (16 mm measured)
epd_fpc_w   = 16.0; // [10:0.5:24]
// Gentle PETG spring bar preload deflection against back of display glass (mm)
retainer_preload = 1.2; // [0.0:0.1:2.0]
// Horizontal fine-tune shift of the active display window from enclosure center (0 = dead center)
epd_center_shift_x = 0.0; // [-10:0.5:10]
// Vertical offset of display glass from inner bottom wall
epd_offset_y = 3.5; // [1:0.5:15]

/* [ Capacitive Touch Split-Pins (4x, octacon style) ] */
// Split-pin leg slot width & thickness (proven values from octacon/3d/v2/front.scad)
touch_slot_w       = 3.5; // [2.5:0.1:5.0]
touch_slot_t       = 0.6; // [0.4:0.1:1.2]
// Center-to-center spacing between the two leg slots of each split-pin (legs fold inward toward center)
touch_slot_spacing = 8.0; // [5.0:0.5:12.0]
// Center-to-center spacing within each left/right button pair, and center gap between pairs
// (14 & 16 mm -> X = 30, 44, 60, 74 mm: dead-center over display & all 4 stay left of the thermal baffle)
btn_pair_pitch     = 14.0; // [10:0.5:20]
btn_center_gap     = 16.0; // [10:1:30]

/* [ ESP32 Driver Board (Left Side, Vertical — Chip Side Facing Left Wall, Headers Inward) ] */
// Board outline (48.3 mm tall Y, 29.5 mm deep Z, 1.6 mm PCB, 5-6 mm total stack incl. tallest SMD — caliper-verified)
esp_h       = 48.3;
esp_d       = 29.5;
esp_pcb_t   = 1.6;
esp_total_t = 6.0; // Underside of PCB to tallest SMD part (5-6 mm measured -> ~4.4 mm chips on -X side)
// Clear air gap from inner left wall to -X (chip) face of ESP32 PCB (clears 4.4 mm chips + leaves 1.6 mm printable collar beside USB-C)
esp_chip_gap  = 6.6; // [4.5:0.2:8.5]
// Distance from inner back wall to back edge of ESP32 PCB (0 = flush on back plate for max front FPC curve room)
esp_back_gap  = 0.0; // [0.0:0.5:6.0]
// USB-C stadium cutout on bottom wall (fully centered on 29.5 mm board edge, non-protruding socket on -X chip face)
usb_cut_w     = 6.2;   // [5.0:0.2:10.0]
usb_cut_d     = 11.6;  // [10.0:0.2:16.0]
usb_center_z  = 14.75; // [8:0.25:28]

/* [ SHT41 Sensor Breakout (Right Side, Vertical Facing Vents) ] */
// Breakout outline (25 mm tall Y x 18.5 mm deep Z; 4x M2.5 holes verified: 20.32 x 12.7 mm centers)
sht_w       = 18.5;
sht_h       = 25.0;
sht_pcb_t   = 1.6;
sht_hole_dy = 20.32; // Along Y (long edge)
sht_hole_dz = 12.7;  // Along Z (short edge)
// Standoff gap from inner right wall to SHT41 chip-side PCB face (clears 3.0 mm tall JST-SH connectors)
sht_standoff_h = 3.6; // [2.5:0.2:6.0]
// Add 0.5 mm break-away support fins under upper SHT41 standoffs (snap off with pliers after printing)
sht_breakaway_supports = true;
// Enable slide-in internal vertical thermal baffle separating SHT41 from ESP32
enable_thermal_baffle = true;
// Rear U-notch height along Z in slide-in baffle for the 4 I2C wires (6.5 mm = header near back; 18 mm = header ~15 mm up)
baffle_wire_notch_z = 6.5; // [4.0:0.5:22.0]

/* [ Snap-Fit Fasteners & Wall Mount ] */
// 4-corner asymmetric PETG snap-fit nub protrusion along Y (1.25 mm -> 0.95 mm real interference over 0.3 mm clearance)
snap_depth = 1.25; // [0.6:0.05:1.6]
// Snap-fit ridge length along Z (mm)
snap_len   = 4.5; // [3.0:0.5:8.0]
// Snap-fit lug width along X (mm)
snap_w     = 8.0; // [5.0:0.5:14.0]
// Distance from inner back wall to center of snap nubs (mm)
snap_z_offset = 5.5; // [4.0:0.5:15.0]
// Distance from inner left/right walls to snap lugs (clears ESP32 + USB-C cutout + rounded corners)
snap_x_inset = 13.5; // [6.0:0.5:20.0]
// Flat-screwdriver pry notch width & height along rear bottom seam (mm)
pry_notch_w = 6.0; // [4.0:0.5:10.0]
pry_notch_h = 1.4; // [0.8:0.2:2.4]
// Add 2 keyhole wall-mount cutouts on the rear face
enable_wall_mount = true;
wall_mount_spacing = 36.0; // [24:2:50] Center-to-center spacing (keeps right screw head clear of thermal baffle)
wall_screw_head_d = 7.5; // [5:0.5:10]
wall_screw_shaft_d = 4.0; // [3:0.5:6]

/* [ Quality ] */
$fn = 40; // [16:4:80]

/* [Hidden] */
inner_w = enc_w - 2 * wall;
inner_h = enc_h - 2 * wall;
inner_d = enc_d - 2 * wall;

// Active window centered horizontally on the enclosure (epd_vis_cx = enc_w / 2 + epd_center_shift_x)
epd_vis_x0   = (enc_w - epd_vis_w) / 2 + epd_center_shift_x;
epd_x0       = epd_vis_x0 - epd_border_left;
epd_y0       = wall + epd_offset_y;
epd_vis_y0   = epd_y0 + epd_border_bottom;
epd_front_z  = enc_d - epd_bezel_t;
epd_back_z   = epd_front_z - epd_t;
fpc_local_y0 = (epd_h - epd_fpc_w) / 2; // Centered on left edge of E2266JS0C1
// X centers for the 2x vertical clip-in PETG display retainer spring bars
retainer_xs    = [epd_x0 + epd_w * 0.25, epd_x0 + epd_w * 0.75];
retainer_bar_w = 8.0;
retainer_bar_t = 1.8;

// Touch button row center Y (centered in upper strip above the display glass)
btn_row_y = epd_y0 + epd_h + (enc_h - wall - (epd_y0 + epd_h)) / 2;
// X centers for the 4 capacitive touch split-pins (2 left, 2 right), centered over the active display window
btn_group_cx = epd_vis_x0 + epd_vis_w / 2;
btn_xs = [
    btn_group_cx - btn_center_gap / 2 - btn_pair_pitch,
    btn_group_cx - btn_center_gap / 2,
    btn_group_cx + btn_center_gap / 2,
    btn_group_cx + btn_center_gap / 2 + btn_pair_pitch
];

// ESP32 PCB planes (Case A: chip side faces -X left wall across esp_chip_gap, headers face +X inward)
esp_pcb_x0 = wall + esp_chip_gap;        // -X (chip) face of PCB
esp_pcb_x1 = esp_pcb_x0 + esp_pcb_t;     // +X (header) face of PCB
esp_x      = (esp_pcb_x0 + esp_pcb_x1) / 2;
esp_y0     = wall + 2.1;
esp_z0     = wall + esp_back_gap;

// SHT41 vertical placement on inner right wall (chip facing +X into right-side vents, header inward -X)
sht_cy    = wall + sht_h / 2 + 5.5;
sht_cz    = wall + sht_w / 2 + 2.5;
sht_pcb_x = enc_w - wall - sht_standoff_h - sht_pcb_t; // Inner (-X) face of SHT41 PCB
// Slide-in thermal baffle X position (clears straight female Dupont housings at X ~ 80.7 mm & Button 4 at 75.75 mm)
baffle_x  = enc_w - wall - sht_w - 6.0;
baffle_t  = 1.6;

// Snap-fit nub Z center (near rear seam) & X centers for the left/right pairs
// Left snap lug sits at X = 24.6 mm (clears ESP32 +X header pins at X <= 18.9 mm & left wall-mount keyhole at X >= 30.25 mm)
snap_z = wall + snap_z_offset;
snap_xs = [
    max(wall + snap_x_inset + snap_w / 2, esp_pcb_x1 + 9.6 + (snap_w + 1.2) / 2),
    enc_w - wall - snap_x_inset - snap_w / 2
];

// --- PART RENDER ROUTER ---
if (part == 0) {
    // Assembly Preview
    color("SteelBlue", 0.92) back_shell();
    if (enable_thermal_baffle) {
        translate([0, 0, explode_z * 0.35])
            color("LightSteelBlue", 0.9) thermal_baffle_plate();
    }
    translate([0, 0, explode_z])
        color("WhiteSmoke", 0.85) front_cover();
    translate([0, 0, explode_z * 0.5])
        color("SlateGray", 0.9)
            display_retainer_bars(retainer_xs, retainer_bar_w, retainer_bar_t, enc_d, wall, epd_y0, epd_h, epd_back_z, retainer_preload);
    if (show_hardware) {
        hardware_mockups();
    }
} else if (part == 1) {
    // Print Front Cover face-down (Z=enc_d becomes Z=0 on build plate)
    translate([0, enc_h, enc_d])
        rotate([180, 0, 0])
            front_cover();
} else if (part == 2) {
    // Print Back Shell back-down (Z=0 already on build plate)
    back_shell();
} else if (part == 3) {
    // Print Display Retainer bars flat on build plate
    display_retainer_bars_printable(retainer_bar_w, retainer_bar_t, enc_d, wall, epd_y0, epd_h, epd_back_z, retainer_preload);
} else if (part == 4) {
    // Full-height narrow X-slice (top + bottom snap pair) to test real PETG snap-fit & pry feel
    snap_fit_test_pair();
} else if (part == 5) {
    // Print removable Thermal Baffle Plate flat on build plate
    thermal_baffle_printable();
} else if (part == 6) {
    // All printable enclosure parts laid out in print orientation on one compact build plate (~153 x 152 mm)
    print_plate_all();
}

// ==========================================
// PART 1: FRONT COVER (Front + Top + Bottom U-Shell)
// ==========================================
module front_cover() {
    difference() {
        union() {
            // Front face plate (Z = enc_d - wall .. enc_d)
            translate([0, 0, enc_d - wall])
                rounded_box_xy(enc_w, enc_h, wall, corner_r);

            // Top & Bottom walls, inset in X to seat cleanly between Back Left/Right walls and clipped to outer corner_r
            intersection() {
                translate([0, 0, wall + clearance])
                    rounded_box_xy(enc_w, enc_h, enc_d - 2 * wall - clearance + 0.2, corner_r);
                union() {
                    translate([wall + clearance, enc_h - wall, wall + clearance])
                        cube([inner_w - 2 * clearance, wall, enc_d - 2 * wall - clearance + 0.2]);
                    translate([wall + clearance, 0, wall + clearance])
                        cube([inner_w - 2 * clearance, wall, enc_d - 2 * wall - clearance + 0.2]);
                }
            }

            // 4-corner 45-degree PETG snap-fit nubs on the inner faces of Top & Bottom walls
            for (sx = snap_xs) {
                // Bottom inner face nub (protrudes in +Y)
                translate([sx, wall, snap_z])
                    snap_nub_prism_y(depth=snap_depth, len_z=snap_len, w_x=snap_w, dir_y=1);
                // Top inner face nub (protrudes in -Y)
                translate([sx, enc_h - wall, snap_z])
                    snap_nub_prism_y(depth=snap_depth, len_z=snap_len, w_x=snap_w, dir_y=-1);
            }

            // Optional raised rim only if epd_bezel_t + epd_t exceeds wall thickness
            epd_extra_rim(epd_x0, epd_y0, epd_w, epd_h, epd_t, epd_bezel_t, epd_fpc_w, fpc_local_y0, enc_d, wall, clearance);

            // 2x pairs of support-free bottom L-pockets & top snap-hooks for the clip-in PETG display retainer bars
            for (rx = retainer_xs) {
                retainer_clips(rx, retainer_bar_w, retainer_bar_t, enc_d, wall, epd_y0, epd_h);
            }

            // Front alignment guide grooves for the slide-in thermal baffle (clear of display pocket & Button 4)
            if (enable_thermal_baffle) {
                frib_t = 1.2;
                frib_h = 3.5;
                for (rx = [baffle_x - clearance / 2 - frib_t, baffle_x + baffle_t + clearance / 2]) {
                    // Lower groove segment below display pocket (Y = wall .. epd_y0 - clearance - 0.4)
                    translate([rx, wall - 0.1, enc_d - wall - frib_h])
                        cube([frib_t, (epd_y0 - clearance - 0.4) - (wall - 0.1), frib_h + 0.2]);
                    // Upper groove segment above display pocket (Y = 46.0 .. enc_h - 6.2, clears top snap lug)
                    translate([rx, 46.0, enc_d - wall - frib_h])
                        cube([frib_t, (enc_h - 6.2) - 46.0, frib_h + 0.2]);
                }
            }

            // Hold-down spacer rib on inner front plate keeping ESP32 seated in the back-plate groove when closed
            // Leaves 0.4 mm tolerance gap above PCB front edge; stays above display & ESP32 FPC zones and below top snap barb
            esp_hold_z0 = esp_z0 + esp_d + 0.4;
            esp_hold_y0 = max(epd_y0 + (epd_h + epd_fpc_w + 2.0) / 2 + 5.0, 38.0);
            esp_hold_y1 = esp_y0 + esp_h - 2.1;
            translate([esp_pcb_x0 - 0.8, esp_hold_y0, esp_hold_z0])
                cube([esp_pcb_t + 1.6, esp_hold_y1 - esp_hold_y0, (enc_d - wall + 0.2) - esp_hold_z0]);
        }

        // 1. Active display window cutout (60.1 x 30.7 mm), recessed glass pocket, and centered FPC exit ramp
        epd_front_cutout_and_pocket(
            epd_x0, epd_y0, epd_w, epd_h,
            epd_vis_x0, epd_vis_y0, epd_vis_w, epd_vis_h,
            epd_bezel_t, epd_front_z, epd_fpc_w, fpc_local_y0,
            esp_pcb_x0, enc_d, wall, clearance
        );

        // 2. 4x split-pin capacitive touch slot pairs (octacon style: 3.5 x 0.6 mm slots, 8 mm apart)
        for (bx = btn_xs) {
            split_pin_slot_pair(bx, btn_row_y, enc_d, wall, touch_slot_w, touch_slot_t, touch_slot_spacing);
        }

        // 3. Rounded stadium-shaped USB-C port cutout on bottom wall
        esp_usbc_cutout(esp_pcb_x0, esp_z0, usb_center_z, usb_cut_w, usb_cut_d, wall, clearance);

        // 4. Exhaust vent slots on top-left wall directly above ESP32 (clear of rear snap nub)
        vent_z0 = snap_z + snap_len / 2 + 2.5;
        for (i = [0 : 3]) {
            translate([wall + 3.0 + i * 5.0, enc_h - wall - 0.1, vent_z0])
                cube([2.4, wall + 0.2, (enc_d - wall - 5.0) - vent_z0]);
        }

        // 5. Bottom-right passive intake vent slots under the SHT41 chamber (clear of rear snap lug)
        for (i = [0 : 2]) {
            translate([enc_w - wall - 5.5 - i * 5.0, -0.1, vent_z0])
                cube([2.4, wall + 0.2, (enc_d - wall - 8.0) - vent_z0]);
        }

        // 6. Two subtle rear-bottom flat-screwdriver pry notches aligned directly under the bottom snap nubs
        for (sx = snap_xs) {
            translate([sx - pry_notch_w / 2, -0.1, wall + clearance - 0.1])
                cube([pry_notch_w, pry_notch_h + 0.1, 2.2]);
        }
    }
}

// ==========================================
// PART 2: BACK SHELL (Back + Left + Right U-Shell)
// ==========================================
module back_shell() {
    difference() {
        union() {
            // Back plate (Z = 0 .. wall)
            rounded_box_xy(enc_w, enc_h, wall, corner_r);

            // Left & Right outer walls (clipped cleanly to the outer rounded XY profile so corners mate seamlessly)
            intersection() {
                translate([0, 0, wall - 0.2])
                    rounded_box_xy(enc_w, enc_h, enc_d - 2 * wall + 0.2, corner_r);
                union() {
                    translate([0, 0, wall - 0.2])
                        cube([wall, enc_h, enc_d - 2 * wall + 0.2]);
                    translate([enc_w - wall, 0, wall - 0.2])
                        cube([wall, enc_h, enc_d - 2 * wall + 0.2]);
                }
            }

            // Case-A drop-in 4-corner mount for Waveshare ESP32 Driver Board (zero middle ribs)
            esp_clips(wall, esp_pcb_x0, esp_pcb_x1, esp_y0, esp_h, esp_z0, esp_d, usb_cut_w);

            // Low alignment guide groove on back plate for the removable slide-in thermal baffle
            // Split around the SHT41 I2C wire pass-through zone (Y = sht_cy +/- 6.5) & clear of snap lugs
            if (enable_thermal_baffle) {
                rib_t = 1.2;
                rib_h = 4.5;
                for (rx = [baffle_x - clearance / 2 - rib_t, baffle_x + baffle_t + clearance / 2]) {
                    // Lower guide segment (Y = 6.2 .. sht_cy - 6.5)
                    translate([rx, 6.2, wall - 0.2])
                        cube([rib_t, (sht_cy - 6.5) - 6.2, rib_h + 0.2]);
                    // Upper guide segment (Y = sht_cy + 6.5 .. enc_h - 6.2)
                    translate([rx, sht_cy + 6.5, wall - 0.2])
                        cube([rib_t, (enc_h - 6.2) - (sht_cy + 6.5), rib_h + 0.2]);
                }
            }

            // 4x M2.5 horizontal mounting bosses on inner right wall for vertical SHT41
            // Lower bosses keep 45-deg downward gussets; upper bosses are clean cylinders clearing the 6x3 mm JST-SH connectors
            for (sy = [-sht_hole_dy / 2, sht_hole_dy / 2]) {
                // Lower standoff (Z = sht_cz - sht_hole_dz/2): solid 45-deg downward gusset (below JST-SH zone)
                right_wall_standoff_boss(sht_cy + sy, sht_cz - sht_hole_dz / 2, sht_standoff_h, od=5.2, with_gusset=true);
                // Upper standoff (Z = sht_cz + sht_hole_dz/2): clean cylinder (no gusset blocking JST-SH!)
                right_wall_standoff_boss(sht_cy + sy, sht_cz + sht_hole_dz / 2, sht_standoff_h, od=5.2, with_gusset=false);
                // Optional thin 0.5 mm break-away support fin rising from lower standoff to 0.2 mm below upper standoff
                if (sht_breakaway_supports) {
                    sht_breakaway_fin(sht_cy + sy, sht_cz - sht_hole_dz / 2, sht_cz + sht_hole_dz / 2, sht_standoff_h, od=5.2);
                }
            }

            // 4x internal snap-fit catch lugs rising from the back plate (with 45-deg lead-in & catch recess)
            for (sx = snap_xs) {
                // Bottom catch lug (mating face at Y = wall + clearance)
                translate([sx, wall + clearance, 0])
                    snap_catch_lug(dir_y=1, snap_w=snap_w, snap_z=snap_z, snap_len=snap_len, snap_depth=snap_depth, wall=wall);
                // Top catch lug (mating face at Y = enc_h - wall - clearance)
                translate([sx, enc_h - wall - clearance, 0])
                    snap_catch_lug(dir_y=-1, snap_w=snap_w, snap_z=snap_z, snap_len=snap_len, snap_depth=snap_depth, wall=wall);
            }
        }

        // 1a. M2.5 screw pilot holes (id = 2.1 mm, 4.4 mm thread depth) into the 4 right-wall SHT41 standoffs
        for (sy = [-sht_hole_dy / 2, sht_hole_dy / 2]) {
            for (sz = [-sht_hole_dz / 2, sht_hole_dz / 2]) {
                translate([enc_w - wall - sht_standoff_h - 0.1, sht_cy + sy, sht_cz + sz])
                    rotate([0, 90, 0])
                        cylinder(d=2.1, h=sht_standoff_h + 0.9);
            }
        }

        // 1b. Intake vent slots on Right wall centered directly in front of the SHT41 sensor chip (between standoffs)
        for (i = [-1, 0, 1]) {
            translate([enc_w - wall - 0.1, sht_cy + i * 4.5 - 1.2, sht_cz - 8.0])
                cube([wall + 0.2, 2.4, 16.0]);
        }

        // 1c. Upper-left vent slots directly beside the ESP32-WROOM chip (which faces -X toward the left wall)
        for (i = [0 : 2]) {
            translate([-0.1, esp_y0 + 28.0 + i * 4.5, wall + 4.0])
                cube([wall + 0.2, 2.2, 16.0]);
        }

        // 2. Optional 2x keyhole wall-mount cutouts on rear plate (symmetric about center, above ESP32 header pins & clear of baffle)
        if (enable_wall_mount) {
            for (kx = [enc_w / 2 - wall_mount_spacing / 2, enc_w / 2 + wall_mount_spacing / 2]) {
                translate([kx, enc_h * 0.72 + 5.0, -0.1])
                    keyhole_slot(head_d=wall_screw_head_d, shaft_d=wall_screw_shaft_d, slot_h=7.5, thickness=wall + 0.2);
            }
        }
    }
}

// ==========================================
// SHT41 RIGHT-WALL STANDOFFS & THERMAL BAFFLE
// ==========================================
// Horizontal M2.5 standoff boss on inner right wall (with optional 45-deg downward gusset for lower standoffs)
module right_wall_standoff_boss(cy, cz, len_x, od=5.2, with_gusset=true) {
    x_tip  = enc_w - wall - len_x;
    x_wall = enc_w - wall;
    if (with_gusset) {
        hull() {
            translate([x_tip, cy, cz])
                rotate([0, 90, 0])
                    cylinder(d=od, h=0.2);
            translate([x_wall, cy, cz])
                rotate([0, 90, 0])
                    cylinder(d=od, h=0.2);
            translate([x_wall, cy, max(wall, cz - len_x - 0.8)])
                rotate([0, 90, 0])
                    cylinder(d=od * 0.7, h=0.2);
        }
    } else {
        translate([x_tip, cy, cz])
            rotate([0, 90, 0])
                cylinder(d=od, h=len_x + 0.2);
    }
}

// Thin 0.5 mm break-away support fin rising from lower SHT41 standoff to 0.20 mm below upper standoff
// Keeps 0.4 mm air gap from right wall so pliers snap it off cleanly with zero scar, clearing the JST-SH connectors
module sht_breakaway_fin(cy, z_low, z_high, len_x, od=5.2) {
    fin_t  = 0.5;
    x0     = enc_w - wall - len_x + 0.15;
    w_x    = len_x - 0.55; // Inset 0.15 mm from standoff tip & stops 0.4 mm short of right wall
    z_bot  = z_low + od / 2 - 0.5;  // Anchored cleanly into top of lower standoff
    z_top  = z_high - od / 2 - 0.2; // Exact 0.20 mm (1 layer) break-away air gap under upper standoff
    translate([x0, cy - fin_t / 2, z_bot])
        cube([w_x, fin_t, z_top - z_bot]);
}

// PART 5: SLIDE-IN THERMAL BAFFLE PLATE
module thermal_baffle_plate() {
    y0 = wall + 1.0;
    h_y = enc_h - 2 * wall - 2.0;
    z0 = wall + 0.1;
    h_z = (enc_d - wall - 0.6) - z0;
    notch_w = 12.0; // Straddles 4x female-to-female I2C wires cleanly (seal remaining gap with tape)

    difference() {
        translate([baffle_x, y0, z0])
            cube([baffle_t, h_y, h_z]);
        // Open rear U-notch centered between SHT41 screw holes (Y = sht_cy) so wires don't need threading
        translate([baffle_x - 0.2, sht_cy - notch_w / 2, z0 - 0.1])
            cube([baffle_t + 0.4, notch_w, baffle_wire_notch_z + 0.1]);
    }
}

// Print removable thermal baffle dead-flat on build plate (Z = 0 .. baffle_t)
module thermal_baffle_printable() {
    translate([-(wall + 0.1), -(wall + 1.0), baffle_t])
        rotate([0, 90, 0])
            translate([-baffle_x, 0, 0])
                thermal_baffle_plate();
}

// ==========================================
// HARDWARE MOCKUPS (Assembly Preview Reference Only)
// ==========================================
module hardware_mockups() {
    // 1. E-Paper Glass + Active Screen + Centered 16 mm FPC Ribbon
    epd_panel_mockup(
        epd_x0, epd_y0, epd_w, epd_h, epd_t,
        epd_vis_x0, epd_vis_y0, epd_vis_w, epd_vis_h,
        epd_front_z, epd_back_z, epd_fpc_w, fpc_local_y0, esp_pcb_x0
    );

    // 2. Waveshare ESP32 Driver Board
    esp_board_mockup(esp_pcb_x0, esp_pcb_x1, esp_pcb_t, esp_total_t, esp_y0, esp_h, esp_z0, esp_d, usb_center_z);

    // 3. SHT41 Breakout (right wall, vertical, chip + 2x 6x3 mm JST-SH connectors facing right vents, header inward)
    %color("Purple")
        translate([sht_pcb_x, sht_cy - sht_h / 2, sht_cz - sht_w / 2])
            cube([sht_pcb_t, sht_h, sht_w]);
    for (jy = [sht_cy - sht_h / 2 + 0.5, sht_cy + sht_h / 2 - 4.5]) {
        %color("Bisque")
            translate([sht_pcb_x + sht_pcb_t, jy, sht_cz - 3.0])
                cube([3.0, 4.0, 6.0]);
    }
    %color("DimGray")
        translate([sht_pcb_x - 16.0, sht_cy - 5.1, sht_cz - sht_w / 2 + 1.5])
            cube([16.0, 10.2, 2.6]);

    // 4. 4x Silver Split-Pin Capacitive Touch Pads
    touch_pin_mockups(btn_xs, btn_row_y, enc_d, wall, touch_slot_spacing);
}

// ==========================================
// TEST SLICE & COMBINED PRINT PLATE
// ==========================================
// Full-height rigid X-slice (~15-20 min) of the RIGHT snap pair (10.5 mm solid 2.2 mm spine + top/bottom snaps + pry notch)
module snap_fit_test_pair() {
    slice_x0 = snap_xs[1] - snap_w / 2; // 80.3 mm (clears baffle grooves at <= 80.25 mm; includes full snap nub & pry notch)
    slice_w  = 16.0;                    // 80.3 .. 96.3 mm -> 10.55 mm of full 2.2 mm solid front spine
    back_d   = snap_z + snap_len / 2 + 4.0;

    // 1. Back full-height slice with BOTH bottom & top catch lugs (prints back-down)
    translate([-slice_x0, 0, 0])
        intersection() {
            back_shell();
            translate([slice_x0, 0, 0])
                cube([slice_w, enc_h, back_d]);
        }

    // 2. Front full-height U-slice with rigid solid spine + BOTH snap walls + pry notch (flipped face-down beside it)
    translate([slice_w + 8 - slice_x0, enc_h, enc_d])
        rotate([180, 0, 0])
            intersection() {
                front_cover();
                translate([slice_x0, 0, wall])
                    cube([slice_w, enc_h, enc_d - wall + 0.1]);
            }
}

// Combined build-plate layout of all 4 printable parts (~153 x 152 mm, fits even 180 x 180 beds)
module print_plate_all() {
    gap = 8.0;

    // 1. Front Cover face-down at (0, 0)
    translate([0, enc_h, enc_d])
        rotate([180, 0, 0])
            front_cover();

    // 2. Back Shell back-down above Front Cover at (0, enc_h + gap)
    translate([0, enc_h + gap, 0])
        back_shell();

    // 3. Slide-in Thermal Baffle Plate flat beside Front Cover
    if (enable_thermal_baffle) {
        translate([enc_w + gap, 0, 0])
            thermal_baffle_printable();
    }

    // 4. 2x Display Retainer Spring Bars flat on their sides above Thermal Baffle
    translate([enc_w + gap, enc_h + gap, 0])
        display_retainer_bars_printable(retainer_bar_w, retainer_bar_t, enc_d, wall, epd_y0, epd_h, epd_back_z, retainer_preload);
}

/* Parametric 2-part U-shell enclosure for ha-eink-tile (2.90" E2290JS0F1 + Sensirion SEN54-SDN-T)
 *
 * Layout (looking at the front face, +X = right, +Y = up, +Z = toward front):
 *   - Back U  (part=2): Back face + Left wall + Right wall
 *       * Left:  Case-A drop-in 4-corner mount for Waveshare ESP32 Driver Board (chips facing -X left wall, headers +X inward) + upper vents
 *       * Right: Sealed cradle for vertical Sensirion SEN54-SDN-T (52.3 x 43.3 x 22.3 mm) raised on a 4.5 mm pedestal,
 *                with air inlets (Ø19 mm PM fan + RHT/VOC) ABOVE and air outlet BELOW flush on the right outer wall
 *                (per Sensirion lateral placement guidelines), 6-pin JST-GH cable bay at bottom-right
 *       * Rear:  2x symmetric keyhole wall-mount slots (right keyhole sits inside a closed 1.2 mm PETG-insulated pocket under the SEN54 pedestal)
 *                + 4x internal snap-fit catch lugs
 *   - Front U (part=1): Front face + Top wall + Bottom wall
 *       * Lower: thinned 1.0 mm bezel pocket + centered 15 mm FPC ramp + active window for E2290JS0F1 (2.90" HR BWR)
 *       * Upper: 4x split-pin capacitive touch slot pairs (octacon style: 3.5 x 0.6 mm, 8 mm apart)
 *       * Bottom: USB-C cutout + 2x rear pry notches
 *       * Top:    ESP32 exhaust vents (top-left, away from SEN54 air inlets on right wall)
 *       * Inner:  ESP32 & SEN54 hold-down spacer ribs keeping both modules seated when closed
 *   - Display Retainer (part=3): 2x clip-in arched PETG spring bars holding the 0.85 mm glass panel flat
 *
 * Shared hardware/geometry primitives live in enclosure_common.scad.
 */

use <enclosure_common.scad>

/* [ Print Selection ] */
part = 0; // [0:Assembly Preview, 1:Front Cover (U), 2:Back Shell (U), 3:Display Retainer, 4:Snap-Fit Test Slice, 5:All Parts Print Plate]
// Show translucent hardware mockups in Assembly Preview
show_hardware = true;
// Explode front cover forward in Assembly Preview (mm)
explode_z = 0; // [0:1:40]

/* [ Enclosure Dimensions ] */
// Outer width (X) — fits ESP32 (left) + wiring corridor + SEN54 (43.3 mm right) & 79.5 mm display
enc_w = 116; // [105:1:145]
// Outer height (Y) — fits 52.3 mm SEN54 + bottom JST-GH cable bay + top snap lug
enc_h = 76; // [68:1:100]
// Outer depth (Z) — >= 30 (ESP32) + 5 (FPC fold) + 1 (EPD) + 2*wall; SEN54 sits at Z=6.7..29.0
enc_d = 42; // [38:1:55]
// Main shell wall thickness
wall = 2.2; // [1.6:0.2:4.0]
// Outer corner rounding radius (XY)
corner_r = 3.0; // [0:0.5:8]
// Clearance for mating parts / rails
clearance = 0.3; // [0.1:0.05:0.6]

/* [ E-Paper Display (E2290JS0F1, 2.90" 384x168) ] */
// Glass panel outline width & height (caliper-verified main body: 79.8 x 37.2 x 0.85 mm; larger than tentative KS0F1 spec)
epd_w = 79.8;
epd_h = 37.2;
epd_t = 0.85;
// Active display window size (datasheet: 67.584 x 29.568 mm)
epd_vis_w = 67.6;
epd_vis_h = 29.6;
// Non-display glass borders (left = FPC exit side; top/bottom symmetric at 3.8 mm for 37.2 mm height)
epd_border_left   = 8.4;
epd_border_right  = 3.8;
epd_border_bottom = 3.8;
epd_border_top    = 3.8;
// Thinned front bezel thickness directly in front of the display glass (1.0 mm = 5 layers at 0.2 mm)
epd_bezel_t = 1.0; // [0.6:0.2:1.8]
// FPC ribbon width at glass exit (caliper-verified: 12.5 mm ribbon flaring to ~14.5 mm centered at exit)
epd_fpc_w = 15.0; // [10:0.5:22]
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
btn_pair_pitch     = 14.0; // [10:0.5:20]
btn_center_gap     = 18.0; // [10:1:30]

/* [ ESP32 Driver Board (Left Side, Vertical — Chip Side Facing Left Wall, Headers Inward) ] */
// Board outline (48.3 mm tall Y, 29.5 mm deep Z, 1.6 mm PCB, 5-6 mm total stack incl. tallest SMD — caliper-verified)
esp_h       = 48.3;
esp_d       = 29.5;
esp_pcb_t   = 1.6;
esp_total_t = 6.0;
// Clear air gap from inner left wall to -X (chip) face of ESP32 PCB
esp_chip_gap  = 6.6; // [4.5:0.2:8.5]
// Distance from inner back wall to back edge of ESP32 PCB
esp_back_gap  = 0.0; // [0.0:0.5:6.0]
// USB-C stadium cutout on bottom wall
usb_cut_w     = 6.2;   // [5.0:0.2:10.0]
usb_cut_d     = 11.6;  // [10.0:0.2:16.0]
usb_center_z  = 14.75; // [8:0.25:28]

/* [ Sensirion SEN54-SDN-T (Right Side, Inlets Above / Outlet Below, Flush on Right Wall) ] */
// Datasheet Figure 7 outline: 52.3 ± 0.4 (Y) x 43.3 +0.2/-0.6 (X) x 22.3 ± 0.4 (Z) mm
sen_w = 43.3; // Along X (inward from inner right wall)
sen_h = 52.3; // Along Y (vertical: outlet at bottom, PM fan inlet at top)
sen_d = 22.3; // Along Z (main body thickness; outlet/connector end steps down to 13.2 mm)
// Slip-fit tolerance around SEN54 housing inside cradle (mm)
sen_tol = 0.35; // [0.2:0.05:0.8]
// Bottom offset from Y=0 to SEN54 bottom (outlet/connector) edge — leaves cable bay for 6-pin JST-GH plug
sen_y0 = 13.5; // [11.0:0.5:20.0]
// Pedestal height above inner back plate (4.5 mm isolates right wall-mount screw head from metal SEN54 shield)
sen_pedestal_h = 4.5; // [0.0:0.5:6.0]
// Add protective 1.2 mm horizontal grille bars across the Ø19 mm PM fan opening (false = fully open per Sensirion)
sen_fan_guard_bars = false;

/* [ Snap-Fit Fasteners & Wall Mount ] */
// 4-corner asymmetric PETG snap-fit nub protrusion along Y
snap_depth = 1.25; // [0.6:0.05:1.6]
// Snap-fit ridge length along Z (mm)
snap_len   = 4.5; // [3.0:0.5:8.0]
// Snap-fit lug width along X (mm)
snap_w     = 8.0; // [5.0:0.5:14.0]
// Distance from inner back wall to center of snap nubs (mm)
snap_z_offset = 5.5; // [4.0:0.5:15.0]
// Distance from inner left/right walls to snap lugs (right inset 18 mm clears bottom-right 6-pin SEN54 connector)
snap_x_inset_left  = 13.5; // [6.0:0.5:22.0]
snap_x_inset_right = 18.0; // [14.0:0.5:26.0]
// Flat-screwdriver pry notch width & height along rear bottom seam (mm)
pry_notch_w = 6.0; // [4.0:0.5:10.0]
pry_notch_h = 1.4; // [0.8:0.2:2.4]
// Add 2 symmetric keyhole wall-mount cutouts on the rear face
enable_wall_mount = true;
wall_mount_spacing = 40.0; // [24:2:56] Center-to-center spacing (symmetric around enc_w / 2)
wall_screw_head_d  = 7.5;  // [5:0.5:10]
wall_screw_shaft_d = 4.0;  // [3:0.5:6]

/* [ Quality ] */
$fn = 40; // [16:4:80]

/* [Hidden] */
inner_w = enc_w - 2 * wall;
inner_h = enc_h - 2 * wall;
inner_d = enc_d - 2 * wall;

// Active window centered horizontally on the enclosure
epd_vis_x0   = (enc_w - epd_vis_w) / 2 + epd_center_shift_x;
epd_x0       = epd_vis_x0 - epd_border_left;
epd_y0       = wall + epd_offset_y;
epd_vis_y0   = epd_y0 + epd_border_bottom;
epd_front_z  = enc_d - epd_bezel_t;
epd_back_z   = epd_front_z - epd_t;
fpc_local_y0 = (epd_h - epd_fpc_w) / 2; // Centered on left edge (caliper-verified: ~14.5 mm flare at exit)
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
esp_pcb_x0 = wall + esp_chip_gap;
esp_pcb_x1 = esp_pcb_x0 + esp_pcb_t;
esp_y0     = wall + 2.1;
esp_z0     = wall + esp_back_gap;

// SEN54 placement (right side, air-face flush with inner right wall at X = enc_w - wall)
// Lateral orientation per Sensirion guidelines: PM fan & RHT inlets ABOVE (+Y), outlet & 6-pin connector BELOW (-Y)
sen_x1      = enc_w - wall;
sen_x0      = sen_x1 - sen_w;
sen_y1      = sen_y0 + sen_h;
sen_z0      = wall + sen_pedestal_h;
sen_z1      = sen_z0 + sen_d;
sen_wall_t  = 1.8;
// 6-pin ACES/JST-GH connector spans X = sen_x1 - 13.1 .. sen_x1 - 3.3 (datasheet: 3.3 mm from air-face, 9.8 mm wide)
sen_conn_x0 = sen_x1 - 13.1;
sen_conn_x1 = sen_x1 - 3.3;

// Keyhole centers (symmetric about enc_w / 2, clear above ESP32 & insulated under SEN54 pedestal)
keyhole_y  = 57.5;
keyhole_xs = [enc_w / 2 - wall_mount_spacing / 2, enc_w / 2 + wall_mount_spacing / 2];

// Snap-fit nub Z center & X centers (left clears ESP32 headers; right clears bottom-right SEN54 JST-GH connector)
snap_z = wall + snap_z_offset;
snap_xs = [
    max(wall + snap_x_inset_left + snap_w / 2, esp_pcb_x1 + 9.6 + (snap_w + 1.2) / 2),
    enc_w - wall - snap_x_inset_right - snap_w / 2
];

// --- PART RENDER ROUTER ---
if (part == 0) {
    // Assembly Preview
    color("SteelBlue", 0.92) back_shell();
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
    // All printable enclosure parts laid out in print orientation on one compact build plate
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

            // 4-corner asymmetric PETG snap-fit nubs on the inner faces of Top & Bottom walls
            for (sx = snap_xs) {
                translate([sx, wall, snap_z])
                    snap_nub_prism_y(depth=snap_depth, len_z=snap_len, w_x=snap_w, dir_y=1);
                translate([sx, enc_h - wall, snap_z])
                    snap_nub_prism_y(depth=snap_depth, len_z=snap_len, w_x=snap_w, dir_y=-1);
            }

            // Optional raised rim only if epd_bezel_t + epd_t exceeds wall thickness
            epd_extra_rim(epd_x0, epd_y0, epd_w, epd_h, epd_t, epd_bezel_t, epd_fpc_w, fpc_local_y0, enc_d, wall, clearance);

            // 2x pairs of support-free bottom L-pockets & top snap-hooks for the clip-in PETG display retainer bars
            for (rx = retainer_xs) {
                retainer_clips(rx, retainer_bar_w, retainer_bar_t, enc_d, wall, epd_y0, epd_h);
            }

            // Hold-down spacer rib on inner front plate keeping ESP32 seated in the back-plate groove when closed
            esp_hold_z0 = esp_z0 + esp_d + 0.4;
            esp_hold_y0 = max(epd_y0 + fpc_local_y0 + epd_fpc_w + 5.0, 38.0);
            esp_hold_y1 = esp_y0 + esp_h - 2.1;
            translate([esp_pcb_x0 - 0.8, esp_hold_y0, esp_hold_z0])
                cube([esp_pcb_t + 1.6, esp_hold_y1 - esp_hold_y0, (enc_d - wall + 0.2) - esp_hold_z0]);

            // Hold-down spacer rib on inner front plate gently seating the SEN54 onto its pedestal when closed
            // Lands squarely on the full-thickness 22.3 mm PM fan body (Y = 46..64 mm, X = 97..110 mm),
            // staying clear of display glass (Y <= 41.4), right retainer bar (X <= 80), and Button 4 (X <= 83)
            sen_hold_z0 = sen_z1 + 0.4;
            sen_hold_x0 = max(epd_x0 + epd_w + 1.5, btn_xs[3] + touch_slot_w / 2 + 4.0);
            sen_hold_x1 = enc_w - wall - 3.5;
            sen_hold_y0 = max(epd_y0 + epd_h + 4.5, sen_y0 + 28.0);
            sen_hold_y1 = sen_y1 - 3.5;
            if (sen_hold_x1 > sen_hold_x0 + 3.0 && sen_hold_y1 > sen_hold_y0 + 4.0) {
                // Hollow U-rib (2.2 mm thick walls) so it prints fast & rigid without solid plastic mass
                translate([sen_hold_x0, sen_hold_y0, sen_hold_z0])
                    cube([sen_hold_x1 - sen_hold_x0, 2.2, (enc_d - wall + 0.2) - sen_hold_z0]);
                translate([sen_hold_x0, sen_hold_y1 - 2.2, sen_hold_z0])
                    cube([sen_hold_x1 - sen_hold_x0, 2.2, (enc_d - wall + 0.2) - sen_hold_z0]);
                translate([sen_hold_x1 - 2.2, sen_hold_y0, sen_hold_z0])
                    cube([2.2, sen_hold_y1 - sen_hold_y0, (enc_d - wall + 0.2) - sen_hold_z0]);
            }
        }

        // 1. Active display window cutout (67.6 x 29.6 mm), recessed glass pocket, and centered 15 mm FPC exit ramp
        epd_front_cutout_and_pocket(
            epd_x0, epd_y0, epd_w, epd_h,
            epd_vis_x0, epd_vis_y0, epd_vis_w, epd_vis_h,
            epd_bezel_t, epd_front_z, epd_fpc_w, fpc_local_y0,
            esp_pcb_x0, enc_d, wall, clearance
        );

        // 2. 4x split-pin capacitive touch slot pairs
        for (bx = btn_xs) {
            split_pin_slot_pair(bx, btn_row_y, enc_d, wall, touch_slot_w, touch_slot_t, touch_slot_spacing);
        }

        // 3. Rounded stadium-shaped USB-C port cutout on bottom wall
        esp_usbc_cutout(esp_pcb_x0, esp_z0, usb_center_z, usb_cut_w, usb_cut_d, wall, clearance);

        // 4. Exhaust vent slots on top-left wall directly above ESP32 (keeps ESP32 heat far from SEN54 on right)
        vent_z0 = snap_z + snap_len / 2 + 2.5;
        for (i = [0 : 3]) {
            translate([wall + 3.0 + i * 5.0, enc_h - wall - 0.1, vent_z0])
                cube([2.4, wall + 0.2, (enc_d - wall - 5.0) - vent_z0]);
        }

        // 5. Two subtle rear-bottom flat-screwdriver pry notches aligned directly under the bottom snap nubs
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

            // Sealed cradle & insulating pedestal for Sensirion SEN54-SDN-T on the right side
            sen54_cradle();

            // 4x internal snap-fit catch lugs rising from the back plate
            for (sx = snap_xs) {
                translate([sx, wall + clearance, 0])
                    snap_catch_lug(dir_y=1, snap_w=snap_w, snap_z=snap_z, snap_len=snap_len, snap_depth=snap_depth, wall=wall);
                translate([sx, enc_h - wall - clearance, 0])
                    snap_catch_lug(dir_y=-1, snap_w=snap_w, snap_z=snap_z, snap_len=snap_len, snap_depth=snap_depth, wall=wall);
            }
        }

        // 1. Upper-left vent slots directly beside the ESP32-WROOM chip (which faces -X toward the left wall)
        for (i = [0 : 2]) {
            translate([-0.1, esp_y0 + 28.0 + i * 4.5, wall + 4.0])
                cube([wall + 0.2, 2.2, 16.0]);
        }

        // 2. Sensirion SEN54 right-wall air openings (PM fan inlet + RHT/VOC inlet ABOVE, air outlet BELOW)
        sen54_right_wall_cutouts();

        // 3. Optional 2x symmetric keyhole wall-mount cutouts on rear plate
        //    Right keyhole opens into an internal blind pocket inside the SEN54 pedestal,
        //    keeping a solid >= 1.2 mm PETG barrier between the wall screw head and the SEN54 metal shield.
        if (enable_wall_mount) {
            for (kx = keyhole_xs) {
                translate([kx, keyhole_y, -0.1])
                    keyhole_slot(head_d=wall_screw_head_d, shaft_d=wall_screw_shaft_d, slot_h=7.5, thickness=wall + 0.2);
            }
            // Blind screw-head cavity inside SEN54 pedestal behind the right keyhole (Z = wall .. sen_z0 - 1.2)
            if (sen_pedestal_h >= 2.5 && keyhole_xs[1] + wall_screw_head_d / 2 > sen_x0 - sen_tol - sen_wall_t) {
                pocket_z_h = sen_pedestal_h - 1.2; // Leaves 1.2 mm solid PETG ceiling under SEN54 metal back!
                translate([keyhole_xs[1], keyhole_y, wall - 0.1])
                    hull() {
                        cylinder(d=wall_screw_head_d + 2.4, h=pocket_z_h + 0.1);
                        translate([0, 7.5, 0])
                            cylinder(d=wall_screw_head_d + 2.4, h=pocket_z_h + 0.1);
                    }
            }
        }
    }
}

// ==========================================
// SENSIRION SEN54-SDN-T CRADLE & RIGHT-WALL AIR OPENINGS
// ==========================================
// Sealed 3-sided drop-in cradle + 4.5 mm pedestal holding the SEN54 flush against the inner right wall.
// - Left wall isolates the SEN54 air chamber thermally from the ESP32 side
// - Top wall stops SEN54 vertically while staying clear below the top-right snap catch lug
// - Bottom stop leaves the 6-pin JST-GH connector bay (X = sen_conn_x0 .. sen_x1) wide open downward
// - Two thin spring-fit alignment nubs on the left cradle wall gently bias the SEN54 in +X against the right-wall seal
module sen54_cradle() {
    cx0    = sen_x0 - sen_tol - sen_wall_t;
    cx_in  = sen_x0 - sen_tol;
    cy0    = sen_y0 - sen_tol - sen_wall_t;
    cy_bot = sen_y0 - sen_tol;
    cy_top = sen_y1 + sen_tol;
    cy1    = cy_top + sen_wall_t;
    cz_top = sen_z1 - 1.5; // Stops 1.5 mm below SEN54 front face for easy finger grip during installation

    // 1. Solid pedestal floor (Z = wall .. sen_z0) supporting SEN54 evenly & housing the insulated right keyhole pocket
    if (sen_pedestal_h > 0.1) {
        translate([cx0, cy0, wall - 0.2])
            cube([sen_x1 - cx0 + 0.2, cy1 - cy0, sen_pedestal_h + 0.2]);
    }

    // 2. Left sealing & locating wall (full Y height, separates SEN54 from warm ESP32 chamber)
    translate([cx0, cy0, sen_z0 - 0.2])
        cube([sen_wall_t, cy1 - cy0, cz_top - (sen_z0 - 0.2)]);

    // Gentle 0.35 mm compliance bias ribs on inner face of left wall pushing SEN54 flush (+X) against right outer wall
    for (ry = [sen_y0 + 10.0, sen_y1 - 10.0]) {
        translate([cx_in - 0.1, ry - 2.0, sen_z0])
            cube([0.4, 4.0, cz_top - sen_z0 - 1.5]);
    }

    // 3. Top locating & sealing wall (full X span from left cradle wall to right outer wall)
    translate([cx0, cy_top, sen_z0 - 0.2])
        cube([sen_x1 - cx0 + 0.2, sen_wall_t, cz_top - (sen_z0 - 0.2)]);

    // 4. Bottom locating wall — stops cleanly 2.5 mm left of the 6-pin JST-GH connector so plug inserts unobstructed
    bot_stop_x1 = sen_conn_x0 - 2.5;
    translate([cx0, cy0, sen_z0 - 0.2])
        cube([bot_stop_x1 - cx0, sen_wall_t, cz_top - (sen_z0 - 0.2)]);

    // Small 2.2 mm bottom-right corner cheek right beside the air-face (X = sen_conn_x1 + 1.0 .. sen_x1),
    // sealing the bottom corner without encroaching on the 6-pin JST-GH plug
    translate([sen_conn_x1 + 1.0, cy0, sen_z0 - 0.2])
        cube([(sen_x1 + 0.2) - (sen_conn_x1 + 1.0), sen_wall_t, 12.0]);
}

// Right outer wall apertures matching SEN54 Figure 7 (Page 26) to the millimeter:
// - Bottom: Rectangular air outlet (Y = sen_y0 + 1.8 .. sen_y0 + 12.0, Z = sen_z0 + 2.0 .. sen_z0 + 15.6)
// - Solid 3.0 mm vertical PETG sealing divider between outlet and inlets (Y = sen_y0 + 12.0 .. sen_y0 + 15.0)
// - Middle: RHT / VOC secondary air inlet (Y = sen_y0 + 15.0 .. sen_y0 + 24.0, Z = sen_z0 + 2.0 .. sen_z0 + 12.6)
// - Top:    Circular Ø19.0 mm PM fan air inlet centered at Y = sen_y1 - 15.8, Z = sen_z0 + 11.3
module sen54_right_wall_cutouts() {
    cut_x0 = enc_w - wall - 0.2;
    cut_w  = wall + 0.4;

    // 1. Air Outlet (bottom, adjacent to 6-pin connector) — rounded stadium/rect aperture
    out_y0 = sen_y0 + 1.8;
    out_h  = 10.2; // Stops at sen_y0 + 12.0 (leaving solid 3.0 mm divider before RHT inlet!)
    out_z0 = sen_z0 + 2.0;
    out_d  = 13.6;
    rounded_cutout_x(cut_x0, out_y0, out_z0, cut_w, out_h, out_d, r=1.8);

    // 2. RHT / VOC Inlet (middle valley between outlet and PM fan)
    rht_y0 = sen_y0 + 15.0;
    rht_h  = 9.0;  // sen_y0 + 15.0 .. sen_y0 + 24.0 (leaves >= 3.0 mm solid divider to Ø19 mm PM fan!)
    rht_z0 = sen_z0 + 2.0;
    rht_d  = 10.6;
    rounded_cutout_x(cut_x0, rht_y0, rht_z0, cut_w, rht_h, rht_d, r=1.8);

    // 3. PM Fan Inlet (top, Ø19.0 mm centered at Y = sen_y1 - 15.8, Z = sen_z0 + 11.3)
    fan_cy = sen_y1 - 15.8;
    fan_cz = sen_z0 + 11.3;
    fan_d  = 19.0;
    difference() {
        translate([cut_x0, fan_cy, fan_cz])
            rotate([0, 90, 0])
                cylinder(d=fan_d, h=cut_w);
        if (sen_fan_guard_bars) {
            for (dz = [-4.5, 0, 4.5]) {
                translate([cut_x0 - 0.1, fan_cy - fan_d / 2 - 1, fan_cz + dz - 0.6])
                    cube([cut_w + 0.2, fan_d + 2, 1.2]);
            }
        }
    }
}

// Helper: rounded rectangular through-cutout along X (for right outer wall)
module rounded_cutout_x(x0, y0, z0, dx, dy, dz, r=1.5) {
    rr = min(r, dy / 2 - 0.05, dz / 2 - 0.05);
    hull() {
        for (py = [y0 + rr, y0 + dy - rr]) {
            for (pz = [z0 + rr, z0 + dz - rr]) {
                translate([x0, py, pz])
                    rotate([0, 90, 0])
                        cylinder(r=rr, h=dx);
            }
        }
    }
}

// ==========================================
// HARDWARE MOCKUPS (Assembly Preview Reference Only)
// ==========================================
module hardware_mockups() {
    // 1. E-Paper Glass (2.90" E2290JS0F1) + Active Screen + Centered 15 mm FPC Ribbon
    epd_panel_mockup(
        epd_x0, epd_y0, epd_w, epd_h, epd_t,
        epd_vis_x0, epd_vis_y0, epd_vis_w, epd_vis_h,
        epd_front_z, epd_back_z, epd_fpc_w, fpc_local_y0, esp_pcb_x0
    );

    // 2. Waveshare ESP32 Driver Board
    esp_board_mockup(esp_pcb_x0, esp_pcb_x1, esp_pcb_t, esp_total_t, esp_y0, esp_h, esp_z0, esp_d, usb_center_z);

    // 3. Sensirion SEN54-SDN-T module (stepped profile per Figure 7 + 6-pin JST-GH plug & wire stub)
    // Lower/outlet stepped section (13.2 mm thick) + upper/PM fan main section (22.3 mm thick)
    %color("DimGray")
        translate([sen_x0, sen_y0, sen_z0])
            cube([sen_w, sen_h, 13.2]);
    %color("SlateGray")
        translate([sen_x0, sen_y0 + 25.0, sen_z0 + 13.2])
            cube([sen_w, sen_h - 25.0, sen_d - 13.2]);
    // Ø19 mm fan grille indicator on air-face
    %color("DarkSlateGray")
        translate([sen_x1 - 0.5, sen_y1 - 15.8, sen_z0 + 11.3])
            rotate([0, 90, 0])
                cylinder(d=19.0, h=0.6);
    // 6-pin JST-GH connector & mated plug extending downward into cable bay
    %color("Ivory")
        translate([sen_conn_x0, sen_y0 - 4.8, sen_z0 + 2.3])
            cube([sen_conn_x1 - sen_conn_x0, 4.8, 4.1]);

    // 4. 4x Silver Split-Pin Capacitive Touch Pads
    touch_pin_mockups(btn_xs, btn_row_y, enc_d, wall, touch_slot_spacing);
}

// ==========================================
// TEST SLICE & COMBINED PRINT PLATE
// ==========================================
// Full-height rigid X-slice (~15-20 min) of the LEFT snap pair (clean open spine + top/bottom snaps + pry notch)
module snap_fit_test_pair() {
    slice_x0 = snap_xs[0] - snap_w / 2 - 1.5;
    slice_w  = 16.0;
    back_d   = snap_z + snap_len / 2 + 4.0;

    // 1. Back full-height slice with BOTH bottom & top catch lugs (prints back-down)
    translate([-slice_x0, 0, 0])
        intersection() {
            back_shell();
            translate([slice_x0, 0, 0])
                cube([slice_w, enc_h, back_d]);
        }

    // 2. Front full-height U-slice with solid spine + BOTH snap walls + pry notch (flipped face-down beside it)
    translate([slice_w + 8 - slice_x0, enc_h, enc_d])
        rotate([180, 0, 0])
            intersection() {
                front_cover();
                translate([slice_x0, 0, wall])
                    cube([slice_w, enc_h, enc_d - wall + 0.1]);
            }
}

// Combined build-plate layout of all 3 printable parts (~170 x 160 mm, fits 180 x 180 beds)
module print_plate_all() {
    gap = 8.0;

    // 1. Front Cover face-down at (0, 0)
    translate([0, enc_h, enc_d])
        rotate([180, 0, 0])
            front_cover();

    // 2. Back Shell back-down above Front Cover at (0, enc_h + gap)
    translate([0, enc_h + gap, 0])
        back_shell();

    // 3. 2x Display Retainer Spring Bars flat on their sides beside Front Cover
    translate([enc_w + gap, 0, 0])
        display_retainer_bars_printable(retainer_bar_w, retainer_bar_t, enc_d, wall, epd_y0, epd_h, epd_back_z, retainer_preload);
}

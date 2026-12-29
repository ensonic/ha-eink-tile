/* Shared parametric hardware & geometry modules for ha-eink-tile enclosures
 *
 * Designed to be imported via `use <enclosure_common.scad>` so each top-level
 * enclosure file (enclosure_26.scad, enclosure_29.scad, ...) keeps its own
 * independent OpenSCAD Customizer parameter set.
 */

// ==========================================
// BASIC GEOMETRY HELPERS
// ==========================================
module rounded_box_xy(w, h, d, r) {
    if (r <= 0.01) {
        cube([w, h, d]);
    } else {
        hull() {
            for (x = [r, w - r]) {
                for (y = [r, h - r]) {
                    translate([x, y, 0])
                        cylinder(r=r, h=d);
                }
            }
        }
    }
}

module standoff(od, id, h) {
    difference() {
        cylinder(d=od, h=h);
        translate([0, 0, -0.1])
            cylinder(d=id, h=h + 0.2);
    }
}

module keyhole_slot(head_d, shaft_d, slot_h, thickness) {
    cylinder(d=head_d, h=thickness);
    hull() {
        cylinder(d=shaft_d, h=thickness);
        translate([0, slot_h, 0])
            cylinder(d=shaft_d, h=thickness);
    }
}

// ==========================================
// CAPACITIVE TOUCH SPLIT-PINS (octacon style)
// ==========================================
// Pair of through-slots for a bent split-pin capacitive touch pad (legs bend inward toward center on rear)
module split_pin_slot_pair(cx, cy, enc_d, wall, slot_w=3.5, slot_t=0.6, slot_spacing=8.0) {
    for (dy = [-slot_spacing / 2, slot_spacing / 2]) {
        translate([cx - slot_w / 2, cy + dy - slot_t / 2, enc_d - wall - 0.2])
            cube([slot_w, slot_t, wall + 0.4]);
    }
}

// Visual mockup of silver split-pin capacitive touch pads (Assembly Preview only)
module touch_pin_mockups(btn_xs, btn_row_y, enc_d, wall, slot_spacing=8.0) {
    for (bx = btn_xs) {
        // Front exposed metal touch strip bridging between the two slots
        %color("Silver")
            translate([bx - 1.5, btn_row_y - slot_spacing / 2 - 0.3, enc_d])
                cube([3.0, slot_spacing + 0.6, 0.8]);
        // Two rear legs bent inward toward center on the inside of the front plate
        %color("LightSlateGray")
            translate([bx - 1.5, btn_row_y - slot_spacing / 2, enc_d - wall - 0.6])
                cube([3.0, slot_spacing, 0.6]);
    }
}

// ==========================================
// 4-CORNER ASYMMETRIC PETG SNAP-FIT FASTENERS
// ==========================================
// Asymmetric sawtooth snap prism along Z, protruding in dir_y (+1 or -1), centered at X=0, Z=0:
// - Gentle ~30-deg closing ramp on -Z (leading edge as Front U slides onto Back U)
// - Steep  ~65-deg locking shoulder on +Z (resists pulling Front U off until bottom wall is pried open)
module snap_nub_prism_y(depth, len_z, w_x, dir_y) {
    lock_z = max(0.45, depth * 0.45); // ~65-deg steep retention shoulder on +Z side
    ramp_z = max(1.2,  depth * 1.6);  // ~32-deg smooth closing ramp on -Z side
    z_min  = -len_z / 2;
    z_max  =  len_z / 2;
    z_f0   = min(z_max - lock_z - 0.4, z_min + ramp_z);
    z_f1   = max(z_f0 + 0.4, z_max - lock_z);

    translate([-w_x / 2, 0, 0])
        rotate([90, 0, 90])
            linear_extrude(height=w_x)
                polygon([
                    [-dir_y * 0.25, z_min],
                    [ dir_y * depth, z_f0],
                    [ dir_y * depth, z_f1],
                    [-dir_y * 0.25, z_max]
                ]);
}

// Internal catch lug on Back U with smooth lead-in chamfer and matching asymmetric sawtooth catch recess
// Placed at X=center, Y=outer mating face (wall+clearance or enc_h-wall-clearance), Z=0
module snap_catch_lug(dir_y, snap_w, snap_z, snap_len, snap_depth, wall) {
    lug_w     = snap_w + 1.2;
    lug_t     = 3.4;
    lug_z_top = snap_z + snap_len / 2 + 2.8;
    chamfer_y = 1.2;
    chamfer_z = 2.0;

    difference() {
        // Solid lug rising from Z=wall-0.2 to lug_z_top with ~30-deg lead-in chamfer on the mating edge
        translate([-lug_w / 2, 0, 0])
            rotate([90, 0, 90])
                linear_extrude(height=lug_w)
                    polygon([
                        [0,                 wall - 0.2],
                        [dir_y * lug_t,     wall - 0.2],
                        [dir_y * lug_t,     lug_z_top],
                        [dir_y * chamfer_y, lug_z_top],
                        [0,                 lug_z_top - chamfer_z]
                    ]);

        // Matching steep-shoulder catch recess on the mating face (Y=0) with tight 0.25 mm Z clearance
        translate([0, -dir_y * 0.05, snap_z])
            snap_nub_prism_y(depth=snap_depth + 0.15, len_z=snap_len + 0.25, w_x=lug_w + 0.4, dir_y=dir_y);
    }
}

// ==========================================
// WAVESHARE ESP32 DRIVER BOARD (CASE-A DROP-IN MOUNT)
// ==========================================
// Drop-in front-edge snap barb over the 1.6 mm ESP32 PCB (0.85 mm catch overhang + 45-deg top lead-in ramp)
module esp_dropin_barb(x0, w_x, y_edge, dir_y, z_catch) {
    barb_y = 0.85;
    translate([x0, y_edge, 0])
        rotate([90, 0, 90])
            linear_extrude(height=w_x)
                polygon([
                    [ dir_y * 0.2,     z_catch],
                    [-dir_y * barb_y,  z_catch],
                    [-dir_y * barb_y,  z_catch + 0.5],
                    [ 0,               z_catch + 0.5 + barb_y],
                    [ dir_y * 0.2,     z_catch + 0.5 + barb_y]
                ]);
}

// Case-A drop-in mount for the caliper-verified 48.3 x 29.5 mm ESP32 PCB (chips facing -X left wall, headers +X inward)
// - Full-length 1.8 mm +X back rail + two 1.8 mm -X back outer tabs (stays strictly inside 2.0 mm header border & 4.0 mm -X ends)
// - Asymmetric front-edge corner cradles (+X strictly < 1.8 mm clear of yellow header base; -X 2.5 mm inside 4.0 mm clear ends)
// - Zero middle ribs crossing the -X chip zone
module esp_clips(wall, esp_pcb_x0, esp_pcb_x1, esp_y0, esp_h, esp_z0, esp_d, usb_cut_w) {
    // Widened PCB slot: -0.25 mm on -X (PETG tolerance) & +0.75 mm on +X (clears ~0.5 mm header-pin legs on every 2nd pin)
    slot_x0      = esp_pcb_x0 - 0.25;
    slot_x1      = esp_pcb_x1 + 0.75;
    cradle_w     = 1.4;
    cradle_x0    = slot_x0 - cradle_w;
    cradle_x1    = slot_x1 + cradle_w;
    clip_x0      = wall - 0.2;
    cheek_t      = 1.6;
    front_z      = esp_z0 + esp_d;
    y_bot_edge   = esp_y0 - 0.20;
    y_top_edge   = esp_y0 + esp_h + 0.25;
    back_rail_h  = 1.8; // Strictly inside the 2.0 mm bare PCB border before the yellow header plastic base
    back_tab_y   = 3.5; // Strictly inside the 4.0 mm clear outer margins on the -X chip side
    corner_y_neg = 2.5; // -X front cradle overlap (well inside 4.0 mm clear outer margins)
    corner_y_pos = 1.2; // +X front cradle overlap (45-deg underside stays strictly within Z = front_z - 1.8 .. front_z)

    // 1. Back-plate alignment channel (Z = wall .. wall + 1.8 mm):
    //    Full-length +X guide rail (clears yellow header base) + two -X outer end tabs (clear all -X chips)
    translate([slot_x1, y_bot_edge - 0.2, wall - 0.2])
        cube([cradle_w, (y_top_edge + 0.2) - (y_bot_edge - 0.2), back_rail_h + 0.2]);
    translate([cradle_x0, y_bot_edge - 0.2, wall - 0.2])
        cube([cradle_w, back_tab_y + 0.2, back_rail_h + 0.2]);
    translate([cradle_x0, y_top_edge - back_tab_y, wall - 0.2])
        cube([cradle_w, back_tab_y + 0.2, back_rail_h + 0.2]);

    // 2. Bottom end wall with bridged 45-deg arch clearing the USB-C cutout + asymmetric front corner cradles + snap barb
    pillar_x0  = max(10.8, (esp_pcb_x0 - 1.6) + usb_cut_w / 2 + 0.5);
    pillar_x1  = max(cradle_x1, pillar_x0 + 1.6);
    z_usb_lo   = esp_z0 + 7.5;
    z_usb_hi   = esp_z0 + 21.5;
    z_arch_top = z_usb_hi + 4.0;
    z_bf_top   = front_z + 2.0;
    translate([0, y_bot_edge, 0])
        rotate([90, 0, 0])
            linear_extrude(height=cheek_t)
                polygon([
                    [clip_x0,          wall - 0.2],
                    [pillar_x1,        wall - 0.2],
                    [pillar_x1,        z_bf_top],
                    [clip_x0,          z_bf_top],
                    [clip_x0,          z_usb_hi],
                    [clip_x0 + 4.0,    z_arch_top],
                    [pillar_x0 - 4.0,  z_arch_top],
                    [pillar_x0,        z_usb_hi],
                    [pillar_x0,        z_usb_lo],
                    [clip_x0,          z_usb_lo]
                ]);
    // Front-bottom -X cradle (chip side: 2.5 mm inside 4.0 mm clear end, 45-deg support-free underside)
    translate([cradle_x0, y_bot_edge, 0])
        rotate([90, 0, 90])
            linear_extrude(height=cradle_w)
                polygon([
                    [-0.2,         front_z - 3.8],
                    [0,            front_z - 3.8],
                    [corner_y_neg, front_z - 3.8 + corner_y_neg],
                    [corner_y_neg, front_z],
                    [-0.2,         front_z]
                ]);
    // Front-bottom +X cradle (header side: strictly inside Z = front_z - 1.8 .. front_z, clear of yellow header base!)
    translate([slot_x1, y_bot_edge, 0])
        rotate([90, 0, 90])
            linear_extrude(height=cradle_w)
                polygon([
                    [-0.2,         front_z - 1.8],
                    [0,            front_z - 1.8],
                    [corner_y_pos, front_z - 1.8 + corner_y_pos],
                    [corner_y_pos, front_z],
                    [-0.2,         front_z]
                ]);
    // Front-bottom drop-in snap barb at X = slot_x0 .. slot_x1 (flat catch at Z = front_z + 0.15, clear of cradles)
    esp_dropin_barb(slot_x0, slot_x1 - slot_x0, y_bot_edge, dir_y=-1, z_catch=front_z + 0.15);

    // 3. Top end wall (outside PCB, resists USB-C removal) + asymmetric front corner cradles + flexible cantilever snap barb
    translate([0, y_top_edge + cheek_t, 0])
        rotate([90, 0, 0])
            linear_extrude(height=cheek_t)
                polygon([
                    [clip_x0,   wall - 0.2],
                    [cradle_x1, wall - 0.2],
                    [cradle_x1, z_bf_top],
                    [cradle_x0, z_bf_top],
                    [cradle_x0, 18.0],
                    [clip_x0,   18.0]
                ]);
    // Front-top -X cradle (chip side: 2.5 mm inside 4.0 mm clear end)
    translate([cradle_x0, y_top_edge, 0])
        rotate([90, 0, 90])
            linear_extrude(height=cradle_w)
                polygon([
                    [0.2,           front_z - 3.8],
                    [0,             front_z - 3.8],
                    [-corner_y_neg, front_z - 3.8 + corner_y_neg],
                    [-corner_y_neg, front_z],
                    [0.2,           front_z]
                ]);
    // Front-top +X cradle (header side: strictly inside Z = front_z - 1.8 .. front_z, clear of yellow header base!)
    translate([slot_x1, y_top_edge, 0])
        rotate([90, 0, 90])
            linear_extrude(height=cradle_w)
                polygon([
                    [0.2,           front_z - 1.8],
                    [0,             front_z - 1.8],
                    [-corner_y_pos, front_z - 1.8 + corner_y_pos],
                    [-corner_y_pos, front_z],
                    [0.2,           front_z]
                ]);
    // Front-top drop-in snap barb at X = slot_x0 .. slot_x1 (clear of cradles by 0.15 mm in Z)
    esp_dropin_barb(slot_x0, slot_x1 - slot_x0, y_top_edge, dir_y=1, z_catch=front_z + 0.15);
}

// Rounded stadium-shaped USB-C port cutout on the bottom wall (centered on -X socket at X = esp_pcb_x0 - 1.6)
module esp_usbc_cutout(esp_pcb_x0, esp_z0, usb_center_z, usb_cut_w, usb_cut_d, wall, clearance) {
    usb_cx = max(wall + clearance + usb_cut_w / 2, esp_pcb_x0 - 1.6);
    usb_cz = esp_z0 + usb_center_z;
    usb_r  = usb_cut_w / 2;
    usb_dz = max(0, (usb_cut_d - usb_cut_w) / 2);
    hull() {
        for (dz = [-usb_dz, usb_dz]) {
            translate([usb_cx, -0.1, usb_cz + dz])
                rotate([-90, 0, 0])
                    cylinder(r=usb_r, h=wall + 0.2);
        }
    }
}

// Visual mockup of Waveshare ESP32 Driver Board (Assembly Preview only)
module esp_board_mockup(esp_pcb_x0, esp_pcb_x1, esp_pcb_t, esp_total_t, esp_y0, esp_h, esp_z0, esp_d, usb_center_z) {
    %color("DarkBlue")
        translate([esp_pcb_x0, esp_y0, esp_z0])
            cube([esp_pcb_t, esp_h, esp_d]);
    // ESP32-WROOM shield & chips on -X side (up to 4.4 mm tall)
    %color("Silver")
        translate([esp_pcb_x0 - (esp_total_t - esp_pcb_t), esp_y0 + 14.0, esp_z0 + 4.0])
            cube([esp_total_t - esp_pcb_t, 28.0, 22.0]);
    // Centered non-protruding USB-C socket on -X side
    %color("DimGray")
        translate([esp_pcb_x0 - 3.2, esp_y0, esp_z0 + usb_center_z - 4.5])
            cube([3.2, 7.5, 9.0]);
    // 2x inward-facing (+X) yellow-base Dupont header rows (2.0 mm inset from back & front long edges)
    for (hz = [esp_z0 + 2.0, esp_z0 + esp_d - 2.0 - 2.54]) {
        %color("Gold")
            translate([esp_pcb_x1, esp_y0 + 1.2, hz])
                cube([2.5, esp_h - 2.4, 2.54]);
        %color("Silver")
            translate([esp_pcb_x1 + 2.5, esp_y0 + 1.2, hz + 0.95])
                cube([6.0, esp_h - 2.4, 0.64]);
    }
}

// ==========================================
// DISPLAY RETAINER (2x Clip-In Arched PETG Spring Bars)
// ==========================================
module retainer_clips(rx, retainer_bar_w, retainer_bar_t, enc_d, wall, epd_y0, epd_h) {
    clip_w      = retainer_bar_w + 1.0;
    z_in        = enc_d - wall;
    z_slot_back = z_in - (retainer_bar_t + 0.25);
    z_bot_tip   = z_slot_back - 1.6;
    y_top_in    = epd_y0 + epd_h + 2.4;
    y_top_out   = y_top_in + 1.7;

    translate([rx - clip_w / 2, 0, 0])
        rotate([90, 0, 90])
            linear_extrude(height=clip_w) {
                // Bottom fixed L-pocket fused to inner front plate & bottom wall (45-deg support-free undercut)
                polygon([
                    [wall - 0.2, z_in + 0.2],
                    [wall + 1.4, z_in + 0.2],
                    [wall + 1.4, z_slot_back],
                    [wall + 3.0, z_bot_tip],
                    [wall - 0.2, z_bot_tip]
                ]);

                // Top flexible PETG snap-hook (steep 60-deg catch ledge + 45-deg lead-in chamfer)
                polygon([
                    [y_top_out,       z_in + 0.2],
                    [y_top_in,        z_in + 0.2],
                    [y_top_in,        z_slot_back],
                    [y_top_in - 1.3,  z_slot_back - 0.75],
                    [y_top_in - 1.3,  z_slot_back - 1.15],
                    [y_top_in,        z_slot_back - 2.45],
                    [y_top_out,       z_slot_back - 2.45]
                ]);
            }
}

// 2D (Y, Z) profile of one arched PETG spring bar (reused in assembly and flat printable layout)
module retainer_bar_profile_2d(retainer_bar_t, enc_d, wall, epd_y0, epd_h, epd_back_z, retainer_preload) {
    z_in        = enc_d - wall;
    z_end_back  = z_in - (retainer_bar_t + 0.15);
    z_end_front = z_end_back + retainer_bar_t;
    z_pad_front = epd_back_z + retainer_preload;
    z_pad_back  = z_pad_front - retainer_bar_t;

    y_bot   = wall + 1.55;
    y_top   = epd_y0 + epd_h + 2.25;
    y_mid   = epd_y0 + epd_h / 2;
    y_end1  = y_bot + 2.5;
    y_end2  = y_top - 2.5;
    y_pad1  = y_mid - 7.0;
    y_pad2  = y_mid + 7.0;

    polygon([
        [y_bot,  z_end_back],
        [y_end1, z_end_back],
        [y_pad1, z_pad_back],
        [y_pad2, z_pad_back],
        [y_end2, z_end_back],
        [y_top,  z_end_back],
        [y_top,  z_end_front],
        [y_end2, z_end_front],
        [y_pad2, z_pad_front],
        [y_pad1, z_pad_front],
        [y_end1, z_end_front],
        [y_bot,  z_end_front]
    ]);
}

module display_retainer_bars(retainer_xs, retainer_bar_w, retainer_bar_t, enc_d, wall, epd_y0, epd_h, epd_back_z, retainer_preload) {
    for (rx = retainer_xs) {
        translate([rx - retainer_bar_w / 2, 0, 0])
            rotate([90, 0, 90])
                linear_extrude(height=retainer_bar_w)
                    retainer_bar_profile_2d(retainer_bar_t, enc_d, wall, epd_y0, epd_h, epd_back_z, retainer_preload);
    }
}

// Print both arched PETG spring bars flat on their sides so extrusion lines follow the flexing arch
module display_retainer_bars_printable(retainer_bar_w, retainer_bar_t, enc_d, wall, epd_y0, epd_h, epd_back_z, retainer_preload) {
    z_ref = enc_d - wall - (retainer_bar_t + 0.15);
    y_ref = wall + 1.55;
    for (i = [0, 1]) {
        translate([0, i * 10.0, 0])
            linear_extrude(height=retainer_bar_w)
                translate([-y_ref, -z_ref])
                    retainer_bar_profile_2d(retainer_bar_t, enc_d, wall, epd_y0, epd_h, epd_back_z, retainer_preload);
    }
}

// ==========================================
// E-PAPER FRONT BEZEL POCKET & FPC RAMP
// ==========================================
// Optional raised rim only if epd_bezel_t + epd_t exceeds wall thickness
module epd_extra_rim(epd_x0, epd_y0, epd_w, epd_h, epd_t, epd_bezel_t, epd_fpc_w, fpc_local_y0, enc_d, wall, clearance) {
    extra_rim_h = max(0, (epd_bezel_t + epd_t) - wall);
    if (extra_rim_h > 0.05) {
        translate([epd_x0 - 2.0, epd_y0 - 2.0, enc_d - wall - extra_rim_h]) {
            difference() {
                cube([epd_w + 4.0, epd_h + 4.0, extra_rim_h + 0.2]);
                translate([2.0 - clearance, 2.0 - clearance, -0.1])
                    cube([epd_w + 2 * clearance, epd_h + 2 * clearance, extra_rim_h + 0.4]);
                // Left notch for FPC ribbon
                translate([-0.1, 2.0 + fpc_local_y0 - 1.0, -0.1])
                    cube([2.4, epd_fpc_w + 2.0, extra_rim_h + 0.4]);
            }
        }
    }
}

// Active display window cutout + recessed glass pocket + centered/offset FPC exit ramp
module epd_front_cutout_and_pocket(epd_x0, epd_y0, epd_w, epd_h, epd_vis_x0, epd_vis_y0, epd_vis_w, epd_vis_h, epd_bezel_t, epd_front_z, epd_fpc_w, fpc_local_y0, esp_pcb_x0, enc_d, wall, clearance) {
    // Active display window cutout
    translate([epd_vis_x0, epd_vis_y0, enc_d - wall - 0.2])
        cube([epd_vis_w, epd_vis_h, wall + 0.4]);

    // Recessed glass pocket thinning front bezel to epd_bezel_t so display sits close to front
    if (epd_bezel_t < wall - 0.05) {
        translate([epd_x0 - clearance, epd_y0 - clearance, enc_d - wall - 0.1])
            cube([epd_w + 2 * clearance, epd_h + 2 * clearance, (wall - epd_bezel_t) + 0.1]);

        // Deep FPC exit channel extending toward the ESP32 (flush with glass pocket floor) + smooth exit ramp
        fpc_slot_w  = epd_fpc_w + 2.0;
        fpc_y0      = epd_y0 + fpc_local_y0 - 1.0;
        fpc_flat_x0 = max(wall + 5.5, esp_pcb_x0);
        fpc_ramp_x0 = max(wall + 2.5, fpc_flat_x0 - 3.5);
        translate([0, fpc_y0 + fpc_slot_w, 0])
            rotate([90, 0, 0])
                linear_extrude(height=fpc_slot_w)
                    polygon([
                        [fpc_ramp_x0,              enc_d - wall - 0.1],
                        [epd_x0 - clearance + 0.2, enc_d - wall - 0.1],
                        [epd_x0 - clearance + 0.2, epd_front_z],
                        [fpc_flat_x0,              epd_front_z]
                    ]);
    }
}

// Visual mockup of E-Paper glass + active red titlebar + FPC ribbon (Assembly Preview only)
module epd_panel_mockup(epd_x0, epd_y0, epd_w, epd_h, epd_t, epd_vis_x0, epd_vis_y0, epd_vis_w, epd_vis_h, epd_front_z, epd_back_z, epd_fpc_w, fpc_local_y0, esp_pcb_x0) {
    %color("White")
        translate([epd_x0, epd_y0, epd_back_z])
            cube([epd_w, epd_h, epd_t]);
    %color("Crimson")
        translate([epd_vis_x0, epd_vis_y0 + epd_vis_h - 6.0, epd_back_z + 0.05])
            cube([epd_vis_w * 0.72, 6.0, epd_t]);
    %color("DarkOrange")
        translate([esp_pcb_x0 - 1.0, epd_y0 + fpc_local_y0, epd_front_z - 0.35])
            cube([epd_x0 - (esp_pcb_x0 - 1.0), epd_fpc_w, 0.2]);
}

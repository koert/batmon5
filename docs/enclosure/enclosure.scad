// ES3C28P Battery Monitor Enclosure
// Parametric OpenSCAD design for the lcdwiki ES3C28P board
// Board: ESP32-S3 N16R8, 2.8" ILI9341V 240x320 IPS, FT6336G touch
// Reference: https://www.lcdwiki.com/2.8inch_ESP32-S3_Display

// ============================================================================
// PARAMETERS - Adjust these to match your actual board measurements
// ============================================================================

// --- Board Dimensions (measure your board and update these) ---
board_width = 90;       // Board width (X) - typical ~90mm for 2.8" boards
board_height = 55;      // Board height (Y) - typical ~55mm
board_thickness = 1.6;  // PCB thickness (standard 1.6mm)

// --- Display Cutout ---
// The 2.8" display active area: 2.8" diagonal = 57.6mm x 43.2mm (4:3 aspect)
// The display module/glass is larger. Adjust to match your board.
display_width = 70;     // Display module width (X) - visible glass/module
display_height = 50;    // Display module height (Y)
display_corner_radius = 2;  // Display corner radius

// --- Enclosure Walls ---
wall_thickness = 3;         // Wall thickness
bottom_thickness = 2.5;     // Bottom wall thickness
top_thickness = 2.5;        // Top wall thickness (lid)
corner_radius = 4;          // Outer corner radius
inner_corner_radius = 2;    // Inner corner radius (wall_thickness - inner)

// --- Mounting ---
screw_diameter = 3.2;       // M3 screw clearance hole
screw_head_diameter = 6;    // M3 screw head countersink
screw_head_depth = 2.5;     // Countersink depth
mounting_hole_offset = 5;   // Distance from board edge to mounting hole center

// --- USB-C Cutout ---
usb_width = 12;             // USB-C port width
usb_height = 7.5;           // USB-C port height
usb_depth = 8;              // USB-C port depth (into wall)
usb_from_bottom = 2;        // Distance from board bottom edge to USB port bottom

// --- microSD Card Slot Cutout ---
sd_width = 25;              // microSD slot width
sd_height = 4;              // microSD slot height
sd_depth = 8;               // Cutout depth
sd_from_bottom = 2;         // Distance from board bottom edge

// --- Expansion Header (4-pin) ---
exp_width = 10;             // 4-pin header width (2.54mm * 4 = 10.16mm)
exp_height = 6;             // Header height
exp_depth = 8;              // Cutout depth
exp_from_bottom = 2;        // Distance from board bottom edge

// --- I2C Header (external connector) ---
i2c_width = 10;             // 4-pin I2C header
i2c_height = 6;
i2c_depth = 8;
i2c_from_bottom = 2;

// --- Battery Connector (if on board edge) ---
bat_width = 8;
bat_height = 6;
bat_depth = 8;
bat_from_bottom = 2;

// --- Button Cutouts ---
btn_diameter = 6;           // Boot button diameter
btn_depth = 4;
btn_from_edge = 3;          // From board edge

// --- WS2812 LED Window ---
led_diameter = 4;
led_window_depth = 1.5;     // Thin window for light transmission

// --- Ventilation Holes ---
vent_hole_diameter = 2.5;
vent_hole_spacing = 5;
vent_rows = 3;
vent_cols = 6;

// --- Lid Features ---
lid_overlap = 1.5;          // How much lid overlaps base
lid_screw_count = 4;        // Number of lid screws (2 or 4)
lid_screw_from_corner = 8;  // Distance from corner

// --- Text/Logo ---
show_text = true;
text_size = 3.5;
text_depth = 0.6;
text_string = "batmon5";

// ============================================================================
// DERIVED DIMENSIONS
// ============================================================================

inner_width = board_width + 2 * wall_thickness;
inner_height = board_height + 2 * wall_thickness;
inner_depth = board_thickness + 1;  // Small clearance above board

outer_width = inner_width + 2 * wall_thickness;
outer_height = inner_height + 2 * wall_thickness;
outer_depth = bottom_thickness + inner_depth + top_thickness;

total_height = outer_depth;

// Mounting hole positions (from center)
mount_x = (board_width / 2) - mounting_hole_offset;
mount_y = (board_height / 2) - mounting_hole_offset;

// ============================================================================
// MODULES
// ============================================================================

module rounded_box(w, h, d, r, center=true) {
    if (center) {
        translate([-w/2, -h/2, 0])
            minkowski() {
                cube([w - 2*r, h - 2*r, d]);
                cylinder(r=r, h=0.01);
            }
    } else {
        minkowski() {
            cube([w - 2*r, h - 2*r, d]);
            cylinder(r=r, h=0.01);
        }
    }
}

module rounded_box_hollow(outer_w, outer_h, outer_d, wall, r, center=true) {
    inner_w = outer_w - 2*wall;
    inner_h = outer_h - 2*wall;
    inner_d = outer_d - wall;  // Open top

    difference() {
        if (center) translate([-outer_w/2, -outer_h/2, 0]);
        rounded_box(outer_w, outer_h, outer_d, r, center=false);

        if (center) translate([-inner_w/2, -inner_h/2, wall]);
        else translate([wall, wall, wall]);
        rounded_box(inner_w, inner_h, inner_d + 1, inner_corner_radius, center=false);
    }
}

module countersunk_hole(d_screw, d_head, depth) {
    difference() {
        cylinder(d=d_screw, h=depth + 10, center=true);
        translate([0, 0, -depth/2])
            cylinder(d1=d_screw, d2=d_head, h=depth, center=true);
    }
}

module mounting_holes() {
    // Four corner mounting holes
    for (x = [-mount_x, mount_x], y = [-mount_y, mount_y]) {
        translate([x, y, bottom_thickness])
            countersunk_hole(screw_diameter, screw_head_diameter, screw_head_depth);
    }
}

module usb_cutout() {
    // USB-C port on bottom edge (short side)
    translate([0, -inner_height/2 + wall_thickness + usb_from_bottom + usb_height/2, bottom_thickness])
        cube([usb_width, usb_height, usb_depth + wall_thickness], center=true);
}

module sd_cutout() {
    // microSD slot on bottom edge
    translate([-inner_width/2 + wall_thickness + sd_width/2 + 3, -inner_height/2 + wall_thickness + sd_from_bottom + sd_height/2, bottom_thickness])
        cube([sd_width, sd_height, sd_depth + wall_thickness], center=true);
}

module exp_cutout() {
    // Expansion header on bottom edge
    translate([inner_width/2 - wall_thickness - exp_width/2 - 3, -inner_height/2 + wall_thickness + exp_from_bottom + exp_height/2, bottom_thickness])
        cube([exp_width, exp_height, exp_depth + wall_thickness], center=true);
}

module i2c_cutout() {
    // I2C header on left edge
    translate([-inner_width/2 + wall_thickness + i2c_width/2, -inner_height/2 + wall_thickness + i2c_from_bottom + i2c_height/2, bottom_thickness])
        cube([i2c_width, i2c_height, i2c_depth + wall_thickness], center=true);
}

module boot_button_cutout() {
    // Boot button on left edge (typically near corner)
    translate([-inner_width/2 + wall_thickness + btn_from_edge, inner_height/2 - wall_thickness - btn_from_edge, bottom_thickness])
        cylinder(d=btn_diameter, h=btn_depth + wall_thickness, center=true);
}

module led_window() {
    // WS2812 LED window on front face
    // Position: typically near top-right of board
    translate([inner_width/2 - wall_thickness - 5, inner_height/2 - wall_thickness - 5, bottom_thickness + inner_depth - led_window_depth])
        cylinder(d=led_diameter, h=led_window_depth, center=true);
}

module ventilation() {
    // Ventilation holes on back/bottom
    spacing = vent_hole_spacing;
    start_x = -(vent_cols - 1) * spacing / 2;
    start_y = -(vent_rows - 1) * spacing / 2;

    for (ix = [0:vent_cols-1], iy = [0:vent_rows-1]) {
        translate([start_x + ix * spacing, start_y + iy * spacing, bottom_thickness/2])
            cylinder(d=vent_hole_diameter, h=bottom_thickness, center=true);
    }
}

module text_label() {
    if (show_text) {
        translate([0, 0, bottom_thickness + inner_depth + top_thickness - text_depth/2])
            linear_extrude(height=text_depth)
                text(text_string, size=text_size, halign="center", valign="center", font="Liberation Sans:style=Bold");
    }
}

// ============================================================================
// BASE (Bottom Part)
// ============================================================================

module base() {
    difference() {
        // Main base shell
        rounded_box_hollow(outer_width, outer_height, bottom_thickness + inner_depth, wall_thickness, corner_radius);

        // Board cavity (where PCB sits)
        translate([0, 0, bottom_thickness])
            rounded_box(board_width + 1, board_height + 1, inner_depth + 1, inner_corner_radius);

        // Mounting holes for PCB standoffs
        mounting_holes();

        // Cutouts for connectors
        usb_cutout();
        sd_cutout();
        exp_cutout();
        i2c_cutout();

        // Boot button
        boot_button_cutout();

        // Ventilation holes in bottom
        ventilation();

        // LED window
        led_window();
    }
}

// ============================================================================
// LID (Top Part)
// ============================================================================

module lid() {
    difference() {
        // Main lid shell
        translate([0, 0, outer_depth - top_thickness])
            rounded_box_hollow(outer_width - 2*lid_overlap, outer_height - 2*lid_overlap, top_thickness, wall_thickness, corner_radius);

        // Lid screw holes (countersunk from top)
        if (lid_screw_count == 4) {
            screw_offset_x = outer_width/2 - wall_thickness - lid_screw_from_corner;
            screw_offset_y = outer_height/2 - wall_thickness - lid_screw_from_corner;
            for (x = [-screw_offset_x, screw_offset_x], y = [-screw_offset_y, screw_offset_y]) {
                translate([x, y, outer_depth - top_thickness])
                    countersunk_hole(screw_diameter, screw_head_diameter, top_thickness - 0.5);
            }
        } else if (lid_screw_count == 2) {
            // Two screws on short edges
            screw_offset_x = 0;
            screw_offset_y = outer_height/2 - wall_thickness - lid_screw_from_corner;
            for (y = [-screw_offset_y, screw_offset_y]) {
                translate([screw_offset_x, y, outer_depth - top_thickness])
                    countersunk_hole(screw_diameter, screw_head_diameter, top_thickness - 0.5);
            }
        }

        // Text label on lid
        text_label();
    }
}

// ============================================================================
// RENDER
// ============================================================================

// Uncomment one of these to render individual parts:
// base();
// lid();

// Render both parts side by side for printing layout
// translate([-outer_width - 10, 0, 0]) base();
// translate([outer_width + 10, 0, 0]) lid();

// Default: show assembled view
assembly = true;

if (assembly) {
    base();
    lid();
} else {
    // Exploded view for inspection
    base();
    translate([0, 0, outer_depth + 10]) lid();
}

// ============================================================================
// MEASUREMENT HELPERS (uncomment to visualize key dimensions)
// ============================================================================

// Board outline
// translate([0, 0, bottom_thickness + 0.1])
//     color([1, 0, 0, 0.3]) cube([board_width, board_height, 0.2], center=true);

// Display cutout outline
// translate([0, 0, bottom_thickness + inner_depth - 0.1])
//     color([0, 1, 0, 0.5]) cube([display_width, display_height, 0.2], center=true);

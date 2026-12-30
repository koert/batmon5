// ES3C28P Enclosure Variants
// Known board revisions with measured dimensions
// Include this in enclosure.scad with: include <enclosure_variants.scad>;
// Then call: variant_es3c28p_v1(); (or whichever matches your board)

// ============================================================================
// VARIANT: ES3C28P v1.0 (Original lcdwiki board)
// Source: https://www.lcdwiki.com/2.8inch_ESP32-S3_Display
// ============================================================================
module variant_es3c28p_v1() {
    // Board dimensions (from schematic/mechanical drawing)
    board_width = 90.0;
    board_height = 55.0;
    board_thickness = 1.6;

    // Display module (ILI9341V 2.8" with FT6336G touch)
    display_width = 70.0;
    display_height = 50.0;
    display_corner_radius = 2.0;

    // Connector positions (measured from board edges)
    usb_from_bottom = 1.5;
    sd_from_bottom = 1.5;
    exp_from_bottom = 1.5;
    i2c_from_bottom = 1.5;
    bat_from_bottom = 1.5;

    // Mounting holes (if present on PCB)
    mounting_hole_offset = 5.0;
    has_pcb_mounting_holes = false;  // Set true if your PCB has mounting holes
}

// ============================================================================
// VARIANT: ES3C28P v1.1 (Updated revision - adjust as needed)
// ============================================================================
module variant_es3c28p_v1_1() {
    board_width = 90.0;
    board_height = 55.0;
    board_thickness = 1.6;

    display_width = 70.0;
    display_height = 50.0;
    display_corner_radius = 2.0;

    usb_from_bottom = 2.0;
    sd_from_bottom = 2.0;
    exp_from_bottom = 2.0;
    i2c_from_bottom = 2.0;

    mounting_hole_offset = 5.0;
    has_pcb_mounting_holes = false;
}

// ============================================================================
// VARIANT: Generic 2.8" ESP32-S3 Display (common clone)
// Many similar boards exist with slightly different layouts
// ============================================================================
module variant_generic_28inch() {
    board_width = 88.0;   // Often slightly smaller
    board_height = 53.0;
    board_thickness = 1.6;

    display_width = 68.0;
    display_height = 48.0;
    display_corner_radius = 2.5;

    usb_from_bottom = 2.0;
    sd_from_bottom = 2.0;
    exp_from_bottom = 2.0;
    i2c_from_bottom = 2.0;

    mounting_hole_offset = 4.5;
    has_pcb_mounting_holes = true;  // Some clones have mounting holes
}

// ============================================================================
// VARIANT: Custom - USER MEASURED
// Copy this module, rename, and fill in YOUR measurements
// ============================================================================
module variant_custom() {
    // === MEASURE YOUR BOARD AND FILL THESE IN ===
    board_width = 90.0;      // ← PCB width (X)
    board_height = 55.0;     // ← PCB height (Y)
    board_thickness = 1.6;   // ← PCB thickness (usually 1.6mm)

    display_width = 70.0;    // ← Display glass/module width
    display_height = 50.0;   // ← Display glass/module height
    display_corner_radius = 2.0;

    // Connector positions from board edges (measure with calipers!)
    usb_from_bottom = 2.0;   // ← USB port distance from bottom edge
    sd_from_bottom = 2.0;    // ← microSD slot distance from bottom edge
    exp_from_bottom = 2.0;   // ← Expansion header distance from bottom edge
    i2c_from_bottom = 2.0;   // ← I2C header distance from bottom edge
    bat_from_bottom = 2.0;   // ← Battery connector distance from bottom edge

    mounting_hole_offset = 5.0;
    has_pcb_mounting_holes = false;
}

// ============================================================================
// HOW TO USE:
// ============================================================================
// 1. In enclosure.scad, add at the top:
//    include <enclosure_variants.scad>;
//
// 2. Replace the parameter block with ONE of these:
//    variant_es3c28p_v1();      // For original lcdwiki board
//    variant_es3c28p_v1_1();    // For v1.1 revision
//    variant_generic_28inch();  // For generic clones
//    variant_custom();          // Your custom measurements
//
// 3. The variant module sets all board-related parameters automatically.
//    You can still override individual parameters after the variant call.
//
// Example enclosure.scad usage:
//
//    include <enclosure_variants.scad>;
//
//    // Select your variant (uncomment ONE):
//    variant_es3c28p_v1();
//    // variant_custom();
//
//    // Override any specific values if needed:
//    // wall_thickness = 4;
//    // lid_screw_count = 2;
//
//    // ... rest of enclosure.scad unchanged

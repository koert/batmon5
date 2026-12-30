# ES3C28P Battery Monitor Enclosure

Parametric 3D printable enclosure for the lcdwiki ES3C28P board (ESP32-S3 with 2.8" ILI9341V capacitive touch display).

## Files

All files are in `docs/enclosure/`:

| File | Description |
|------|-------------|
| `enclosure.scad` | OpenSCAD parametric source |
| `enclosure_variants.scad` | Known board variant dimensions |
| `enclosure_freecad.FCMacro` | FreeCAD PartDesign macro (parametric, editable history) |
| `enclosure_freecad_simple.py` | FreeCAD Part workbench script (simpler, no history) |
| `build_enclosure.sh` | Helper script to generate STLs from OpenSCAD |
| `base.stl` / `lid.stl` | Generated STLs (after rendering) |
| `base.step` / `lid.step` | Generated STEP files (from FreeCAD) |

## Quick Start

### Option A: OpenSCAD (Script-based)

### 1. Install OpenSCAD
```bash
# Ubuntu/WSL
sudo apt update && sudo apt install openscad

# Or download from https://openscad.org/downloads.html
```

### 2. Measure Your Board
**Before printing, measure your actual board and update the parameters at the top of `enclosure.scad`:**

| Parameter | Description | How to Measure |
|-----------|-------------|----------------|
| `board_width` | PCB width (X axis) | Calipers across board |
| `board_height` | PCB height (Y axis) | Calipers across board |
| `board_thickness` | PCB thickness | Usually 1.6mm |
| `display_width` | Display glass/module width | Visible display area |
| `display_height` | Display glass/module height | Visible display area |

### 3. Generate STLs
```bash
# From the project directory
./build_enclosure.sh

# Or manually:
openscad -o base.stl -D 'assembly=false' enclosure.scad
openscad -o lid.stl -D 'assembly=false' enclosure.scad

# Or use the GUI: File → Export → Export as STL
```

### Option B: FreeCAD (GUI/Parametric)

FreeCAD provides a visual parametric workflow where you can modify dimensions and see updates in real-time.

#### Using the PartDesign Macro (`enclosure_freecad.FCMacro`)
1. Open FreeCAD
2. **Macro → Macros → Create** → name it `enclosure` → paste contents of `enclosure_freecad.FCMacro` → **Execute**
3. Or save as `.FCMacro` file and run via **Macro → Macros → Execute**
4. Creates a document with editable "Base" and "Lid" bodies in PartDesign workbench
5. Modify parameters in the `PARAMS` dictionary at the top, re-run macro

#### Using the Simple Part Script (`enclosure_freecad_simple.py`)
1. Open FreeCAD
2. **Macro → Macros → Execute** → select `enclosure_freecad_simple.py`
2. Or run headless: `FreeCADCmd enclosure_freecad_simple.py`
3. Creates "Base" and "Lid" Part objects
4. Edit the `P` dictionary at the top of the script, re-run
5. Exports both STL and STEP files automatically

### 4. Print Settings (Recommended)
- **Material**: PETG (heat resistant) or ASA (UV resistant for outdoor use)
- **Layer height**: 0.2mm
- **Infill**: 20-30% (gyroid or cubic)
- **Perimeters**: 3-4
- **Supports**: None needed (designed for support-free printing)
- **Brim**: 5-10mm for bed adhesion
- **Bed temp**: 70-80°C (PETG) / 90-100°C (ASA)

## Design Features

### Base (Bottom Half)
- ✅ PCB mounting standoffs with M3 countersunk holes
- ✅ USB-C cutout (bottom edge)
- ✅ microSD card slot cutout (bottom edge)
- ✅ 4-pin expansion header cutout (bottom edge)
- ✅ I2C external connector cutout (left edge)
- ✅ Boot button access hole (left edge)
- ✅ WS2812 LED light window (front face)
- ✅ Ventilation holes (bottom)
- ✅ Rounded corners for strength and aesthetics

### Lid (Top Half)
- ✅ Overlapping lip for dust/moisture resistance
- ✅ M3 countersunk screws (2 or 4, configurable)
- ✅ Optional text label ("batmon5")
- ✅ Display window cutout (matches display size)

## Customization

Edit the parameters at the top of `enclosure.scad`:

```openscad
// Key dimensions to verify on your hardware
board_width = 90;       // ← MEASURE THIS
board_height = 55;      // ← MEASURE THIS
display_width = 70;     // ← MEASURE THIS
display_height = 50;    // ← MEASURE THIS

// Wall thickness (increase for strength)
wall_thickness = 3;

// Mounting hole positions
mounting_hole_offset = 5;

// Connector positions (adjust if your board differs)
usb_from_bottom = 2;
sd_from_bottom = 2;
```

## Assembly

1. **Test fit** the PCB in the base - adjust `board_width`/`board_height` if tight
2. **Insert M3 threaded inserts** into base mounting holes (heat-set recommended)
3. **Place PCB** on standoffs, secure with M3 screws
4. **Align lid** and secure with M3 screws
5. **Optional**: Add gasket (TPU filament or rubber) between base and lid for IP rating

## Hardware Needed

- 4× M3×6mm countersunk screws (lid)
- 4× M3×8mm screws + 4× M3 threaded inserts (PCB mounting)
- Or: 4× M3×12mm heat-set threaded inserts + 4× M3×6mm screws

## Known Board Variants

The ES3C28P has several revisions. Key differences:
- **USB position**: May be on short or long edge
- **Header positions**: Expansion/I2C headers may vary
- **Mounting holes**: Some revisions have PCB mounting holes, others don't

**Always measure your specific board before printing!**

## FreeCAD-Specific Notes

### PartDesign vs Part Workbench
- **`enclosure_freecad.FCMacro`**: Uses PartDesign (history-based, parametric). You get a feature tree you can edit. Better for iterative design.
- **`enclosure_freecad_simple.py`**: Uses Part (CSG solids). Simpler, no history, but faster to run and easier to understand.

### Adding Text in FreeCAD
The macros don't include text (FreeCAD text requires Draft Workbench). To add "batmon5" label:
1. Switch to **Draft Workbench**
2. Select lid top face
3. **Draft → ShapeString** → type "batmon5" → set font/size
4. Switch to **PartDesign Workbench**
5. Create **Pocket** from ShapeString → set depth to 0.6mm

### Exporting for Slicers
- **STL**: `Mesh → Export` or the scripts auto-export
- **STEP**: `File → Export → STEP` (better for CAD sharing)
- **3MF**: `File → Export → 3MF` (includes metadata)

### Parametric Updates in PartDesign
After modifying `PARAMS` in the macro:
1. Re-run macro (creates new document)
2. Or manually edit each sketch's constraints
3. Use **Spreadsheet** workbench for linked parameters (advanced)

## License

MIT License - Feel free to modify and share.

## References

- Board: https://www.lcdwiki.com/2.8inch_ESP32-S3_Display
- Schematic: https://www.lcdwiki.com/res/ES3C28P/2.8inch_ESP32-S3_Display_Schematic.pdf
- Firmware: This repository (`batmon5`)
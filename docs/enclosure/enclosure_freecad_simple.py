#!/usr/bin/env python3
"""
ES3C28P Enclosure Generator for FreeCAD
Run inside FreeCAD:
  - Macro → Macros → Execute → select this file
  - Or: FreeCADCmd enclosure_freecad_simple.py (headless)

Generates parametric base and lid as Part objects.
"""

import FreeCAD as App
import Part
from FreeCAD import Vector

# ============================================================================
# PARAMETERS - EDIT THESE TO MATCH YOUR BOARD
# ============================================================================

P = {
    # Board (MEASURE YOURS!)
    "board_width": 90.0,
    "board_height": 55.0,
    "board_thickness": 1.6,

    # Display
    "display_width": 70.0,
    "display_height": 50.0,
    "display_corner_r": 2.0,

    # Walls
    "wall": 3.0,
    "bottom": 2.5,
    "top": 2.5,
    "corner_r": 4.0,
    "inner_corner_r": 2.0,

    # Mounting
    "screw_d": 3.2,
    "screw_head_d": 6.0,
    "screw_head_h": 2.5,
    "mount_offset": 5.0,

    # Connectors (position from board edges)
    "usb_w": 12.0, "usb_h": 7.5, "usb_d": 8.0, "usb_y": 2.0,
    "sd_w": 25.0, "sd_h": 4.0, "sd_d": 8.0, "sd_y": 2.0,
    "exp_w": 10.0, "exp_h": 6.0, "exp_d": 8.0, "exp_y": 2.0,
    "i2c_w": 10.0, "i2c_h": 6.0, "i2c_d": 8.0, "i2c_y": 2.0,

    # Button
    "btn_d": 6.0, "btn_dpt": 4.0, "btn_edge": 3.0,

    # LED
    "led_d": 4.0, "led_dpt": 1.5,

    # Vents
    "vent_d": 2.5, "vent_spacing": 5.0, "vent_rows": 3, "vent_cols": 6,

    # Lid
    "lid_overlap": 1.5,
    "lid_screws": 4,
    "lid_screw_corner": 8.0,
}

# Derived
P["inner_w"] = P["board_width"] + 2*P["wall"]
P["inner_h"] = P["board_height"] + 2*P["wall"]
P["inner_d"] = P["board_thickness"] + 1.0
P["outer_w"] = P["inner_w"] + 2*P["wall"]
P["outer_h"] = P["inner_h"] + 2*P["wall"]
P["outer_d"] = P["bottom"] + P["inner_d"] + P["top"]
P["mount_x"] = P["board_width"]/2 - P["mount_offset"]
P["mount_y"] = P["board_height"]/2 - P["mount_offset"]

def rounded_rect(w, h, r, center=True):
    """Create rounded rectangle wire in XY plane at Z=0"""
    if center:
        x0, y0 = -w/2, -h/2
    else:
        x0, y0 = 0, 0

    edges = []
    # Bottom edge
    edges.append(Part.makeLine(Vector(x0+r, y0, 0), Vector(x0+w-r, y0, 0)))
    # Bottom-right arc
    edges.append(Part.makeCircle(r, Vector(x0+w-r, y0+r, 0), Vector(0,0,1), 0, 90))
    # Right edge
    edges.append(Part.makeLine(Vector(x0+w, y0+r, 0), Vector(x0+w, y0+h-r, 0)))
    # Top-right arc
    edges.append(Part.makeCircle(r, Vector(x0+w-r, y0+h-r, 0), Vector(0,0,1), 90, 180))
    # Top edge
    edges.append(Part.makeLine(Vector(x0+w-r, y0+h, 0), Vector(x0+r, y0+h, 0)))
    # Top-left arc
    edges.append(Part.makeCircle(r, Vector(x0+r, y0+h-r, 0), Vector(0,0,1), 180, 270))
    # Left edge
    edges.append(Part.makeLine(Vector(x0, y0+h-r, 0), Vector(x0, y0+r, 0)))
    # Bottom-left arc
    edges.append(Part.makeCircle(r, Vector(x0+r, y0+r, 0), Vector(0,0,1), 270, 360))

    wire = Part.Wire(edges)
    return wire

def make_face(wire):
    """Create face from wire"""
    return Part.Face(wire)

def extrude(face, height, base_z=0):
    """Extrude face to solid"""
    solid = face.extrude(Vector(0, 0, height))
    if base_z != 0:
        solid.translate(Vector(0, 0, base_z))
    return solid

def countersunk_hole(x, y, z, d_screw, d_head, depth):
    """Create countersunk hole solid at position"""
    cyl = Part.makeCylinder(d_screw/2, depth + 10, Vector(x, y, z - 5))
    cone = Part.makeCone(d_head/2, d_screw/2, depth, Vector(x, y, z))
    return cyl.fuse(cone)

# ============================================================================
# BUILD BASE
# ============================================================================

print("Building base...")

# Outer shell
outer_wire = rounded_rect(P["outer_w"], P["outer_h"], P["corner_r"])
outer_face = make_face(outer_wire)
base_solid = extrude(outer_face, P["bottom"] + P["inner_d"])

# Inner cavity (board pocket)
inner_wire = rounded_rect(P["board_width"]+1, P["board_height"]+1, P["inner_corner_r"])
inner_face = make_face(inner_wire)
inner_solid = extrude(inner_face, P["inner_d"] + 1, P["bottom"])
base_solid = base_solid.cut(inner_solid)

# Mounting holes (4 corners)
for mx, my in [(-P["mount_x"], -P["mount_y"]), (P["mount_x"], -P["mount_y"]),
                (-P["mount_x"], P["mount_y"]), (P["mount_x"], P["mount_y"])]:
    hole = countersunk_hole(mx, my, P["bottom"], P["screw_d"], P["screw_head_d"], P["screw_head_h"])
    base_solid = base_solid.cut(hole)

# USB-C cutout (centered on bottom edge)
usb_y = -P["inner_h"]/2 + P["wall"] + P["usb_y"] + P["usb_h"]/2
usb_wire = rounded_rect(P["usb_w"], P["usb_h"], 1.0)
usb_face = make_face(usb_wire)
usb_solid = extrude(usb_face, P["usb_d"] + P["wall"], P["bottom"])
usb_solid.translate(Vector(0, usb_y, 0))
base_solid = base_solid.cut(usb_solid)

# microSD cutout (bottom-left area)
sd_x = -P["inner_w"]/2 + P["wall"] + P["sd_w"]/2 + 3
sd_y = -P["inner_h"]/2 + P["wall"] + P["sd_y"] + P["sd_h"]/2
sd_wire = rounded_rect(P["sd_w"], P["sd_h"], 0.5)
sd_face = make_face(sd_wire)
sd_solid = extrude(sd_face, P["sd_d"] + P["wall"], P["bottom"])
sd_solid.translate(Vector(sd_x, sd_y, 0))
base_solid = base_solid.cut(sd_solid)

# Expansion header (bottom-right)
exp_x = P["inner_w"]/2 - P["wall"] - P["exp_w"]/2 - 3
exp_y = -P["inner_h"]/2 + P["wall"] + P["exp_y"] + P["exp_h"]/2
exp_wire = rounded_rect(P["exp_w"], P["exp_h"], 0.5)
exp_face = make_face(exp_wire)
exp_solid = extrude(exp_face, P["exp_d"] + P["wall"], P["bottom"])
exp_solid.translate(Vector(exp_x, exp_y, 0))
base_solid = base_solid.cut(exp_solid)

# I2C header (left edge)
i2c_x = -P["inner_w"]/2 + P["wall"] + P["i2c_w"]/2
i2c_y = -P["inner_h"]/2 + P["wall"] + P["i2c_y"] + P["i2c_h"]/2
i2c_wire = rounded_rect(P["i2c_w"], P["i2c_h"], 0.5)
i2c_face = make_face(i2c_wire)
i2c_solid = extrude(i2c_face, P["i2c_d"] + P["wall"], P["bottom"])
i2c_solid.translate(Vector(i2c_x, i2c_y, 0))
base_solid = base_solid.cut(i2c_solid)

# Boot button (left edge, top)
btn_x = -P["inner_w"]/2 + P["wall"] + P["btn_edge"]
btn_y = P["inner_h"]/2 - P["wall"] - P["btn_edge"]
btn_hole = Part.makeCylinder(P["btn_d"]/2, P["btn_dpt"] + P["wall"], Vector(btn_x, btn_y, P["bottom"]))
base_solid = base_solid.cut(btn_hole)

# LED window (front face, top-right)
led_x = P["inner_w"]/2 - P["wall"] - 5
led_y = P["inner_h"]/2 - P["wall"] - 5
led_z = P["bottom"] + P["inner_d"] - P["led_dpt"]
led_hole = Part.makeCylinder(P["led_d"]/2, P["led_dpt"], Vector(led_x, led_y, led_z))
base_solid = base_solid.cut(led_hole)

# Ventilation holes (bottom)
spacing = P["vent_spacing"]
for ix in range(P["vent_cols"]):
    for iy in range(P["vent_rows"]):
        vx = -(P["vent_cols"]-1)*spacing/2 + ix*spacing
        vy = -(P["vent_rows"]-1)*spacing/2 + iy*spacing
        vent = Part.makeCylinder(P["vent_d"]/2, P["bottom"], Vector(vx, vy, 0))
        base_solid = base_solid.cut(vent)

print("Base done.")

# ============================================================================
# BUILD LID
# ============================================================================

print("Building lid...")

lid_w = P["outer_w"] - 2*P["lid_overlap"]
lid_h = P["outer_h"] - 2*P["lid_overlap"]
lid_z = P["outer_d"] - P["top"]

# Outer shell
lid_outer_wire = rounded_rect(lid_w, lid_h, P["corner_r"])
lid_outer_face = make_face(lid_outer_wire)
lid_solid = extrude(lid_outer_face, P["top"], lid_z)

# Inner cavity (recess)
lid_inner_w = lid_w - 2*P["wall"]
lid_inner_h = lid_h - 2*P["wall"]
lid_inner_wire = rounded_rect(lid_inner_w, lid_inner_h, P["inner_corner_r"])
lid_inner_face = make_face(lid_inner_wire)
lid_inner_solid = extrude(lid_inner_face, P["top"] - 0.5, lid_z)
lid_solid = lid_solid.cut(lid_inner_solid)

# Lid screw holes
if P["lid_screws"] == 4:
    sx = lid_w/2 - P["wall"] - P["lid_screw_corner"]
    sy = lid_h/2 - P["wall"] - P["lid_screw_corner"]
    positions = [(-sx, -sy), (sx, -sy), (-sx, sy), (sx, sy)]
else:
    sx = 0
    sy = lid_h/2 - P["wall"] - P["lid_screw_corner"]
    positions = [(sx, -sy), (sx, sy)]

for mx, my in positions:
    # Through hole
    hole = Part.makeCylinder(P["screw_d"]/2, P["top"] - 0.5, Vector(mx, my, lid_z))
    lid_solid = lid_solid.cut(hole)
    # Countersink from top
    cs = Part.makeCone(P["screw_head_d"]/2, P["screw_d"]/2, P["screw_head_h"],
                        Vector(mx, my, lid_z + P["top"]))
    lid_solid = lid_solid.cut(cs)

print("Lid done.")

# ============================================================================
# CREATE DOCUMENT AND OBJECTS
# ============================================================================

doc = App.newDocument("ES3C28P_Enclosure")

# Base object
base_obj = doc.addObject("Part::Feature", "Base")
base_obj.Shape = base_solid
base_obj.Label = "Base"

# Lid object
lid_obj = doc.addObject("Part::Feature", "Lid")
lid_obj.Shape = lid_solid
lid_obj.Label = "Lid"

doc.recompute()

# Export
import Mesh
import MeshPart

base_mesh = MeshPart.meshFromShape(Shape=base_solid, LinearDeflection=0.1, AngularDeflection=0.5)
lid_mesh = MeshPart.meshFromShape(Shape=lid_solid, LinearDeflection=0.1, AngularDeflection=0.5)

base_mesh.write("base.stl")
lid_mesh.write("lid.stl")
base_solid.exportStep("base.step")
lid_solid.exportStep("lid.step")

print("Exported: base.stl, lid.stl, base.step, lid.step")
print("Document:", doc.Name)

# ============================================================================
# USAGE IN FREECAD:
# ============================================================================
# 1. Open FreeCAD
# 2. Macro → Macros → Execute → select this file
# 3. Or run headless: FreeCADCmd enclosure_freecad_simple.py
#
# The script creates a new document with "Base" and "Lid" Part objects.
# You can then:
# - Modify parameters in the P dictionary at top
# - Export STEP/STL for printing
# - Add text using Draft → ShapeString on the lid top face
# - Add fillets/chamfers using PartDesign workbench
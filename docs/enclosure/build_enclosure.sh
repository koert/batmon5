#!/bin/bash
# Build script for ES3C28P enclosure STLs
# Run from docs/enclosure: ./build_enclosure.sh

set -e

SCAD_FILE="enclosure.scad"
OUTPUT_DIR="enclosure_output"

# Check for OpenSCAD
if ! command -v openscad &> /dev/null; then
    echo "Error: OpenSCAD not found. Install with: sudo apt install openscad"
    exit 1
fi

# Create output directory
mkdir -p "$OUTPUT_DIR"

echo "Generating enclosure STLs..."

# Generate base
echo "  → base.stl"
openscad -o "$OUTPUT_DIR/base.stl" -D 'assembly=false' "$SCAD_FILE"

# Generate lid
echo "  → lid.stl"
openscad -o "$OUTPUT_DIR/lid.stl" -D 'assembly=false' "$SCAD_FILE"

# Generate assembled view (for verification)
echo "  → assembled.stl (verification only)"
openscad -o "$OUTPUT_DIR/assembled.stl" -D 'assembly=true' "$SCAD_FILE"

echo ""
echo "Done! STLs in $OUTPUT_DIR/"
ls -la "$OUTPUT_DIR/"
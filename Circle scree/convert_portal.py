#!/usr/bin/env python3
"""
Create portal_image.h from the portal PNG.

Usage:
  python3 convert_portal.py "portal.png"

The script creates a 300 x 300 RGB565 C header in the same folder.
It keeps the artwork's checkerboard and watermark if they are part
of the PNG. It crops/resizes the square artwork but does not remove
watermarks or reconstruct transparent areas.
"""

from pathlib import Path
import sys

try:
    from PIL import Image
except ImportError:
    print("Pillow is missing. Install it with:")
    print("python3 -m pip install Pillow")
    raise SystemExit(1)

if len(sys.argv) < 2:
    print('Usage: python3 convert_portal.py "portal.png"')
    raise SystemExit(1)

source = Path(sys.argv[1]).expanduser()

if not source.exists():
    print(f"Could not find image: {source}")
    raise SystemExit(1)

img = Image.open(source).convert("RGB")

# Center-crop to a square, then resize for the 480 x 480 display.
w, h = img.size
side = min(w, h)
left = (w - side) // 2
top = (h - side) // 2
img = img.crop((left, top, left + side, top + side))
img = img.resize((300, 300), Image.Resampling.LANCZOS)

pixels = []
for r, g, b in img.getdata():
    # RGB888 -> RGB565
    value = ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)
    pixels.append(value)

output = Path(__file__).resolve().parent / "portal_image.h"

with output.open("w", encoding="utf-8") as f:
    f.write("#pragma once\n")
    f.write("#include <Arduino.h>\n")
    f.write("#include <pgmspace.h>\n\n")
    f.write("const uint16_t portalImage[300 * 300] PROGMEM = {\n")
    for i in range(0, len(pixels), 10):
        chunk = ", ".join(f"0x{v:04X}" for v in pixels[i:i + 10])
        f.write("  " + chunk + ",\n")
    f.write("};\n")

print(f"Created: {output}")
print("Now keep portal_image.h in the same Arduino sketch folder as the .ino file.")

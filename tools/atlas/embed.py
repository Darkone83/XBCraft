#!/usr/bin/env python3
"""Writes texture.png into atlas_png.h, the copy inside the XBE that is used
when the file on the HDD is missing or older than the game.

Usage: python embed.py   (run it after every change to texture.png)

When you add tiles, raise VERSION here.  The script marks the first pixel of
tile 255 in texture.png with it, and the game compares that to ATLAS_VERSION.
"""
import os
from PIL import Image
VERSION = 8
SRC = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "src", "XBCraft")
png = os.path.join(SRC, "Media", "tex", "texture.png")
im = Image.open(png).convert("RGBA")
if im.getpixel((240, 256)) != (88, 66, VERSION, 255):
    im.putpixel((240, 256), (88, 66, VERSION, 255))
    im.save(png, optimize=True)
data = open(png, "rb").read()
with open(os.path.join(SRC, "atlas_png.h"), "w") as f:
    f.write("/* Written by tools/atlas/embed.py from Media/tex/texture.png.  Do not edit. */\n"
            "#define ATLAS_VERSION %d\nstatic const unsigned char ATLAS_PNG[%d] = {\n" % (VERSION, len(data)))
    for i in range(0, len(data), 32):
        f.write(",".join(map(str, data[i:i + 32])) + ",\n")
    f.write("};\n")
print("version", VERSION, len(data), "bytes")

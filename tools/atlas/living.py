#!/usr/bin/env python3
"""Copies the v1.10 art (tools/mobs/src/blocks3, plants3, icons3, and the moss
icon of items2) into texture.png.  Usage: python living.py
Run embed.py afterwards."""
import os
from PIL import Image
from sheet import SRC, TEX, at, cell, icon

t = Image.open(TEX).convert("RGBA")
for n, (cx, cy) in {22: (0, 0), 23: (1, 0), 25: (2, 0), 26: (3, 0), 27: (0, 1), 28: (1, 1), 29: (2, 1), 30: (3, 1)}.items():
    im = cell("blocks3", cx, cy, 0.20 if n in (27, 28) else 0.9, 0.006)
    if n == 26:                                     # bark, not a white frame
        for k in range(16):
            for p in ((k, 0), (k, 15), (0, k), (15, k)): im.putpixel(p, (206, 200, 186, 255))
    if n in (27, 28):                               # pink rims of the gaps
        for y in range(16):
            for x in range(16):
                r, g, b, _ = im.getpixel((x, y))
                if (r, g, b) != (255, 0, 255) and (r > g + 8 or b > g + 8):
                    im.putpixel((x, y), (18, 62, 56, 255) if n == 27 else (96, 124, 10, 255))
    t.paste(im, at(n))
for n, (cx, cy) in {31: (0, 0), 33: (1, 0), 34: (2, 0), 35: (3, 0), 37: (0, 1), 38: (1, 1), 39: (2, 1), 41: (3, 1)}.items():
    t.paste(cell("plants3", cx, cy, 0.62 if n in (34, 35, 41) else 0.5), at(n))
sheet = Image.open(os.path.join(SRC, "icons3.png")).convert("RGB"); w = sheet.size[0] / 4
crop = lambda im, w, cx, cy: im.crop((int(cx * w) + 2, int(cy * w) + 2, int((cx + 1) * w) - 2, int((cy + 1) * w) - 2))
for n, c in {42: (0, 0), 43: (1, 0), 44: (2, 0), 45: (3, 0), 129: (0, 1), 130: (1, 1), 131: (2, 1), 132: (3, 1)}.items():
    t.paste(icon(crop(sheet, w, *c)), at(n))
moss = Image.open(os.path.join(SRC, "items2.png")).convert("RGB")
t.paste(icon(crop(moss, moss.size[0] / 4, 1, 0)), at(46))
t.save(TEX, optimize=True)

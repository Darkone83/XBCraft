#!/usr/bin/env python3
"""Copies the v1.11 art (tools/mobs/src/blocks4, plants4, icons4) into
texture.png.  Usage: python hearth.py   Run embed.py afterwards."""
import os
from PIL import Image
from sheet import SRC, TEX, at, cell, icon

t = Image.open(TEX).convert("RGBA")
# Tabletop, panel, bookshelf, shutter / hay side, hay end, thatch, compost
for k in range(8):
    t.paste(cell("blocks4", k % 4, k // 4, 0.9, 0.004), at(133 + k))
# Carrots, flame 1 / potatoes, flame 2
for k, n in enumerate((141, 142, 143, 147, 144, 145, 146, 148)):
    t.paste(cell("plants4", k % 4, k // 4, 0.55), at(n))
# Campfire, table, chair, shutters / shears, egg, milk, compost /
# carrot, potato, baked potato, vegetable stew
sheet = Image.open(os.path.join(SRC, "icons4.png")).convert("RGB"); w = sheet.size[0] / 4
for k in range(12):
    cx, cy = k % 4, k // 4
    t.paste(icon(sheet.crop((int(cx * w) + 2, int(cy * w) + 2, int((cx + 1) * w) - 2, int((cy + 1) * w) - 2))), at(149 + k))
# The front of a chest: the plain side with an iron latch
front = t.crop(at(13) + (at(13)[0] + 16, at(13)[1] + 16))
DARK, IRON, SHINE = (38, 38, 44, 255), (150, 152, 160, 255), (206, 208, 214, 255)
for y, row in enumerate(("DDDDDD", "DSIIID", "DSIIID", "DIDDID", "DIDDID", "DIIIID", "DDDDDD")):
    for x, c in enumerate(row):
        front.putpixel((5 + x, 5 + y), {"D": DARK, "I": IRON, "S": SHINE}[c])
t.paste(front, at(161))
t.save(TEX, optimize=True)

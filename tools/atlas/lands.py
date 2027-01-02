#!/usr/bin/env python3
"""Copies the v1.11.2 and v1.12 art (tools/mobs/src/icons5, blocks5, plants5)
into texture.png.  Usage: python lands.py   Run embed.py afterwards."""
import os
from PIL import Image
from sheet import SRC, TEX, at, cell, icon

t = Image.open(TEX).convert("RGBA")
# Helmet, chestplate, leggings, boots / shields: full, half, empty.  Then the
# compass, journal page, feather, ember stone, and bell
sheet = Image.open(os.path.join(SRC, "icons5.png")).convert("RGB"); w = sheet.size[0] / 4
for k in range(12):
    cx, cy = k % 4, k // 4
    t.paste(icon(sheet.crop((int(cx * w) + 2, int(cy * w) + 2, int((cx + 1) * w) - 2, int((cy + 1) * w) - 2))), at(162 + k))
# Sandstone side and top, carved, clay / cactus side and top, mud, slate
for k, n in enumerate((174, 175, 208, 210, 211, 212, 213, 214)):
    t.paste(cell("blocks5", k % 4, k // 4, 0.9, 0.004), at(n))
# Dead bush, heather, cattails, dry grass / lily pads, vines, marsh mushrooms
for k in range(8):
    t.paste(cell("plants5", k % 4, k // 4, 0.55), at(215 + k))
t.save(TEX, optimize=True)

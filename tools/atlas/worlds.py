#!/usr/bin/env python3
"""Makes worlds.png, the pictures of the save slot screen, from the sheet
tools/mobs/src/world6.png.  256x64: five lands of 32x32, then seven icons of
16x16, six in a row, from x = 160.  Usage: python worlds.py"""
import os
import numpy as np
from PIL import Image
from sheet import SRC, TEX
from icons import icon

sheet = Image.open(os.path.join(SRC, "world6.png")).convert("RGB")
s = sheet.size[0] / 4
out = Image.new("RGBA", (256, 64), (0, 0, 0, 0))

def box(k, trim):
    x, y = k % 4 * s, k // 4 * s
    return tuple(int(round(v)) for v in (x + trim, y + trim, x + s - trim, y + s - trim))

for k in range(5):
    out.paste(sheet.crop(box(k, 2)).resize((32, 32), Image.BOX), (k * 32, 0))
for k in range(7):
    a = np.asarray(icon(sheet.crop(box(5 + k, 2))).convert("RGBA")).copy()
    hole = (a[..., 0] > 200) & (a[..., 1] < 60) & (a[..., 2] > 200)
    a[hole] = 0
    out.paste(Image.fromarray(a), (160 + k % 6 * 16, k // 6 * 16))
out.save(os.path.join(os.path.dirname(TEX), "worlds.png"), optimize=True)

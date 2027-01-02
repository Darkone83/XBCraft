#!/usr/bin/env python3
"""Draws the luminite tiles and copies the icons of src/items2.png (in
tools/mobs) into texture.png.  Usage: python luminite.py
Run embed.py afterwards."""
import os
from PIL import Image
HERE = os.path.dirname(os.path.abspath(__file__))
TEX = os.path.join(HERE, "..", "..", "src", "XBCraft", "Media", "tex", "texture.png")
ICONS = os.path.join(HERE, "..", "mobs", "src", "items2.png")
G, G2, G3 = (124, 255, 58, 255), (70, 190, 40, 255), (200, 255, 150, 255)
t = Image.open(TEX).convert("RGBA")
at = lambda n: (n % 16 * 16, 496 - n // 16 * 16)
tile = lambda n: t.crop((*at(n), at(n)[0] + 16, at(n)[1] + 16))

def paint(im, rows, key):
    for y, r in enumerate(rows):
        for x, c in enumerate(r):
            if c in key: im.putpixel((x, y), key[c])
    return im

# Ore: the stone tile, darkened, with veins
ore = tile(2)
ore.putdata([(int(r * .42), int(g * .43), int(b * .48), 255) for r, g, b, a in ore.getdata()])
t.paste(paint(ore, """
...........d....
..d.......dG....
.dGd.....dGd....
..dGd...dGGd....
...dGGddGHd.....
....dGHGGd......
.....dGGd.......
.....dGd....dd..
....dGGd...dGGd.
....dGdGd.dGHd..
...dGd.dGdGGd...
..dGd...dGHd....
..dd.....dGGd...
..........dGd...
...........dd...
................""".split(), dict(G=G, d=G2, H=G3)), at(17))

# Brick: dark blocks with glowing joints
b = tile(2)
b.putdata([(int(r * .5), int(g * .52), int(c * .56), 255) for r, g, c, a in b.getdata()])
for y in range(16):
    for x in range(16):
        joint = y % 8 == 7 or x == (15 if y < 8 else 7)
        if joint: b.putpixel((x, y), G)
        elif (y % 8 == 6 or x == (14 if y < 8 else 6)): b.putpixel((x, y), G2)
t.paste(b, at(18))

# Lantern glass and iron.  A lantern shows only the middle 6x8 pixels.
side = Image.new("RGBA", (16, 16), G)
top = Image.new("RGBA", (16, 16), (58, 62, 74, 255))
for y in range(16):
    for x in range(16):
        if x in (5, 10): side.putpixel((x, y), (58, 62, 74, 255))
        elif (x + y) % 5 == 0: side.putpixel((x, y), G3)
        if (x * 7 + y * 3) % 5 == 0: top.putpixel((x, y), (80, 86, 100, 255))
t.paste(side, at(19)); t.paste(top, at(21))

# Icons: raw luminite, crystal, hammer, knuckle, lantern
sheet = Image.open(ICONS).convert("RGB")
cell = sheet.size[0] // 4
for n, (cx, cy) in {124: (3, 0), 125: (0, 0), 126: (0, 1), 127: (2, 0), 128: (1, 1)}.items():
    ic = sheet.crop((cx * cell, cy * cell, (cx + 1) * cell, (cy + 1) * cell)).resize((16, 16), Image.NEAREST)
    t.paste(ic.convert("RGBA"), at(n))
t.save(TEX, optimize=True)

#!/usr/bin/env python3
"""Copies the v2.0 art (tools/mobs/src/blocks6, city6, plants6) into the second
set of tiles of texture.png, from tile 256 on.  A texture.png with only the
first set grows to 256x512.  Usage: python wide.py   Run embed.py afterwards."""
from PIL import Image
from sheet import TEX, at, cell

t = Image.open(TEX).convert("RGBA")
if t.size[1] == 256:
    big = Image.new("RGBA", (256, 512), (255, 0, 255, 255))
    big.paste(t, (0, 256))
    t = big
for k in range(16):
    cx, cy = k % 4, k // 4
    t.paste(cell("blocks6", cx, cy, 0.95, 0.004), at(256 + k))
    t.paste(cell("city6", cx, cy, 0.95, 0.004), at(272 + k))
    t.paste(cell("plants6", cx, cy, 0.55), at(288 + k))

def pattern(n, pick):
    """A tile with holes, which have to repeat evenly to line up"""
    x0, y0 = at(n)
    for y in range(16):
        for x in range(16):
            t.putpixel((x0 + x, y0 + y), pick(x, y) + (255,))

HOLE = (255, 0, 255)
# Iron grate: square bars, lit from the top left
pattern(270, lambda x, y: HOLE if x % 4 in (1, 2) and y % 4 in (1, 2) else
        (84, 80, 90) if y % 4 == 0 or x % 4 == 0 else (52, 48, 58))
# Bronze lattice: diagonal bars
def bronze(x, y):
    a, b = (x + y) % 8, (x - y) % 8
    if a > 1 and b > 1: return HOLE
    return (212, 150, 58) if a == 0 or b == 0 else (160, 104, 42)
pattern(281, bronze)
# The threads of the web in the sheet are thinner than a pixel, so draw it here,
# after the same design: from the wall at the left and the ceiling
def web(x, y):
    far = x + y
    if far > 14: return HOLE
    spoke = x == 0 or y == 0 or x == y or (x == 2 * y and x > 3) or (y == 2 * x and y > 3)
    return (226, 232, 240) if spoke else (188, 198, 212) if far in (5, 9, 13) else HOLE
pattern(302, web)
# A furnace without its fire: the front of the lit one, with ash in it
x0, y0 = at(68)
def cold(x, y):
    r, g, b, _ = t.getpixel((x0 + x, y0 + y))
    if r < g + 40: return r, g, b
    return (74, 70, 70) if y == 13 else (52, 48, 50) if y == 12 and x % 3 else (28, 26, 28)
pattern(304, cold)
t.save(TEX, optimize=True)

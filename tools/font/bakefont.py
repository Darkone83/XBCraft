#!/usr/bin/env python3
"""Bakes a TrueType font into font_data.h, in the style of the EOS loader.

Usage: python bakefont.py DejaVuSans-Bold.ttf ../../src/XBCraft/font_data.h
Needs: pip install pillow numpy

The atlas holds the same characters at several sizes, so that text is drawn
close to 1:1 at 480p and 720p.  Texels are 4-bit coverage, already in the
swizzled order that the NV2A reads.
"""
import os, sys
import numpy as np
from PIL import Image, ImageDraw, ImageFont

CAPS = [9, 13, 16, 19]                # height of a capital letter, in pixels
W, H = 512, 256


def size_for(path, cap):
    best = min(range(6, 60), key=lambda s: abs(cap_height(path, s) - cap))
    return best


def cap_height(path, s):
    b = ImageFont.truetype(path, s).getbbox("H")
    return b[3] - b[1]


def main(path, out):
    atlas = Image.new("L", (W, H))
    x = y = row = 0
    sizes, glyphs = [], []
    for cap in CAPS:
        f = ImageFont.truetype(path, size_for(path, cap))
        top = f.getbbox("H")[1]
        sizes.append((cap_height(path, f.size), len(glyphs)))
        for c in range(32, 127):
            b = f.getbbox(chr(c))
            w, h = b[2] - b[0], b[3] - b[1]
            adv = int(round(f.getlength(chr(c)) * 16))
            if c == 32 or w <= 0:
                glyphs.append((0, 0, 0, 0, 0, 0, adv)); continue
            if x + w + 1 > W:
                x, y, row = 0, y + row + 1, 0
            if y + h > H:
                sys.exit("the atlas is full")
            ImageDraw.Draw(atlas).text((x - b[0], y - b[1]), chr(c), 255, font=f)
            glyphs.append((x, y, w, h, b[0], b[1] - top, adv))
            x += w + 1
            row = max(row, h)
    a = (np.asarray(atlas).astype(int) * 15 + 127) // 255

    # Swizzle a 2:1 texture: interleave 8 bits of each, then the top x bit
    c = np.arange(W)
    ix, iy = np.zeros(W, int), np.zeros(W, int)
    for b in range(8):
        ix |= ((c >> b) & 1) << (2 * b)
        iy |= ((c >> b) & 1) << (2 * b + 1)
    ix |= ((c >> 8) & 1) << 16
    order = iy[:H, None] + ix[None, :]
    flat = np.zeros(W * H, int)
    flat[order.ravel()] = a.ravel()
    words = flat.reshape(-1, 8)
    words = (words << (np.arange(8) * 4)).sum(1)

    with open(out, "w") as f:
        f.write("/* Written by tools/font/bakefont.py from %s.  Do not edit.\n"
                "   DejaVu fonts are free to use and embed: https://dejavu-fonts.github.io */\n\n"
                % os.path.basename(path))
        f.write("#define FONT_ATLAS_W %d\n#define FONT_ATLAS_H %d\n" % (W, H))
        f.write("#define FONT_SIZES   %d\n#define FONT_FIRST   32\n#define FONT_COUNT   95\n\n" % len(CAPS))
        f.write("/* Height of a capital letter at each size */\n")
        f.write("static const unsigned char FONT_CAP[FONT_SIZES] = { %s };\n\n"
                % ", ".join(str(s[0]) for s in sizes))
        f.write("/* x, y, w, h, x offset, y offset from the capital line, advance * 16 */\n")
        f.write("static const short FONT_GLYPH[FONT_SIZES * FONT_COUNT][7] = {\n")
        for i in range(0, len(glyphs), 4):
            f.write("".join("{%s}," % ",".join(map(str, g)) for g in glyphs[i:i + 4]) + "\n")
        f.write("};\n\n/* Coverage, 8 texels per word, lowest bits first, swizzled */\n")
        f.write("static const unsigned int FONT_BITS[FONT_ATLAS_W * FONT_ATLAS_H / 8] = {\n")
        for i in range(0, len(words), 12):
            f.write("".join("0x%X," % w if w else "0," for w in words[i:i + 12]) + "\n")
        f.write("};\n")
    print("caps", [s[0] for s in sizes], "used", y + row, "of", H, "rows,", os.path.getsize(out) // 1024, "KB")
    atlas.save("/tmp/font.png")


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])

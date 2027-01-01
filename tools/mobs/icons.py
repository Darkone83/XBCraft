#!/usr/bin/env python3
"""Shrinks src/items.png (4x4 grid on magenta) to 16x16 icons and writes them
into texture.png.  Usage: python icons.py texture.png [more copies ...]"""
import os, sys
import numpy as np
from PIL import Image
HERE = os.path.dirname(os.path.abspath(__file__))
FIRST_TILE, COUNT = 104, 9      # wood_sword ... silk

def icon(cell):
    a = np.asarray(cell.convert("RGB")).astype(np.int32)
    solid = ~((a[..., 0] > 150) & (a[..., 1] < 90) & (a[..., 2] > 150))
    ys, xs = np.where(solid)
    x0, x1, y0, y1 = xs.min(), xs.max() + 1, ys.min(), ys.max() + 1
    step = max(x1 - x0, y1 - y0) / 16.0
    ox, oy = (x0 + x1) / 2 - 8 * step, (y0 + y1) / 2 - 8 * step
    out = np.zeros((16, 16, 4), np.uint8); out[:] = (255, 0, 255, 255)
    f = (np.arange(8) + 0.5) / 8
    lum = lambda p: p @ np.array([3, 6, 1]) / 10
    for j in range(16):
        for i in range(16):
            X = np.clip((ox + (i + f) * step).astype(int), 0, a.shape[1] - 1)
            Y = np.clip((oy + (j + f) * step).astype(int), 0, a.shape[0] - 1)
            p, s = a[np.ix_(Y, X)].reshape(-1, 3), solid[np.ix_(Y, X)].ravel()
            if s.mean() < 0.5: continue
            q = p[s]; lit = q[lum(q) > 45]
            # The art's outline is thicker than one texel here, so keep it
            # only where it really dominates
            if len(lit) > 0.45 * len(q): q = lit
            near = np.abs(q[:, None] - q[None]).sum(2) < 40
            out[j, i, :3] = q[near[near.sum(1).argmax()]].mean(0)
    return Image.fromarray(out)

if __name__ == "__main__":
    im = Image.open(os.path.join(HERE, "src", "items.png"))
    w, h = im.size
    icons = [icon(im.crop((i % 4 * w // 4, i // 4 * h // 4, (i % 4 + 1) * w // 4, (i // 4 + 1) * h // 4)))
             for i in range(COUNT)]
    for path in sys.argv[1:]:
        t = Image.open(path).convert("RGBA")
        for i, ic in enumerate(icons):
            n = FIRST_TILE + i
            t.paste(ic, (n % 16 * 16, 240 - n // 16 * 16))
        t.save(path, optimize=True)

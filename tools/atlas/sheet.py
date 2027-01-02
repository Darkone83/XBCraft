"""Shared by the scripts that copy art sheets into texture.png"""
import os, sys
import numpy as np
from PIL import Image
HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(HERE, "..", "mobs", "src")
TEX = os.path.join(HERE, "..", "..", "src", "XBCraft", "Media", "tex", "texture.png")
sys.path.insert(0, os.path.join(HERE, "..", "mobs"))
from icons import icon

def cell(sheet, cx, cy, threshold=0.5, trim=0.0):
    """Shrink one cell to 16x16.  Each pixel takes the most typical color of
    its area, and is transparent if more than threshold of it is magenta."""
    a = np.asarray(Image.open(os.path.join(SRC, sheet + ".png")).convert("RGB")).astype(np.int32)
    s = a.shape[0] / 4
    step, x0, y0 = s * (1 - 2 * trim) / 16, (cx + trim) * s, (cy + trim) * s
    out = np.zeros((16, 16, 4), np.uint8); out[:] = (255, 0, 255, 255)
    f = (np.arange(8) + 0.5) / 8
    for j in range(16):
        for i in range(16):
            p = a[np.ix_((y0 + (j + f) * step).astype(int), (x0 + (i + f) * step).astype(int))].reshape(-1, 3)
            m = (p[:, 0] > 150) & (p[:, 1] < 110) & (p[:, 2] > 150)
            if m.mean() > threshold: continue
            # Pink pixels are where the art blends into its background
            pink = (np.minimum(p[:, 0], p[:, 2]) - p[:, 1] > 45) & (p[:, 2] > 90)
            q = p[~m & ~pink]
            if not len(q): continue
            near = np.abs(q[:, None] - q[None]).sum(2) < 50
            out[j, i, :3] = q[near[near.sum(1).argmax()]].mean(0)
    return Image.fromarray(out)

def at(n):
    """Top left pixel of a tile.  Tiles count from the bottom row"""
    return n % 16 * 16, 496 - n // 16 * 16

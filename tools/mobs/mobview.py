#!/usr/bin/env python3
"""Draws a .mob file to a PNG, using only what the file contains.
Usage: python mobview.py out.png name[:clip[:ms[:yaw]]] ...   (up to 6 across)"""
import math, os, struct, sys
import numpy as np
from PIL import Image
import mobpack as mp

def load(name):
    b = open(os.path.join(mp.HERE, "out", name + ".mob"), "rb").read()
    h = mp.HEADER.unpack_from(b)
    assert h[0] == 0x31424F4D and h[4] == len(b)
    np_, nk, nv, ts = h[32:36]
    po, co, ko, vo, pal, to = h[40:46]
    p = np.frombuffer(b, np.uint8, 1024, pal).reshape(256, 4)[:, [2, 1, 0]]
    sw = np.frombuffer(b, np.uint8, ts * ts, to)
    idx = mp.swizzle(np.arange(ts * ts).reshape(ts, ts))
    lin = np.zeros(ts * ts, np.uint8); lin[idx] = sw
    return dict(parts=[mp.PART.unpack_from(b, po + i * mp.PART.size) for i in range(np_)],
                clips=[mp.CLIP.unpack_from(b, co + i * 8) for i in range(5)],
                keys=[mp.KEY.unpack_from(b, ko + i * mp.KEY.size) for i in range(nk)],
                verts=[mp.VERT.unpack_from(b, vo + i * 24) for i in range(nv)],
                tex=p[lin.reshape(ts, ts)], h=h)

def pose(m, clip, ms):
    dur, loop, first, n = m["clips"][clip]
    ms = ms % dur if loop else min(ms, dur)
    mats = []
    for i, p in enumerate(m["parts"]):
        ks = [k for k in m["keys"][first:first + n] if k[0] == i]
        r, t = np.zeros(3), np.zeros(3)
        if ks:
            a = [k for k in ks if k[2] <= ms] or ks[:1]; z = [k for k in ks if k[2] > ms] or a[-1:]
            a, z = a[-1], z[0]
            f = (ms - a[2]) / (z[2] - a[2]) if z[2] > a[2] else 0
            r, t = [np.array(a[s:s+3]) * (1 - f) + np.array(z[s:s+3]) * f for s in (3, 6)]
        x, y, z = np.radians(r / 10)
        cx, sx, cy, sy, cz, sz = math.cos(x), math.sin(x), math.cos(y), math.sin(y), math.cos(z), math.sin(z)
        R = (np.array([[cy, 0, sy], [0, 1, 0], [-sy, 0, cy]]) @ np.array([[1, 0, 0], [0, cx, -sx], [0, sx, cx]])
             @ np.array([[cz, -sz, 0], [sz, cz, 0], [0, 0, 1]]))
        M = np.eye(4); M[:3, :3] = R; M[:3, 3] = np.array(p[5:8]) + t / 256
        mats.append(mats[p[0]] @ M if p[0] >= 0 else M)
    return mats

def draw(m, clip=0, ms=0, yaw=35, S=300, pitch=18, zoom=132, ground=True):
    img = np.full((S, S, 3), (150, 190, 225), np.float32); zb = np.full((S, S), 1e9)
    yaw, pitch = math.radians(yaw), math.radians(pitch)
    cam = (np.array([[1, 0, 0], [0, math.cos(pitch), -math.sin(pitch)], [0, math.sin(pitch), math.cos(pitch)]])
           @ np.array([[math.cos(yaw), 0, math.sin(yaw)], [0, 1, 0], [-math.sin(yaw), 0, math.cos(yaw)]])
           @ np.diag([-1, 1, -1]))                     # look at the front
    def tri(P, uv, sh, tex):
        # screen: x right, y up, z towards the viewer
        q = np.stack([S / 2 + P[:, 0] * zoom, S * .84 - P[:, 1] * zoom], 1)
        area = (q[1,0]-q[0,0])*(q[2,1]-q[0,1])-(q[2,0]-q[0,0])*(q[1,1]-q[0,1])
        if area >= -1e-6: return                        # back face
        x0, y0 = np.maximum(np.floor(q.min(0)), 0).astype(int); x1, y1 = np.minimum(np.ceil(q.max(0)), S-1).astype(int)
        if x0 > x1 or y0 > y1: return
        X, Y = np.meshgrid(np.arange(x0, x1+1)+.5, np.arange(y0, y1+1)+.5)
        a = ((q[1,0]-X)*(q[2,1]-Y)-(q[2,0]-X)*(q[1,1]-Y))/area; b = ((q[2,0]-X)*(q[0,1]-Y)-(q[0,0]-X)*(q[2,1]-Y))/area; c = 1-a-b
        z = -(a*P[0,2]+b*P[1,2]+c*P[2,2]); k = (a>=0)&(b>=0)&(c>=0)&(z<zb[y0:y1+1,x0:x1+1])
        if tex is None: col = np.broadcast_to(np.array(uv, np.float32), z.shape+(3,))
        else:
            n = tex.shape[0]; U = a*uv[0,0]+b*uv[1,0]+c*uv[2,0]; V = a*uv[0,1]+b*uv[1,1]+c*uv[2,1]
            col = tex[np.clip(V*n,0,n-1).astype(int), np.clip(U*n,0,n-1).astype(int)]*(sh/255)
        zb[y0:y1+1,x0:x1+1][k] = z[k]; img[y0:y1+1,x0:x1+1][k] = col[k]
    def quad(P, uv, sh, tex):
        for t in ((0,1,2),(0,2,3)): tri(P[list(t)], uv[list(t)] if tex is not None else uv, sh, tex)
    if ground:
        for i in range(-1, 2):
            for j in range(-1, 2):
                g = np.array([[i-.5,0,j-.5],[i-.5,0,j+.5],[i+.5,0,j+.5],[i+.5,0,j-.5]], float)
                quad(g @ cam.T, (98, 150, 66) if (i+j)&1 else (88, 138, 58), 255, None)
    for p, M in zip(m["parts"], pose(m, clip, ms)):
        if p[1] & 1: M = np.eye(4); M[:3, 3] = (0, .65, -1.0)
        if p[1] & 1 and clip != 2: continue
        vs = m["verts"][p[2]:p[2]+p[3]]
        for q in range(0, len(vs), 4):
            v = vs[q:q+4]; P = np.array([x[:3] for x in v]) @ M[:3,:3].T + M[:3,3]
            quad(P @ cam.T, np.array([x[4:6] for x in v]), v[0][3] & 255, m["tex"])
    return Image.fromarray(img.astype(np.uint8))

if __name__ == "__main__":
    views = []
    for a in sys.argv[2:]:
        a = a.split(":") + [None] * 3
        views.append(draw(load(a[0]), mp.CLIPS.index(a[1] or "idle"), int(a[2] or 0), float(a[3] or 35)))
    w = min(6, len(views))
    sheet = Image.new("RGB", (300 * w, 300 * ((len(views) + w - 1) // w)))
    for i, v in enumerate(views): sheet.paste(v, (300 * (i % w), 300 * (i // w)))
    sheet.save(sys.argv[1])

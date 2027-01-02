#!/usr/bin/env python3
"""Bakes src/<name>.png + src/<name>.json into out/<name>.mob.

Usage: python mobpack.py [name ...]     (no names = every JSON file in src)
Needs: pip install pillow numpy

The PNG is a 4x4 grid of square tiles, in this order:
    head_front  head_side  head_back  head_top
    body_front  body_side  body_back  body_top
    belly       leg_up     leg_low    arm
    s1          s2         s3         s4
Any PNG size works.  See mobfmt.h for the output format.
"""
import glob, json, math, os, struct, sys
import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
TILE = 32                       # texels per tile, so skins are 128x128
LEVELS = 4                      # 128, 64, 32, 16
TILES = ("head_front head_side head_back head_top body_front body_side "
         "body_back body_top belly leg_up leg_low arm s1 s2 s3 s4").split()
CLIPS = ["idle", "walk", "attack", "hurt", "die"]
FLAGS = dict(hostile=1, slow_fall=2, groups=4, sun_dies=8)
AI = dict(wander=1, flee=2, chase=4, melee=8, leap=16, shoot=32, keepaway=64)
# Must match item.h
ITEMS = dict(coal=65, iron_ingot=66, wood_sword=79, stone_sword=80, iron_sword=81,
             raw_meat=82, cooked_meat=83, wool=84, feather=85, cloth=86, silk=87,
             raw_luminite=99, luminite=100, knuckle=102, moss=113)

HEADER = struct.Struct("<IHH16sI HHhh f ff ff HH BBBB 12B HHHH BBBB IIII IIII")
PART, CLIP = struct.Struct("<bBHHH3f"), struct.Struct("<HHHH")
KEY, VERT = struct.Struct("<BBH3h3h"), struct.Struct("<3fI2f")

FACES = ["left", "right", "top", "bottom", "front", "back"]
SHADE = [0x99, 0x99, 0xFF, 0x7F, 0xCC, 0xCC]            # cube.cpp s_faceColor
CORNERS = [                                             # cube.cpp s_corner
    [(0,0,0),(0,0,1),(0,1,1),(0,1,0)], [(1,0,0),(1,1,0),(1,1,1),(1,0,1)],
    [(0,1,0),(0,1,1),(1,1,1),(1,1,0)], [(0,0,0),(1,0,0),(1,0,1),(0,0,1)],
    [(0,0,0),(0,1,0),(1,1,0),(1,0,0)], [(0,0,1),(1,0,1),(1,1,1),(0,1,1)]]


def sample(im, tile):
    """Shrink a 4x4 sheet.  Each texel takes the most typical color of its
    area, so lines stay sharp and no new colors appear."""
    a = np.asarray(im.convert("RGB")).astype(np.int32)
    h, w = a.shape[:2]
    out = np.zeros((4 * tile, 4 * tile, 3), np.uint8)
    edge = w / 4 * 0.008                                # skip seams
    f = (np.arange(6) + 0.5) / 6
    for t in range(16):
        x0, y0 = (t % 4) * w / 4 + edge, (t // 4) * h / 4 + edge
        sx, sy = (w / 4 - 2 * edge) / tile, (h / 4 - 2 * edge) / tile
        for j in range(tile):
            for i in range(tile):
                xs = (x0 + (i + f) * sx).astype(int)
                ys = (y0 + (j + f) * sy).astype(int)
                p = a[np.ix_(ys, xs)].reshape(-1, 3)
                near = np.abs(p[:, None] - p[None]).sum(2) < 40
                best = near.sum(1).argmax()
                out[(t // 4) * tile + j, (t % 4) * tile + i] = p[near[best]].mean(0)
    return out


def swizzle(a):
    """Order the texels the way the NV2A reads them: x in the even bits."""
    n = a.shape[0]
    idx = np.zeros((n, n), np.int64)
    c = np.arange(n)
    for b in range(n.bit_length() - 1):
        idx |= (((c >> b) & 1) << (2 * b))[None, :]
        idx |= (((c >> b) & 1) << (2 * b + 1))[:, None]
    out = np.zeros(n * n, a.dtype)
    out[idx.ravel()] = a.ravel()
    return out


def palette(px):
    """256 colors by k-means.  Starts from the colors farthest apart, so that
    small details such as eyes keep their own entry."""
    cols, inv, n = np.unique(px, axis=0, return_inverse=True, return_counts=True)
    c, w = cols.astype(np.float32), np.sqrt(n).astype(np.float32)
    pick = [int(n.argmax())]
    d = ((c - c[pick[0]]) ** 2).sum(1)
    while len(pick) < min(256, len(c)):
        pick.append(int(d.argmax()))
        d = np.minimum(d, ((c - c[pick[-1]]) ** 2).sum(1))
    pal = c[pick]
    for _ in range(8):
        near = ((c[:, None] - pal[None]) ** 2).sum(2).argmin(1)
        for i in range(len(pal)):
            m = near == i
            if m.any():
                pal[i] = (c[m] * w[m, None]).sum(0) / w[m].sum()
    near = ((c[:, None] - pal[None]) ** 2).sum(2).argmin(1)
    out = np.zeros((256, 3), np.uint8)
    out[:len(pal)] = np.clip(pal + 0.5, 0, 255)
    return out, near[inv.ravel()].astype(np.uint8)


def bake_texture(path, gain, detail):
    a = sample(Image.open(path), detail).repeat(TILE // detail, 0).repeat(TILE // detail, 1)
    a = a.astype(np.float32) / 255
    lv = [(np.clip(a, 0, 1) ** (1 / gain) * 255 + 0.5).astype(np.uint8)]
    while len(lv) < LEVELS:
        p = lv[-1].astype(np.float32)
        lv.append(((p[0::2, 0::2] + p[1::2, 0::2] + p[0::2, 1::2] +
                    p[1::2, 1::2]) / 4 + 0.5).astype(np.uint8))
    flat = np.concatenate([x.reshape(-1, 3) for x in lv])
    pal, idx = palette(flat)
    data, at = b"", 0
    for x in lv:
        n = x.shape[0]
        data += swizzle(idx[at:at + n * n].reshape(n, n)).tobytes()
        at += n * n
    bgra = np.dstack([pal[:, 2], pal[:, 1], pal[:, 0], np.full(256, 255, np.uint8)])
    return bgra.tobytes(), data


def face_tile(box, face):
    """Tile and UV rectangle (fractions of a tile) for one face."""
    skin, t = box["skin"], None
    side = "side" if face in ("left", "right") else face
    if skin in ("head", "body"):
        t = {"bottom": "belly" if skin == "body" else box.get("plain", "s4")}.get(
            face, skin + "_" + side)
    else:
        t = skin
    t = box.get(face, box.get("side", t) if side == "side" else t)
    uv = box.get("uv", [0, 0, 1, 1])
    if isinstance(t, list):
        t, uv = t[0], t[1:]
    return TILES.index(t), uv


def box_verts(box, scale):
    o, s = box["at"], box["size"]
    out = []
    for f, face in enumerate(FACES):
        tile, (u0, v0, u1, v1) = face_tile(box, face)
        for c in CORNERS[f]:
            x, y, z = c
            if f < 2: u, v = z, 1 - y           # tile's left edge = front
            elif f < 4: u, v = x, z             # tile's top edge = front
            elif f == 4: u, v = 1 - x, 1 - y
            else: u, v = x, 1 - y
            tx = (tile % 4) * TILE + 0.5 + (u0 + (u1 - u0) * u) * (TILE - 1)
            ty = (tile // 4) * TILE + 0.5 + (v0 + (v1 - v0) * v) * (TILE - 1)
            sh = SHADE[f]
            out.append(VERT.pack(*[(o[i] + s[i] * c[i]) * scale for i in range(3)],
                                 0xFF000000 | sh * 0x10101,
                                 tx / (4 * TILE), ty / (4 * TILE)))
    return out


def pack(name):
    d = json.load(open(os.path.join(HERE, "src", name + ".json")))
    scale = d.get("scale", 1.0) / 16.0
    names, parts, verts = [], b"", []
    for p in d["parts"]:
        first = len(verts)
        for b in p.get("boxes", []):
            verts += box_verts(b, scale)
        parent = names.index(p["parent"]) if "parent" in p else -1
        names.append(p["name"])
        parts += PART.pack(parent, 1 if p.get("shot") else 0, first,
                           len(verts) - first, 0, *[v * scale for v in p["pivot"]])
    if len(names) > 12:
        sys.exit(name + ": more than 12 parts")

    clips, keys, nkeys = b"", b"", 0
    for c in CLIPS:
        clip, first = d["clips"][c], nkeys
        for i, part in enumerate(names):
            last = -1
            for k in clip["tracks"].get(part, []):
                ms, rot, pos = k[0], k[1:4], (k[4:7] if len(k) > 4 else [0, 0, 0])
                if ms <= last or ms > clip["ms"]:
                    sys.exit("%s: %s: %s: bad key time %d" % (name, c, part, ms))
                last = ms
                keys += KEY.pack(i, 0, ms, *[round(r * 10) for r in rot],
                                 *[round(v * scale * 256) for v in pos])
                nkeys += 1
        for t in clip["tracks"]:
            if t not in names:
                sys.exit("%s: %s: no part named %s" % (name, c, t))
        clips += CLIP.pack(clip["ms"], int(clip.get("loop", False)), first, nkeys - first)

    pal, tex = bake_texture(os.path.join(HERE, "src", name + ".png"),
                            d.get("gamma", 1.0), d.get("detail", TILE))

    body, ofs, at = b"", [], (HEADER.size + 15) & ~15
    for s in (parts, clips, keys, b"".join(verts), pal, tex):
        ofs.append(at + len(body))
        body += s + b"\0" * (-len(s) % 16)
    size = at + len(body)

    s, drops = d["stats"], []
    for dr in d["drops"]:
        drops += [ITEMS[dr["item"]], dr["min"], dr["max"], dr.get("chance", 100)]
    drops += [0] * (12 - len(drops))
    head = HEADER.pack(
        0x31424F4D, 1, HEADER.size, name.encode(), size,
        sum(FLAGS[f] for f in d["flags"]), sum(AI[a] for a in d["ai"]),
        s["health"], s["damage"], s["speed"], s["width"] / 2, s["height"],
        s["sight"], s["reach"], s["attack_ms"], s["group_max"],
        s["light"][0], s["light"][1], len(d["drops"]), 0, *drops,
        len(names), nkeys, len(verts), 4 * TILE, 0, LEVELS, 0, 0,
        ofs[0], ofs[1], ofs[2], ofs[3], ofs[4], ofs[5], len(tex), 0)
    os.makedirs(os.path.join(HERE, "out"), exist_ok=True)
    with open(os.path.join(HERE, "out", name + ".mob"), "wb") as f:
        f.write(head + b"\0" * (at - len(head)) + body)
    print("%-8s %6d bytes  %2d parts  %3d quads  %3d keys" %
          (name, size, len(names), len(verts) // 4, nkeys))


if __name__ == "__main__":
    for n in sys.argv[1:] or sorted(
            os.path.splitext(os.path.basename(p))[0]
            for p in glob.glob(os.path.join(HERE, "src", "*.json"))):
        pack(n)

# XbCraft mob assets

Each mob is a PNG skin and a JSON file in `src`. `mobpack.py` bakes them into one `.mob` file that the Xbox can load without decoding.

## Build

1. Install the dependencies: `pip install pillow numpy`
2. Bake every mob: `python mobpack.py`. To bake one, run `python mobpack.py pig`.
3. Copy the files in `out` to `src/XBCraft/Media/mobs`, and to the `mobs` folder next to `default.xbe` on the Xbox.

To preview a mob on your PC, run `python mobview.py view.png pig:walk:200:35`. The numbers are the time in milliseconds and the viewing angle.

To write the item icons into the block atlas, run `python icons.py path\to\texture.png`.

## Skin layout

A skin is a 4x4 grid of square tiles. In side views, the front of the mob faces left.

| | 1 | 2 | 3 | 4 |
|---|---|---|---|---|
| Row 1 | `head_front` | `head_side` | `head_back` | `head_top` |
| Row 2 | `body_front` | `body_side` | `body_back` | `body_top` |
| Row 3 | `belly` | `leg_up` | `leg_low` | `arm` |
| Row 4 | `s1` | `s2` | `s3` | `s4` |

## JSON fields

Model sizes are in sixteenths of a block. Mobs face -Z, and their feet are at Y = 0.

| Field | Meaning |
|---|---|
| `detail` | Pixels per tile in the art: 16 or 32 (default 32). A skin is 64x64 or 128x128 pixels, and larger pictures are shrunk to fit |
| `gamma` | Values above 1 brighten a dark skin |
| `scale` | Size of the whole model (default 1) |
| `flags`, `ai` | Names from `src/XBCraft/mobfmt.h`, such as `hostile` and `chase` |
| `stats` | Health and damage in half hearts, speed in blocks per second, and the light range for spawning |
| `drops` | Item, minimum, maximum, and percent chance |
| `parts` | Up to 12 animated parts. Each has a parent, a pivot, and boxes |
| `boxes` | `at` and `size` relative to the pivot, and the tile for each face. `uv` uses part of a tile |
| `clips` | `idle`, `walk`, `attack`, `hurt`, and `die`. Each key is `[ms, rx, ry, rz]`, with optional `x, y, z` movement |

## New item IDs

`icons.py` writes atlas tiles 104 to 112, in the same order as item IDs 79 to 87: wood sword, stone sword, iron sword, raw meat, cooked meat, wool, feather, cloth, and silk. Item IDs are set in `ITEMS` in `mobpack.py`, and must match `item.h`.

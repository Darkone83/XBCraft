# XBCraft mob assets

[XBCraft](../../README.md) loads each species from a single `.mob` file. [mobpack.py](mobpack.py) combines a PNG skin and a matching JSON model from [src](src) into that file. The Xbox build includes all ten species.

## Build and preview

Run these commands from `tools/mobs` with Python 3. This example packs the pig and previews its walk at 200 milliseconds, rotated 35 degrees.

```sh
python -m pip install pillow numpy
python mobpack.py pig
python mobview.py view.png pig:walk:200:35
```

Run `python mobpack.py` without names to pack every JSON file. You can also pass several names. The viewer reads the packed files in `out/` and accepts several poses on one command line.

Copy the changed `.mob` files from `out/` to [src/XBCraft/Media/mobs](../../src/XBCraft/Media/mobs) before building. For a direct update, copy them to the `mobs/` directory beside `default.xbe`. The Xbox loads the filenames listed in [mobdef.cpp](../../src/XBCraft/mobdef.cpp). Adding a species also requires registering it in the game.

## Skin and model

Use a square skin with four rows of four equal tiles. The front faces left on side tiles and up on top tiles. The last row is specific to the species.

| Row | 1 | 2 | 3 | 4 |
|---|---|---|---|---|
| 1 | `head_front` | `head_side` | `head_back` | `head_top` |
| 2 | `body_front` | `body_side` | `body_back` | `body_top` |
| 3 | `belly` | `leg_up` | `leg_low` | `arm` |
| 4 | `s1` | `s2` | `s3` | `s4` |

Start with [pig.json](src/pig.json) and [pig.png](src/pig.png). Model coordinates are in sixteenths of a block. The model faces −Z with its feet at Y = 0.

| JSON field | What to set |
|---|---|
| `detail`, `gamma`, `scale` | Sample 16 or 32 pixels per tile. Both pack to a 128×128 skin. Gamma above 1 brightens the skin. Scale defaults to 1. |
| `flags`, `ai` | Use names from the packer, such as `hostile` and `chase`. |
| `stats` | Set health and damage in half-hearts, speed in blocks per second, hitbox, sight, reach, attack interval, group size and spawn light range. |
| `drops` | Up to three entries with `item`, `min`, `max` and optional `chance` in percent. The packer's `ITEMS` values must match [item.h](../../src/XBCraft/item.h). |
| `parts`, `boxes` | Up to 12 parts. Define parents first. Each box uses `at`, `size` and `skin`. Use `uv` to select a region within a tile. |
| `clips` | Supply `idle`, `walk`, `attack`, `hurt` and `die`. Track keys use `[ms, rx, ry, rz]` in milliseconds and degrees, with optional `x, y, z` translation. Times must increase and stay within the clip. |

See [mobfmt.h](../../src/XBCraft/mobfmt.h) for the binary layout.

## Other art in this folder

The other PNG sheets feed the Xbox texture files. From `tools/mobs`, run the command for the sheet you changed.

| Source in `src/` | Command |
|---|---|
| `items.png` (tiles 104–112) | `python icons.py ../../src/XBCraft/Media/tex/texture.png` |
| `items2.png` | `python ../atlas/luminite.py` and `python ../atlas/living.py` for the moss icon |
| `blocks3.png`, `plants3.png`, `icons3.png` | `python ../atlas/living.py` |
| `blocks4.png`, `plants4.png`, `icons4.png` | `python ../atlas/hearth.py` |
| `blocks5.png`, `plants5.png`, `icons5.png` | `python ../atlas/lands.py` |
| `blocks6.png`, `city6.png`, `plants6.png` | `python ../atlas/wide.py` |
| `world6.png` (save slot pictures and icons) | `python ../atlas/worlds.py` |

The block and item tools update the existing 256×512 `texture.png` in place. After changing it, run `python ../atlas/embed.py` and rebuild the XBE to refresh its fallback copy. When adding tiles, increment `VERSION` in [embed.py](../atlas/embed.py) first. The save slot tool writes a separate `worlds.png`. Both PNGs live in [Media/tex](../../src/XBCraft/Media/tex).

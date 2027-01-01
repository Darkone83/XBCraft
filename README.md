![XBCraft 1.8 cover illustration. A thunderstorm rolls in over a riverside farm.](img/xbcraft-1.8.png)

# XBCraft 1.8

**An offline voxel sandbox for the original Xbox** · Darkone83 / Team Resurgent

[**Download XBCraft.rar**](https://github.com/Darkone83/XBCraft/releases/download/1.8/XBCraft.rar) · [Release notes](https://github.com/Darkone83/XBCraft/releases/tag/1.8) · [Changelog](CHANGELOG.md) · [Roadmap](docs/ROADMAP.md) · [Build from source](#build-from-source)

Pick **Creative** to fly and build with the full block palette, or start **Survival** with empty hands. Find coal before dark, light up a shelter and turn a handful of seeds into a field. Watch the rain water your crops or head into the hills where the same storm falls as snow.

XBCraft is our port of [Michael Fogleman’s Craft](https://github.com/fogleman/Craft). It runs locally on the original Xbox, including 64 MB consoles.

## Install or update

You’ll need an original Xbox set up to run homebrew, a writable hard drive and at least 50 MB free. Leave extra room for your world as you explore.

> [!IMPORTANT]
> **Back up your entire XBCraft folder before updating.** The game keeps a single world alongside the executable. Choosing **New Game** replaces it. Use **Load Game** to continue.

1. Download **XBCraft.rar** from [Releases](https://github.com/Darkone83/XBCraft/releases/tag/1.8) and extract it on your computer.
2. Copy the enclosed `XBCraft` folder to the Xbox over FTP. For example, use `E:\Games\XBCraft\` or `F:\Games\XBCraft\`.
3. For an upgrade, merge the new files into your existing game directory. Replace `default.xbe` and the contents of `mobs`, `sfx`, `tex` and `tracks` together. Leave existing save files in place.
4. Launch `default.xbe` from your dashboard. The title screen should show **v1.8**.

If you're coming from 1.1, the Survival preview now includes mining, crafting, farming and combat. Older worlds can generate lakes and snow in untouched terrain. XBCraft keeps edited chunks and imports legacy block edits as you explore. [Read the full version history](CHANGELOG.md).

## Your first night

1. Hold **LT** on a tree trunk. Open the inventory with **X**, switch to Crafting with **RT** and turn wood into planks. Make sticks and a workbench.
2. Place the workbench with **RT** and stand nearby to craft a wooden pick. Dig stone for cobble and look for coal. One coal and one stick make four torches.
3. Light the entrance to your shelter. Craft a sword, or set **Mobs** to **Friendly** if you’d like a quieter first night.
4. Break tall grass for seeds. Plant them on grass or dirt in a well-lit spot. Look for golden crops, then harvest and replant. Three grain make one loaf of bread.
5. Craft a furnace from eight cobble. Cook meat, smelt iron and make glass for windows. Iron lets you make a bucket and bring water back to your farm.

Your next goal appears in the inventory. The **Guide** explains how to get materials. In **Crafting**, press **Y** to look up a missing ingredient.

## Animals and enemies

![Model previews of the pig, sheep, chicken, ghoul, crawler and spitter, in that order](img/mobs.png)

*Models rendered from the six files in the 1.8 release using the [included viewer](tools/mobs/README.md).*

| Mob | Where to look and what to expect | Possible drops |
| --- | --- | --- |
| Pig | Roams grassy areas in daylight and runs when hit | Raw meat |
| Sheep | Look for cream wool and a dark face in the grass | Wool, raw meat |
| Chicken | Flaps as it falls | Feathers, raw meat |
| Ghoul | Closes in for a melee hit | Cloth |
| Crawler | Leaps at you from close range | Silk |
| Spitter | Keeps its distance and fires arcing shots | Coal |

Dark places can attract enemies even during the day. Torches help keep them away. Direct sunlight hurts exposed enemies. Creative allows animals only.

## Life on the farm

- **Weather and crops** — Rain speeds growth on exposed plots. Water within four blocks gives the same bonus under a roof. The bonuses don’t stack. Crops progress through four stages and need light from the sky or a nearby torch.
- **Water** — Use **RT** on still water to fill a bucket. Pour it out to create a source. Water travels up to five blocks sideways and spills over edges. Hold **A** to swim up. You have 12 seconds of air underwater.
- **Trees** — Cut the last trunk block to start leaf decay. Collect apples, sticks and saplings. Plant saplings on dirt or grass with light and room above, then step away.
- **Home** — Use **RT** to open doors and gates. A chest holds 27 stacks. Press **Y** to move a stack between the chest and your inventory. Empty a chest before breaking it. A world can store 64 occupied chests.
- **Rest** — Use a bedroll to set your spawn location. At night, if no enemies are nearby, you’ll sleep until morning and wake to clear skies. You keep your inventory when you die.
- **Pickups** — Walk over a rotating item to collect it. If a harvest fills your inventory, the excess falls at your feet. Pickups normally last five minutes in loaded terrain. The game tracks up to 32 ground stacks at a time.

## Controls

| Button | Action |
|---|---|
| Left Stick | Move / Strafe |
| Right Stick | Look |
| A | Jump / Swim up / Ascend (fly mode) |
| B | Toggle fly mode (Creative) |
| LT | Mine or attack (hold in Survival) |
| RT | Place, eat, fire a bow, use a bucket, or use the block you look at (door, gate, chest, bedroll, workbench, furnace) |
| X | Inventory and crafting (Survival) |
| D-Pad Left / Right | Cycle held block or hotbar slot. In the **Crafting** tab, switch groups |
| L3 (click) | Descend (fly mode) |
| R3 (click) | Zoom |
| BACK | Performance overlay |
| START | Pause menu |

In the inventory, press **A** to move a stack, **Y** to split it and **Black** to discard it.

## Recipes and materials

The crafting menu has 69 recipes across four groups. The table groups the 32 color variants together.

<details>
<summary>Crafting ingredients and stations</summary>

| Item | Ingredients | Where |
|---|---|---|
| Plank ×4 | 1 wood | Anywhere |
| Stick ×4 | 2 plank | Anywhere |
| Workbench | 4 plank | Anywhere |
| Torch ×4 | 1 coal, 1 stick | Anywhere |
| Bandage ×2 | 2 cloth | Anywhere |
| Grass | 1 dirt, 1 seed | Anywhere |
| Leaves ×4 | 1 sapling | Anywhere |
| Bread | 3 grain | Anywhere |
| Wood pick | 3 plank, 2 stick | Workbench |
| Wood axe | 3 plank, 2 stick | Workbench |
| Wood shovel | 1 plank, 2 stick | Workbench |
| Wood sword | 2 plank, 1 stick | Workbench |
| Stone pick | 3 cobble, 2 stick | Workbench |
| Stone axe | 3 cobble, 2 stick | Workbench |
| Stone shovel | 1 cobble, 2 stick | Workbench |
| Stone sword | 2 cobble, 1 stick | Workbench |
| Furnace | 8 cobble | Workbench |
| Cooked meat ×2 | 2 raw meat, 1 plank | Furnace |
| Iron ingot | 1 iron ore, 1 coal | Furnace |
| Iron pick | 3 iron ingot, 2 stick | Workbench |
| Iron axe | 3 iron ingot, 2 stick | Workbench |
| Iron shovel | 1 iron ingot, 2 stick | Workbench |
| Iron sword | 2 iron ingot, 1 stick | Workbench |
| Glass ×4 | 4 sand, 1 coal | Furnace |
| Stone ×4 | 4 cobble, 1 coal | Furnace |
| Brick ×4 | 4 dirt, 1 coal | Furnace |
| Cement ×4 | 2 sand, 2 cobble | Workbench |
| Light stone ×4 | 2 stone, 2 sand | Workbench |
| Dark stone ×4 | 4 stone, 1 coal | Workbench |
| Door | 4 plank | Workbench |
| Fence ×4 | 2 plank, 2 stick | Workbench |
| Fence gate | 2 plank, 4 stick | Workbench |
| Chest | 6 plank | Workbench |
| Bedroll | 3 wool, 2 plank | Workbench |
| Bucket | 3 iron ingot | Workbench |
| Bow | 3 silk, 3 stick | Workbench |
| Arrow ×4 | 1 feather, 1 stick, 1 cobble | Workbench |
| Colored block ×4 | 1 wool, 1 or 2 dyes (flowers, coal, and so on) | Workbench |

</details>

<details>
<summary>Where to find materials</summary>

| Item | Source | Tool |
|---|---|---|
| Wood | Tree trunks | Hand, or an axe for speed |
| Dirt, sand | Ground | Hand, or a shovel for speed |
| Cobble | Stone | Wood pick or better |
| Coal | Coal ore | Wood pick or better |
| Iron ore | Iron ore, deep underground | Stone pick or better |
| Sapling | Leaves (1 in 14) | Hand |
| Apple | Leaves (about 1 in 20) | Hand |
| Seeds | Tall grass (about 1 in 3), ripe crops | Hand |
| Grain | Ripe crops, tall grass (1 in 10) | Hand |
| Snow | Cold hills | Hand, or a shovel for speed |
| Water | Lakes | Bucket |
| Flowers (dyes) | Grass | Hand |
| Raw meat | Pigs, sheep, chickens | Hand, or a sword for speed |
| Wool | Sheep | Hand, or a sword for speed |
| Feather | Chickens | Hand, or a sword for speed |
| Cloth | Ghouls | Hand or weapon |
| Silk | Crawlers | Hand or weapon |

</details>

## Settings and performance

Open **Settings** from the title or pause menu. Use the D-pad to change values. Restart XBCraft after changing resolution or anti-aliasing.

| Setting | Options |
| --- | --- |
| View distance | 2–3 chunks on 64 MB consoles, 2–5 on 128 MB consoles |
| Resolution | Auto requests 720p when the Xbox dashboard allows it. Select 480 for a lighter load. |
| Anti-aliasing | 2× or Off. The game can fall back to a lower setting if memory is tight. |
| Mobs | All, Friendly or Off |
| Weather | Toggle rain, snow and thunderstorms, including lightning flashes |
| World | Toggle clouds, plus trees and plants in Creative |
| Tips | Fade out, Always or Off |
| Music and sound effects | Independent volume levels from 0 to 10 |

Press **Back** to check the active video mode, frame rate, free memory and streaming activity. If you report a problem, include your Xbox RAM, video settings, game mode and what happened just before it.

## Saves and known limitations

The game autosaves during play. **Save** in the pause menu writes your progress and returns to the game. **Quit** saves and returns to the title screen.

Keep the `*.dat` files and any older `craft.db` together. A failed read of the world index or chest file can lead to lost progress. Keep a separate backup and stop playing if an existing world or chest unexpectedly loads empty.

- Animals can disappear when you travel more than 100 blocks away, even in a pen.
- Allow falling leaves, flowing water and mob drops to settle before quitting. A reload can interrupt pending updates.
- A bedroll under a roof can put you on top of the roof when you respawn.

## Build from source

1. Install the Visual C++ tools for Win32 and set `RXDK_LIBS` to your RXDK root with a trailing backslash. The project expects `include`, `lib` and `bin` under that directory.
2. Open [XBCraft.vcxproj](src/XBCraft/XBCraft.vcxproj) in Visual Studio or use [XBCraft.slnx](src/XBCraft.slnx) with a compatible IDE. The project selects v142, v143 or v145 according to the installed Visual Studio version.
3. Build **Release | Win32**. The post-build steps patch the subsystem, make the XBE, copy the media and pack an Xbox ISO.
4. Deploy the complete `src/XBCraft/Release/Build/XBCraft/` directory. The ISO goes to `src/XBCraft/Release/XISO/XBCraft.iso`.

### Asset tools

- [Mob models](tools/mobs/README.md) — Pack skins, parts and animation clips into `.mob` files or preview them on a PC.
- [Block atlas](tools/atlas/embed.py) — Run `python tools/atlas/embed.py` after changing the atlas. Rebuild the XBE to refresh its embedded fallback.
- [Sound effects](tools/sfx/README.md) — The packer combines 83 CC0 effects into `sfx.bin`. The source list and credits are included.
- [Font](tools/font/bakefont.py) — Bake DejaVu Sans Bold into `font_data.h`.

<details>
<summary>Source directory guide</summary>

```text
src/XBCraft/
│
├── main.cpp          — Entry point, game state machine, main loop
│
├── — World —
├── world.cpp/h       — Procedural terrain and feature generation
├── chunks.cpp/h      — Chunk mesh generation, rendering, toggle gates
├── chunkcache.cpp/h  — Packed chunks, HDD streaming (chunks.dat), and save state
├── grid.cpp/h        — Dense block storage per chunk
├── stream.cpp/h      — Background reads and queued saves
├── trace.cpp/h       — Hang log (D:\xbcraft.log), controlled by TRACE_ON
├── light.cpp/h       — Sunlight and torchlight for one chunk at a time
├── cube.cpp/h        — Block geometry and face building
├── item.cpp/h        — Block type definitions and properties
├── shape.cpp/h       — Shapes of doors, fences, gates, and bedrolls
├── water.cpp/h       — Flowing water
├── grow.cpp/h        — Crops, saplings, grass, and withering leaves
├── chest.cpp/h       — Chest contents (chests.dat)
├── noise.cpp/h       — Perlin noise for terrain generation
├── db.cpp/h          — Migration of v1.1 block edits (craft.db)
├── mob.cpp/h         — Live mobs: movement, behavior, combat, spawning, drawing
├── mobdef.cpp/h      — Species files (mobs/*.mob), loaded on demand
├── mobfmt.h          — Layout of a .mob file
├── weather.cpp/h     — Rain, snow, thunderstorms, and their effect on the sky
├── voxel.cpp/h       — Small solid models of items, for drops and arrows
├── drops.cpp/h       — Items on the ground
├── survival.cpp/h    — Survival rules, inventory, and recipes
├── game.h            — Game mode constants
│
├── — Menus & UI —
├── menu.cpp/h        — All menu screens (main, pause, settings, help)
├── hud.cpp/h         — In-game overlay, inventory, and crafting screens
├── font.cpp/h        — Anti-aliased proportional text
├── font_data.h       — Baked glyph atlas (tools/font)
├── tex.cpp/h         — DDS texture loading with background preload cache
│
├── — Engine —
├── render.cpp/h      — D3D8 device, frame management, fog
├── matrix.cpp/h      — Math (projection, view, item matrix)
├── audio.cpp/h       — Music streaming and sound effect playback
├── sound.cpp/h       — Which sound plays when
├── input.cpp/h       — Xbox controller input
├── ring.cpp/h        — Ring buffer utility
├── util.cpp/h        — General utilities
├── ftol2.cpp         — float-to-int stub (absent from Xbox CRT)
│
├── — Third Party —
├── lodepng.c/h       — PNG texture loading, C-compatible, no STL
├── minimp3.h         — MP3 decode (header only)
│
└── — Config & Platform —
    ├── config.h      — Build constants (seed, chunk size, radii, limits)
    └── windows.h     — Minimal Win32 shim for Xbox build environment
```

</details>

## Credits

**Darkone83 / Team Resurgent** develop the original Xbox port. Thanks to [Michael Fogleman](https://github.com/fogleman/Craft) for Craft, Lode Vandevenne for LodePNG, the minimp3 contributors and the [Xbox-Scene community](https://www.xbox-scene.info). The texture pipeline draws on Team Resurgent’s ScorchedXB.

XBCraft is released for personal, non-commercial use. The original Craft game is MIT licensed. XBCraft-specific code is © Team Resurgent / Darkone83.

<p align="center"><img src="img/Darkone83.png" alt="Darkone83" width="230"></p>

# XBCraft

[![XBCraft cover art. A storm rolls over a riverside farm in the mountains.](img/xbcraft-1.8.png)](https://darkone83.dev/XBCraft)

## [▶ Play it now in your browser](https://darkone83.dev/XBCraft) · [Download for original Xbox](https://github.com/Darkone83/XBCraft/releases/download/2.0.2.2/XBCraft.rar)

**Xbox 2.0.2.2 · A World of Our Own · Phase 2, Your Worlds**  
[Release notes](docs/releases/2.0.2.2.md) · [Player guide](docs/GUIDE.md) · [Changelog](CHANGELOG.md) · [Roadmap](docs/ROADMAP.md) · [Build from source](#build-from-source)

Strike a cave wall with a sounding hammer. A clear chime means there’s Luminite nearby. Three knocks mean something heard you.

XBCraft is a voxel sandbox by **Darkone83 / Team Resurgent**. It started as an original Xbox port of [Michael Fogleman’s Craft](https://github.com/fogleman/Craft). Today you can raise a herd of Mossbacks, build a home in the slate highlands or follow a torn journal page to a temple guarded by a sleeping Sentinel.

The [browser edition](https://darkone83.dev/XBCraft) needs no Xbox. The Xbox edition plays offline and targets original consoles with **64 MB of RAM**. The installation steps and controls below are for Xbox.

## Your worlds

Keep a Survival homestead, a Creative workshop and a third world for exploring a friend’s seed. Each of the three slots has a name, a picture of the last area you visited, a day counter, play time and its own backup.

- Choose **Worlds** and an empty slot to start. Leave the seed blank for a random world or type a word or number to share terrain. Starting positions are randomized separately.
- Highlight an existing world and press **X** to rename, copy, back up, restore or delete it. Copies go into a free slot.
- Choose **Continue** to return to the last world you played.

This release also adds working furnaces, workbench repairs and salvaging, and automatic stepping over single blocks. The two latest patches address save failures, distant lights and blocks that could appear as plain stone. [See what changed since 1.8](docs/releases/2.0.2.2.md).

## Install or update

You need an original Xbox that runs homebrew, a writable hard drive and at least 50 MB free for installation. Allow extra space for exploring, copying and backing up worlds.

> [!IMPORTANT]
> **Copy your entire XBCraft folder to another device before upgrading.** Keep that copy until you’ve checked your worlds, chests and inventory. Restoring a slot replaces its current progress. Deleting a slot also removes its in-game backup.

1. Download [XBCraft.rar](https://github.com/Darkone83/XBCraft/releases/download/2.0.2.2/XBCraft.rar) and extract it on your computer.
2. Transfer the enclosed `XBCraft` folder to your Xbox, for example to `E:\Games\XBCraft\`. For an upgrade, merge into your existing folder. Replace `default.xbe`, `mobs`, `sfx`, `tex` and `tracks` together. Keep your saves and `worlds` folder in place.
3. Launch `default.xbe` from the dashboard. Check for **v2.0.2.2** on the title screen and open **Worlds**. The game moves a pre-2.0.2 single-world save into the first free slot. Older terrain may need an upgrade when you load it.

If a slot or chest unexpectedly looks empty, stop playing. Preserve the entire folder, including temporary files, before retrying. Avoid creating or copying a world into the affected slot. See [saves and older worlds](docs/GUIDE.md#save-system).

## Your first night

1. Hold **LT** on a tree. Press **X** and then **RT** to reach Crafting. Make planks, sticks and a workbench.
2. Place the bench and press **RT** on it to make a wooden pick. Mine stone and coal, then light your shelter. A campfire under a roof will stay dry in a storm.
3. Build a furnace from eight cobble. Press **RT** on it to load fuel and materials. It keeps working while you explore. Come back for food, charcoal, glass or smelted ore.
4. Feed animals to keep them near home. Shear sheep for wool, collect eggs from chickens or milk a calm Mossback with an empty bucket.
5. Take an iron pick and torches underground. Listen for Chimebacks, watch for Knockers and mark your way out. On the surface, read journal pages with **RT** to mark ruins on your mini map.

Prefer to build? Choose **Creative** for flight and the full block palette. For a quieter Survival world, set **Mobs** to **Friendly**.

[Explore the lands](docs/GUIDE.md#lands) · [Meet the Sentinel](docs/GUIDE.md#the-sentinel) · [Learn the hammer sounds](docs/GUIDE.md#sounding-hammer) · [Recipes](docs/GUIDE.md#recipes) · [Farming](docs/GUIDE.md#farming)

## Xbox controls

| Button | In play |
| --- | --- |
| Left stick / right stick | Move / look |
| A | Jump, swim up or fly up |
| B / left stick click | Toggle Creative flight / descend |
| LT | Mine or attack |
| RT | Place, use, eat, interact or strike with the sounding hammer |
| X | Open the Survival inventory, crafting and guide |
| D-pad left / right | Cycle blocks or hotbar slots |
| Right stick click | Zoom |
| Back / Start | Performance overlay / pause |

Open a workbench with **RT** to craft, repair or take items apart. Use **LT** and **RT** to change tabs. In Crafting, press **Y** on a missing ingredient to look it up.

## Performance and feedback

View distance ranges from 2 to 3 chunks on 64 MB consoles and up to 5 on 128 MB consoles. For a lighter load, try 480p, anti-aliasing off and view distance 2. Restart after changing resolution or anti-aliasing.

When [reporting an issue](https://github.com/Darkone83/XBCraft/issues), include your version, platform, mode, world seed if relevant and steps to reproduce it. On Xbox, **Back** shows the frame rate, free memory and streaming activity. Include your RAM size and video settings.

## Build from source

1. Install the Visual C++ Win32 tools. Set `RXDK_LIBS` to your RXDK root with a trailing backslash. The project expects `include`, `lib` and `bin` there.
2. Open [XBCraft.vcxproj](src/XBCraft/XBCraft.vcxproj) or [XBCraft.slnx](src/XBCraft.slnx) in a compatible Visual Studio version. The project selects v142, v143 or v145.
3. Build **Release | Win32**. The post-build step creates the XBE, copies the media and packs an Xbox ISO.
4. Deploy the complete `src/XBCraft/Release/Build/XBCraft/` folder. The ISO is in `src/XBCraft/Release/XISO/`.

The [xbe directory](xbe) contains the packaged Xbox files. See the [source guide](docs/GUIDE.md#project-structure) for the game systems.

| Asset | Tools |
| --- | --- |
| Ten mob models | [Pack and preview skins, geometry and animation](tools/mobs/README.md) |
| Blocks and menu art | [Embed the block atlas](tools/atlas/embed.py) · [Build the Worlds screen sheet](tools/atlas/worlds.py) |
| Sound | [Pack 103 effects from 100 recordings and view the credits](tools/sfx/README.md) |
| Font | [Bake DejaVu Sans Bold](tools/font/bakefont.py) |

## Credits

**Darkone83 / Team Resurgent** develop XBCraft. Thanks to [Michael Fogleman](https://github.com/fogleman/Craft) for Craft, Lode Vandevenne for LodePNG, the minimp3 contributors and the [Xbox-Scene community](https://www.xbox-scene.info). The texture pipeline draws on Team Resurgent’s ScorchedXB.

XBCraft is released for personal, non-commercial use. The original Craft game is MIT licensed. XBCraft-specific code is © Team Resurgent / Darkone83.

<p align="center"><img src="img/Darkone83.png" alt="Darkone83" width="230"></p>

# XBCraft changelog

[Download 1.8](https://github.com/Darkone83/XBCraft/releases/tag/1.8) · [Installation and saves](README.md#install-or-update) · [1.8 release notes](docs/releases/1.8.md)

**Upgrading from 1.1?** The public 1.8 release includes the work from 1.2 through 1.8. Versions 1.2–1.7 below mark development builds. Back up the entire game folder before loading an older world.

| Version | Highlights |
| --- | --- |
| [1.8](#18--weather-world-upgrades-and-3d-pickups) | Storms, snow, rain-fed crops, rotating drops and upgrades for older worlds |
| [1.7](#17--farming-water-and-homesteads) | Lakes, crops, swimming, storage, bedrolls, bows and building parts |
| [1.6](#16--sound-menus-and-video-options) | Sound effects, new font and menus, adjustable video settings |
| [1.5](#15--animals-enemies-and-combat) | Six mobs, swords, combat, loot and cooking |
| [1.4](#14--sunlight-and-torches) | Sunlight, torchlight and soft corner shading |
| [1.3](#13--background-streaming-and-diagnostics) | Background disk I/O, memory reuse and the performance overlay |
| [1.2](#12--survival-and-crafting) | Health, hunger, inventory, tools, mining and crafting |
| [1.1](#11--mode-selection) | Creative and the Survival preview |
| [1.0](#10--initial-release) | First public Xbox build |

## 1.8 — Weather, world upgrades and 3D pickups

### Weather and farming

- Added rain, drifting snow in cold regions and thunderstorms with lightning flashes followed by delayed thunder. Storms darken the sky and bring fog closer.
- Roofs and water surfaces stop precipitation. Rain gets quieter under cover and falls silent underwater. Sleeping until morning clears the weather.
- Added a Weather toggle in Settings. Saves now remember the weather and its remaining duration in four-second increments.
- Exposed crops in rain get the same growth bonus as irrigated crops. At light level 9 or higher, the chance of advancing on a growth check rises from 35% to 85%. Snow gives no bonus, and rain and irrigation do not stack.
- Kept storm lighting separate from the day and night cycle. A dark afternoon still counts as daytime for sleep and enemy behavior.

### Items, combat and fixes

- Full inventories now send excess harvests and mining drops to the ground. A ripe crop can spill both grain and seeds on the same harvest.
- Replaced flat pickup sprites with rotating 3D models. A second model shows stacks of two or more. Arrows now point along their flight path.
- Added an empty bucket to Creative so players can remove still water without changing the Survival inventory. You can now scoop water without aiming at a solid block behind it.
- Increased the share of spawn attempts assigned to crawlers because their wider bodies fit fewer locations.

### Saves and engine

- Older worlds now use the lake and snow generator for untouched terrain. Saved chunks retain their edits. Chunks with pending 1.1 block edits use the original terrain before those edits are applied.
- Extended `mode.dat` from two to four bytes while retaining support for the older one-byte and two-byte formats.
- Built pickup models once from the block atlas in a shared vertex buffer. The renderer combines straight runs of exposed icon edges and skips pickups beyond 40 blocks. The game keeps up to 32 ground stacks and reuses the oldest slot when full.
- Limited precipitation to 384 particles around the player. The renderer checks 16 columns per frame for cover and draws batches of up to 64 particles.
- Expanded the sound bank from 81 to 83 effects with rain and thunder.
- Removed the XMV intro and its playback library. Startup now goes directly to the loading screen.

## 1.7 — Farming, water and homesteads

### Growing food and exploring

- Added lakes, sandy lake beds and snowy regions to newly generated worlds. In this version, existing worlds kept their original terrain generator.
- Added buckets and flowing water. Water falls through openings, spreads up to five blocks sideways and can form a new source between two supported still-water blocks.
- Hold **A** to swim upward or climb ashore. Survival players have 12 seconds of air underwater. Dropped items float.
- Added four crop stages. Plant seeds from tall grass on dirt or grass. Harvest golden crops for 1–3 grain and 1–2 seeds. An early harvest returns one seed.
- Added irrigation within four blocks and a minimum growth light level of 9. Torchlight can support crops and saplings.
- Added saplings, tree growth and gradual leaf decay after cutting a trunk. Natural leaves can drop saplings, apples and sticks. Player-placed leaves stay in place.
- Grass spreads to nearby dirt. Tall grass and flowers can return to edited ground.

### Building and Survival

- Added two-block doors, connecting fences and gates. Press **RT** to open or close doors and gates. They check for players and mobs before closing.
- Added 27-slot Survival chests. Press **Y** to transfer a stack between the chest and inventory. Empty a chest before breaking it. Each world can store up to 64 occupied chests in `chests.dat`.
- Added bedrolls. Press **RT** to set the respawn location. At night, sleeping skips to morning and clears hostiles if no enemy is within 12 blocks.
- Added bows and arrows. A bow lasts 200 uses, arrows deal six damage points, and arrows that strike solid blocks have a 75% chance of dropping for recovery.
- Added bandages that restore up to four hearts. Wool, feathers, cloth and silk now have uses in crafting.
- Expanded crafting from 26 to 69 recipes, including all 32 colored blocks. Use D-pad left and right to switch between Basics, Tools and weapons, Building and Colored blocks.

### Engine and assets

- Added shared box geometry for drawing and targeting doors, gates, fences and bedrolls. Water uses a separate translucent pass with stepped surfaces and underwater fog.
- Added a versioned copy of the block atlas inside the XBE. The loader uses it if the external texture is missing, invalid or outdated. Run `tools/atlas/embed.py` after editing the atlas.
- Expanded the sound bank from 70 to 81 effects and raised the playback system's capacity to 128 effects.

## 1.6 — Sound, menus and video options

### Sound and interface

- Added 70 effects covering footsteps, digging, building, combat, pickups, crafting and menu actions. Footsteps and tool sounds change with the material underfoot or under the crosshair.
- Gave all six mobs idle and hurt sounds. Enemies call out when they spot the player. Nearby sounds fade with distance, and birds and crickets follow the time of day.
- Added separate music and sound-effect volume controls from 0 to 10. Use left and right in Settings to adjust values.
- Reworked menus, loading screens, inventory and the guide with mixed-case text and an anti-aliased proportional font based on DejaVu Sans Bold.
- Added Fade out, Always and Off options for Survival tips. By default, each new goal appears for 12 seconds and fades near the end. The inventory also shows the current goal.

### Video and engine

- Added a choice between automatic video selection and 480-line output, plus optional 2× multisampling. Auto selects 720p when enabled in the Xbox dashboard. Video changes take effect on restart.
- Fixed standard-definition startup to request interlaced output explicitly for Xbox 1.6 compatibility. If multisampling fails or leaves less than 30 MiB free at startup, the renderer retries without it. A failed video mode falls back to 480i.
- Added the active resolution and anti-aliasing status to the **Back** performance overlay.
- Moved queued sound-effect playback to the audio thread. Added tools to pack `sfx.bin` and generate the embedded font atlas.

## 1.5 — Animals, enemies and combat

### Mobs and Survival

- Added pigs, sheep and chickens that gather on grass in daylight and flee when hit. Chickens flap as they fall.
- Added three enemies for dark areas. Ghouls chase and strike, crawlers leap, and spitters keep their distance and fire arcing shots. Direct sunlight damages exposed enemies.
- Added All, Friendly and Off settings for mobs. Creative mode allows animals only.
- Hold **LT** to attack a mob within four blocks. Hits cause knockback, and players get half a second of protection between enemy blows.
- Added wood, stone and iron swords. They deal 5, 7 and 9 damage points and last 60, 140 and 320 uses respectively.
- Animals provide raw meat, sheep provide wool and chickens can drop feathers. Ghouls can drop cloth, crawlers silk and spitters coal.
- Added furnace cooking. Two raw meat and one plank yield two cooked meat. A cooked portion restores nine hunger points, while a raw portion restores three.
- Added ground pickups that merge nearby matching stacks. Walk over them to collect them. Uncollected items normally expire after five minutes in loaded chunks.

### Saves and tools

- Added `mobs.dat` to save nearby animals and ground items. Hostiles are temporary. Animals more than 100 blocks away are removed, so even enclosed animals can disappear.
- Capped natural populations at eight animals and eight enemies. Mobs make behavior decisions ten times a second, with movement updated every frame.
- Added mob count and update time to the **Back** overlay. The renderer checks distance and camera visibility before drawing mobs.
- Added the `MOB1` format and Python tools for packing and previewing species. Each file combines a palettized skin, body parts, behavior settings, drops and five animation clips.

## 1.4 — Sunlight and torches

- Craft four torches from one coal and one stick without a workbench. A new Survival goal introduces the recipe after you find coal.
- Place torches on the ground or on walls. Removing the last supporting block dislodges a torch and returns it to your Survival inventory if there is room.
- Added torches, workbenches and furnaces to the Creative inventory.
- Sunlight cools to blue at night while placed torches and furnaces keep their brightness. Glass lets direct sunlight through and leaves diffuse it.
- Held items take on the light around the player. A held torch stays bright but only lights the world once placed.
- Stored sunlight and local light in separate four-bit channels. The default Xbox rendering path combines them in three texture stages and averages nearby light samples at face corners.
- Added a 15-block margin around each chunk for lighting calculations. Block edits trigger updates across chunk boundaries, starting with the edited chunk.
- Updated run-length compression to skip empty space above the terrain and reject runs that extend beyond world height. Lighting is rebuilt from block data when needed.

## 1.3 — Background streaming and diagnostics

- Press **Back** during play to see frame rate, worst frame time, free memory, chunk counts, mesh sizes and disk activity. The HUD also warns when a queued write fails.
- Fixed **Back** reopening Settings on the way to Pause. Starting a new game from Pause now saves the current world before showing the mode picker.
- Exit finishes queued work before returning to the Xbox dashboard.
- Moved music reads, chunk reads and save writes to a background worker, in that priority order. Terrain generation and mesh building still run on the main thread.
- Kept nearby chunk grids unpacked and compressed more distant grids in memory. Reused standard 80 KiB grid allocations when loading new terrain.
- Allowed a chunk to reload from its latest queued save before the disk write finishes. Failed writes are retried.
- Changed music playback to read compressed audio in 32 KiB blocks and decode one MP3 frame at a time into a 256 KiB DirectSound buffer.
- Added direct loading for compatible DXT1 textures and a watchdog that logs the current game, music and loader operations after a four-second stall.

## 1.2 — Survival and crafting

- Expanded the Survival preview into a playable mode with health, hunger, exhaustion, regeneration, fall damage and respawning. Starvation leaves half a heart and death preserves your inventory.
- Find apples in leaves and grain in tall grass. Three grain make a loaf of bread.
- Open the 36-slot inventory with **X**. Use **A** to move stacks, **Y** to split them and **Black** to discard items. Nine slots make up the hotbar.
- Added 21 recipes, including recipes that require a nearby workbench or furnace. The Guide helps you find missing ingredients, and 14 goals lead from gathering wood to crafting an iron pickaxe.
- Added pickaxes, axes and shovels in wood, stone and iron. The three tiers last 60, 140 and 320 uses respectively. Matching the tool to the block speeds up mining.
- Added layered Survival terrain with stone, coal veins, iron veins below Y 26 and an unbreakable floor. Mine coal with a wooden pickaxe or better, then use a stone pickaxe or better to collect iron ore for smelting.
- Hold the left trigger to mine. Aiming slows while mining and progress survives a brief slip off the target. Reach is five blocks in Survival and eight in Creative.
- Replaced sparse block storage with grids that use one byte per block. Chunk generation and mesh building prioritize nearby terrain and target a four-millisecond budget per frame.
- Expanded the edited-chunk index to 2,048 entries and added migration of older edits from `craft.db` to `chunks.dat` as chunks load.
- Changed the autosave interval from five to 15 seconds and spread edited chunk writes across frames. Added `survival.dat` for inventory, health, hunger, spawn and goal progress.

## 1.1 — Mode selection

[Original 1.1 release](https://github.com/Darkone83/XBCraft/releases/tag/1.1)

- Added a mode picker when starting a world from the title screen or pause menu. The game remembers the selection in `mode.dat`.
- Creative kept free flight and unrestricted building. The first Survival preview disabled flight. Health, hunger and resource costs followed in 1.2.
- Split the pause menu’s Save and Quit actions. Save returns to play. Quit saves the world and returns to the title screen.
- Moved the held block to screen space, corrected targeting at the crosshair and made world geometry darken with the sky.
- Consolidated menu screens and added a version number to the title screen.

## 1.0 — Initial release

[Original 1.0 release](https://github.com/Darkone83/XBCraft/releases/tag/1.0)

- Brought Michael Fogleman’s Craft to the original Xbox with controller support, first-person building, free flight and a wireframe block selection.
- Generated terrain from a new seed for each world. Added day and night, fog, trees, plants and clouds.
- Streamed chunks from the hard drive. Saved block edits, player position, facing direction and time of day.
- Added a pause menu, controls screen, display options, adjustable view distance and persistent settings.
- Included title and gameplay music, an intro movie, texture preloading and world loading progress.

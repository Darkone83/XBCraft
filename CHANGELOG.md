# XBCraft changelog

[Play it now in your browser](https://darkone83.dev/XBCraft) · [Xbox 2.0.2.2](https://github.com/Darkone83/XBCraft/releases/tag/2.0.2.2) · [Release notes](docs/releases/2.0.2.2.md) · [Installation and saves](README.md#install-or-update) · [Roadmap](docs/ROADMAP.md)

**2.0.2.2 is part of Your Worlds, the second phase of A World of Our Own.** It brings together the work from 1.9 through 2.0.2.2 for players upgrading from [1.8](docs/releases/1.8.md). The earlier 1.8 release included the work from 1.2 through 1.8.

Back up your entire game folder before updating. The [save guide](docs/GUIDE.md#save-system) covers migration, backups and recovery.

| Version | Highlights |
| --- | --- |
| [2.0.2.2](#2022--block-and-rename-fixes) | Corrected rendering across chunks and improved save and rename handling |
| [2.0.2.1](#2021--safer-saves) | Better handling of failed reads and distant glowing blocks |
| [2.0.2](#202--your-worlds) | Save slots, working furnaces, workbench repairs and stepping up blocks |
| [2.0.1](#201--more-blocks) | 58 new blocks and items, ten more slab and stair materials |
| [1.12](#112--forgotten-lands) | Deserts, marshes, highlands, surface ruins, relics and a mini map |
| [1.11](#111--hearth-and-home) | Campfires, furniture, livestock and armor |
| [1.10](#110--the-living-world) | Mossbacks, forests and ambient wildlife |
| [1.9](#19--echoes-below) | Caves, Luminite and resonance mining |
| [1.8](#18--weather-world-upgrades-and-3d-pickups) | Storms, snow, rain-fed crops, rotating drops and upgrades for older worlds |
| [1.7](#17--farming-water-and-homesteads) | Lakes, crops, swimming, storage, bedrolls, bows and building parts |
| [1.6](#16--sound-menus-and-video-options) | Sound effects, new font and menus, adjustable video settings |
| [1.5](#15--animals-enemies-and-combat) | Six mobs, swords, combat, loot and cooking |
| [1.4](#14--sunlight-and-torches) | Sunlight, torchlight and soft corner shading |
| [1.3](#13--background-streaming-and-diagnostics) | Background disk I/O, memory reuse and the performance overlay |
| [1.2](#12--survival-and-crafting) | Health, hunger, inventory, tools, mining and crafting |
| [1.1](#11--mode-selection) | Creative and the Survival preview |
| [1.0](#10--initial-release) | First public Xbox build |

## 2.0.2.2 — Block and rename fixes

[Public Xbox release](docs/releases/2.0.2.2.md) · Phase 2, Your Worlds

- Fixed new materials appearing as ordinary stone when a chunk and its eight neighbors used more than 64 distinct extended block types between them. The issue affected rendering and lighting. The saved blocks were intact. Each chunk still supports 64 extended types alongside the original blocks.
- Fixed a failure during world renaming that could delete `world.dat` and make the slot appear free.
- Saves no longer write over the inventory, chest, animal, furnace and other small files in place. The game finishes writing each temporary file before replacing its predecessor. An interrupted replacement can leave files awaiting recovery.

## 2.0.2.1 — Safer saves

Development build.

### Saves

- Fixed backups that deleted good data. If a save file existed but couldn't be read, the backup treated it as missing, deleted the older copy of that file and reported success. Restores, copies and the move from older versions had the same problem.
- Backups, restores and copies now stage a full set of files before replacing the destination. This needs free space for the whole world.
- The game checks for unreadable files before opening a world. It identifies the problem file so you can retry or restore a backup.
- The slot list distinguishes an unreadable `world.dat` from a missing file.
- If a saved chunk can't be read during play, new land shows in its place, but the game never saves it over the original.
- Inventory, chest, furnace, animal and position files with damaged contents are renamed to `.bad` instead of being overwritten.
- If the saved position is lost in Survival, the player starts near the respawn point and keeps their items.

### Graphics

- Fixed crystals, lanterns, torches, candles and glowing runes that disappeared in dark places more than one or two chunks away. Crystals and other solid blocks left a hole there.
- Crystals and other glowing blocks now glow in the hand and as drops too.

## 2.0.2 — Your worlds

Development build.

### Worlds

- Added three save slots with names, play time and a day counter. Copy, back up, restore, rename and delete worlds from the new **Worlds** screen.
- Added a choice of seed for new worlds.
- Each world now has its own folder in `D:\worlds`. The first start moves an existing world into a free slot.

### Crafting

- Furnaces have their own screen, with slots for input, fuel and output. They burn coal, charcoal, wood and more, and keep working while you're away. Four actions load them for you: smelt ore, cook food, make charcoal and bake blocks.
- Workbenches have their own screen. Besides crafting, they repair worn tools, weapons and armor, and take things apart.
- The Crafting tab of the inventory now shows only what you can make by hand or at a campfire.
- Furnaces glow only while they burn.

### Movement

- Walk against a single block for a moment to step up onto it. Fences still keep you out.
- Set the view to 1.5 blocks above the ground.

## 2.0.1 — More blocks

Development build.

- Added 58 blocks and items: pine, birch and bog oak planks, timber frames, plaster, clay and slate roof tiles, seven kinds of brick and stone, reed mats, checkered floors, grates and chains.
- Added slabs and stairs in ten more materials, including both roof tiles. They have their own group in the Crafting tab.
- Added tulips, daisies, tall sunflowers, bluebells, clover, fronds, thistles and bamboo. Bamboo grows up to six blocks high.
- Added flowerpots, vases, candles, bones and cobwebs. Look for them in ruins.
- Added black stone, bronze, glowing runes, crystals and stone faces. Creative has all of them. Survival can craft the plain ones.
- Raised the number of block types from 256 to more than 60,000. Each chunk keeps a small table of the new blocks that it uses, for up to 64 kinds per chunk. Older worlds load without conversion.
- Raised the view from about one block to 1.75 blocks above the ground. It dips when something solid is right above you.
- Doubled the block atlas to 512 tiles. It uses 16-bit color, so it takes no more video memory than before.

## 1.12 — Forgotten Lands

Development build.

- Added deserts, marshes and highlands, with their own blocks, plants and recipes.
- Added towers, camps, desert temples and marsh villages, plus the Sentinel, a guardian that drops relics.
- Added a mini map, a compass and journal pages that mark ruins.
- Older worlds upgrade to the deeper world format when they load. The game keeps a copy in `D:\backup`.
- Each new game starts at a random place.
- Fixed a memory overwrite caused by a light on the highest block of an area.

## 1.11 — Hearth and Home

Development build.

- Added campfires with fuel, smoke and a struggle against the rain, plus charcoal and iron armor.
- Added slabs, stairs, tables, chairs, shutters, rugs, bookshelves, hay and thatch.
- Animals that you feed are yours, and stay when you travel. Added carrots, potatoes, eggs, milk, shears and compost.

## 1.10 — The Living World

Development build.

- Added the Mossback, pines, birches, berries, mushrooms, reeds, butterflies, birds and fireflies.
- Hunger now drops half as fast, and anti-aliasing is off by default.

## 1.9 — Echoes Below

Development build.

- Added caves, Luminite, the sounding hammer, the Chimeback, the Knocker and underground ruins.

## 1.8 — Weather, world upgrades and 3D pickups

[Original 1.8 release notes](docs/releases/1.8.md)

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

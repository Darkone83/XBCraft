# XBCraft roadmap

[Play it now in your browser](https://darkone83.dev/XBCraft) · [Xbox release notes](releases/2.0.2.2.md) · [Changelog](../CHANGELOG.md) · [Project home](../README.md)

## 2.0 — A World of Our Own

**Current release · 2.0.2.2 · Phase 2, Your Worlds**

We’re releasing 2.0 in four phases. The first two give you more to build with and room to keep several worlds. The next two will connect the journal pages, the Sentinels and the ruins into a journey you can follow through one of those worlds.

| Phase | Release | Status | What it brings |
| --- | --- | --- | --- |
| 1 · Foundation | 2.0.1 | Included | More block IDs, a larger texture atlas and 58 new blocks and items |
| 2 · Your Worlds | 2.0.2 through 2.0.2.2 | Current | Three save slots, shareable seeds, working furnaces, repairs and save fixes |
| 3 · Progression | 2.0.3 target | Proposed | Journal chapters, Luminite equipment and achievements |
| 4 · Encounters | 2.0.4 target | Proposed | Regional guardians and a rare underground city |

The remaining version numbers are targets. We’ll use patch releases within a phase for fixes as hardware testing turns them up. There are no fixed dates.

### Phase 1 · Foundation

A bigger building palette had to fit the original **64 MB Xbox**. Each block still occupies one byte in the chunk grid. A table of 64 two-byte entries lets each chunk use up to 64 distinct extended block IDs alongside the original blocks. Existing block numbers stay valid.

The atlas now holds 512 tiles. Using 16-bit color keeps its texture memory cost level with the previous atlas. Builders get new planks, roof tiles, stairs, slabs, plants, furniture details, black stone and bronze. The city’s building materials are already in the game. The city itself is planned for Phase 4.

### Phase 2 · Your Worlds

Open **Worlds** to create a Survival or Creative world. Choose a seed or let the game pick one. Sharing a seed shares the terrain, while the starting position is still random. A previous single-world save moves into the first available slot.

- **2.0.2** added names, day counts, play time, biome pictures and one backup per slot. It also brought furnace queues, workbench repairs, salvaging and stepping up a block.
- **2.0.2.1** improved file-read checks, copying and restore behavior. It also fixed glowing blocks disappearing in the distance.
- **2.0.2.2** fixed incorrect block appearances and lighting across neighboring chunks. It also changed how the game renames worlds and replaces small save files.

See [world management and recovery](GUIDE.md#save-system) for the controls and upgrade precautions.

### Phase 3 · Progression

A journal page can already lead you to a ruin. We want each discovery to tell you more about who built it and why the Sentinels still guard it.

- Collect numbered journal chapters and read them in order, even if you discover the ruins out of order.
- Use Luminite and Sentinel relics to craft tools and armor beyond iron.
- Build an achievements page into the inventory, starting with the goals the game already tracks.

### Phase 4 · Encounters

The proposed finale is a rare underground city. Look for clues across the surface, face two or three guardians tied to different lands and uncover the route below. Each guardian should reward a different approach to the fight.

Only one of these guardians should be active at a time. The city should load in pieces as you explore, using the same chunk streaming as the surrounding caves.

## 2.1 · Multiplayer

We’re reserving **2.1** for multiplayer. Networking, player counts and cross-platform support are still open questions. The browser edition is a separate way to play XBCraft.

## Testing on original hardware

The 1.12 stabilization priorities carry through every 2.0 phase. We’ll keep checking highland memory use, Sentinel balance and the upgrade path for older worlds.

- On a 64 MB Xbox, compare free memory and frame times at view distance 3 while moving through steep terrain with weather, active mobs and new chunks loading.
- Load an old settlement and check terrain seams, buildings, chests, animals and inventory. Exercise backup, restore, rename and copy with limited disk space.
- Test large builds with many of the newer materials across chunk boundaries, then leave the area and return.
- Keep encounters within the active mob budget and check how much memory remains when a guardian and its surroundings first load.

## How we got here

| Milestone | What reached the game |
| --- | --- |
| 1.9 · Echoes Below | Sounding hammer, Luminite, Knockers, Chimebacks and underground ruins |
| 1.10 · The Living World | Mossbacks, new trees, forage and ambient wildlife |
| 1.11 · Hearth and Home | Campfires, furniture, livestock, more crops, charcoal and armor |
| 1.12 · Forgotten Lands | Deserts, marshes, highlands, ruins, the Sentinel, relics and a mini map |

[Read the full release history](../CHANGELOG.md)

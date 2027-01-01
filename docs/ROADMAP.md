# XBCraft roadmap

[Back to XBCraft](../README.md) · [Changelog](../CHANGELOG.md) · [1.8 release notes](releases/1.8.md)

**Proposed milestones for 1.9 through 2.0.** Features and version assignments may change as we test on original Xbox hardware. We haven’t set release dates.

We want players to be able to listen to a hillside, hear a clue about what’s inside and decide whether it’s worth making enough noise to dig deeper. That idea connects the next few updates, from the creatures underground to the ruins above them.

| Version | Theme | Main additions |
| --- | --- | --- |
| 1.9 | Echoes Below | Resonance mining, Luminite, two underground creatures and the first ruins |
| 1.10 | The Living World | Mossbacks, new vegetation, animal behavior and ambient wildlife |
| 1.11 | Hearth and Home | Campfires, furniture, decorative blocks, farming and persistent livestock |
| 1.12 | Forgotten Lands | More ruins, new biomes and exploration rewards |
| 2.0 | A World of Our Own | Longer progression, unique encounters, achievements and world management |

## 1.9 — Echoes Below

### Listen before you dig

Strike stone with a sounding hammer and listen for the reply. A hollow echo might lead to an underground chamber. Three knocks could mean something heard you first.

| Response | What it could mean |
| --- | --- |
| Dull thud | Ordinary stone |
| Hollow echo | Open space behind the rock |
| Low crackle | Coal nearby |
| Metallic ring | Iron nearby |
| Crystalline chime | Luminite nearby |
| Three uneven knocks | A Knocker has heard you |

Pair each sound with a distinct controller vibration and a subtle crosshair cue so players can use the hammer with the volume down. Let players deliberately draw an enemy toward a sound, then take another route.

### Luminite and underground life

- **Luminite** would run through dark stone in bright green veins, taking its colors from the original Xbox. Start with a lantern and an upgraded resonance hammer. Later uses could include a home beacon, luminous glass, glowing bricks and arrows that briefly light their landing spot.
- **Chimeback** would be a passive, armored cave animal with mineral plates on its back. It would answer hammer strikes, gather near exposed ore, shed crystal fragments and curl up when threatened.
- **The Knocker** would be a blind, long-armed hunter that investigates mining and building sounds. It could imitate the rhythm of a pickaxe, search the last place it heard a player and retreat from strong light.
- **Underground ruins** would give those sounds a destination. A hollow echo could lead to an abandoned mineshaft with timber supports or a stone shrine lit by Luminite.

### Protect existing worlds

Before shipping 1.9, prioritize safe recovery from failed world-index and chest reads. A failed load should leave the original files intact for a retry. Check that flowing water, leaf decay and pending mob drops survive a save and reload.

## 1.10 — The Living World

- Introduce the **Mossback**, a neutral woodland animal with bark and flowers on its back. It would graze near water, encourage nearby plants to grow and defend itself if attacked.
- Add more vegetation, fireflies near water at night, morning fog around lakes and wind that changes with the weather. Explore rare meteor showers.
- Give animals a reason to seek shelter during storms. Let thunder mask mining sounds so a storm can change how players approach a Knocker.

## 1.11 — Hearth and Home

- Keep livestock associated with a homestead when the player travels beyond the active simulation area. Test leaving a pen, saving far away and returning to the same animals.
- Expand farming and add campfires for outdoor cooking.
- Give builders more wood varieties, furniture, shutters, wool rugs and wall-mounted lanterns.

## 1.12 — Forgotten Lands

- Expand the first underground ruins into a network of discoveries across new biomes. Ideas include overgrown homesteads, ruined watchtowers, abandoned campsites and underground sanctuaries.
- Match rewards to each location. A camp could supply food for the trip home, while a deep shrine might hold rare materials.
- Add navigation aids such as a craftable compass and home coordinates in the inventory.

## 2.0 — A World of Our Own

Connect exploration, crafting and settlement building through longer-term goals and encounters tied to the ruins. Add achievements and explore named worlds, a day counter and better tools for managing saves.

## Designing for 64 MB

The original **64 MB Xbox** remains the baseline. Keep the existing active mob limits while adding species. Check a small area of resident terrain only when the hammer strikes. Build ruins from compact templates using the world seed, then render them as ordinary blocks. Reuse the atlas, lighting and particle systems where possible.

These initial estimates cover the proposed additions across several milestones. Actual memory use still needs to be measured on hardware.

| Area | Proposed additional RAM |
| --- | ---: |
| Three new mob species | 128–256 KB |
| Sound effects | 256–512 KB |
| Structure templates | 32–64 KB |
| Textures and item models | 64–128 KB |
| Ambient particles | 32–64 KB |
| Resonance and AI state | 16–32 KB |
| Other overhead | 128 KB |
| **Total** | **656–1,184 KB** |

For each milestone, compare free memory and worst frame time against the previous build on a 64 MB console. Include a test with active mobs, weather and new terrain loading at the same time.

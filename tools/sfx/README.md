# XBCraft sound effects

[XBCraft](../../README.md) uses 103 sound entries made from 100 source recordings. [sfxpack.py](sfxpack.py) reads [sounds.txt](sounds.txt) in order and writes one `sfx.bin` for the Xbox.

## Build

Use Python 3 with FFmpeg on your PATH. Run these commands from `tools/sfx`.

```sh
python -m pip install numpy
python sfxpack.py ../../src/XBCraft/Media/sfx/sfx.bin -v
```

The optional `-v` prints each effect's duration and sample rate. The packer trims silence, applies the requested level and fades, then stores 16-bit mono PCM at 22,050 or 11,025 Hz.

The Xbox build copies [Media/sfx](../../src/XBCraft/Media/sfx) into the game directory. To update an existing installation directly, copy the new `sfx.bin` into `sfx/` beside `default.xbe`.

## Replace an effect

Put the replacement MP3 in [src](src). Edit the second column of its line in [sounds.txt](sounds.txt), omitting the `.mp3` extension. Some effects share a recording. Use a new filename to change just one of them.

Each row gives the effect name, source filename without extension, maximum seconds and level in dB. The optional fifth field is the fade length in seconds. The optional sixth field sets the echo delay in seconds and the fraction retained per repeat, separated by a comma. For example, the Knocker's knock uses these settings.

```text
knock  impactWood_heavy_003  0.45  -1  0  0.11,0.35
```

Keep the entries in the same order as the `SND_*` values in [sound.h](../../src/XBCraft/sound.h). The game selects sounds by position and rejects a pack whose entry count differs from `SND_COUNT`. If you add an effect, update both files and rebuild the XBE and sound pack together.

## Recording credits

The recordings are [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/). They come from the `game-sound-effects` 0.2 package on npm, which collects and trims sounds from the following sources.

- **Freesound (FSD50K)** — `gasp-1`, `gasp-2`, `pig-2`, `pig-3`, `pig-4`, `chicken-1`, `chicken-2`, `chicken-3`, `cow-1`, `drip-1`, `drip-4`
- **Kenney, impact-sounds** — `footstep_grass_000`, `footstep_grass_001`, `footstep_grass_002`, `footstep_snow_000`, `footstep_snow_001`, `footstep_snow_002`, `footstep_concrete_000`, `footstep_concrete_001`, `footstep_concrete_002`, `footstep_wood_000`, `footstep_wood_001`, `footstep_wood_002`, `impactMining_000`, `impactMining_001`, `impactMining_002`, `impactMining_003`, `impactPlank_medium_000`, `impactGlass_medium_000`, `impactSoft_medium_001`, `impactSoft_medium_003`, `impactWood_medium_000`, `impactPunch_medium_000`, `impactPunch_medium_001`, `impactPunch_heavy_000`, `impactSoft_heavy_000`, `impactMetal_medium_000`, `impactWood_heavy_000`, `impactWood_heavy_003`, `impactBell_heavy_000`, `impactGlass_light_000`, `impactPlank_medium_001`
- **Kenney, interface-sounds** — `tick_001`, `click_002`, `back_001`, `error_004`, `confirmation_002`, `confirmation_004`, `glass_001`, `drop_003`
- **Kenney, rpg-audio** — `bookOpen`, `doorOpen_1`, `doorClose_1`, `creak1`, `cloth1`
- **OpenGameArt** — `leaves-1`, `leaves-3`, `campfire-1`, `scissors-1`, `hiss-3`, `wood_chop-2`, `wood_chop-3`, `wood_chop-4`, `dig-1`, `whoosh-2`, `whoosh-5`, `twig_snap-1`, `eat-1`, `eat-4`, `pop-2`, `hammer-2`, `sheep-1`, `sheep-2`, `sheep-3`, `zombie-1`, `zombie-2`, `zombie-4`, `zombie-5`, `hiss-1`, `hiss-2`, `squish-3`, `frog-1`, `frog-2`, `frog-4`, `squish-1`, `squish-2`, `bird-4`, `bird-5`, `crickets-1`, `splash-1`, `swim-1`, `pour-1`, `arrow-1`, `arrow-2`, `rain-2`, `thunder-1`, `breath-3`, `roar-3`, `scream-1`, `chime-1`

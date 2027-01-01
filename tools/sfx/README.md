# XbCraft sound effects

`sfxpack.py` packs the recordings in `src` into one `sfx.bin`.

## Build

1. Install ffmpeg, and then run `pip install numpy`.
2. Run `python sfxpack.py ../../src/XBCraft/Media/sfx/sfx.bin`.
3. Copy `sfx.bin` to the `sfx` folder next to `default.xbe`.

To replace a sound, put an MP3 or any other file that ffmpeg can read in `src` with an `.mp3` name, and change its line in `sounds.txt`. Keep the order of the list.

## License

All recordings are [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/): free to use and redistribute, with no credit required. They come from the `game-sound-effects` 0.2 package on npm, which collects and trims them from these sources:

- **Freesound (FSD50K):** `gasp-1`, `gasp-2`, `pig-2`, `pig-3`, `pig-4`, `chicken-1`, `chicken-2`, `chicken-3`
- **Kenney, impact-sounds:** `footstep_grass_000`, `footstep_grass_001`, `footstep_grass_002`, `footstep_snow_000`, `footstep_snow_001`, `footstep_snow_002`, `footstep_concrete_000`, `footstep_concrete_001`, `footstep_concrete_002`, `footstep_wood_000`, `footstep_wood_001`, `footstep_wood_002`, `impactMining_000`, `impactMining_001`, `impactMining_002`, `impactMining_003`, `impactPlank_medium_000`, `impactGlass_medium_000`, `impactSoft_medium_001`, `impactSoft_medium_003`, `impactWood_medium_000`, `impactPunch_medium_000`, `impactPunch_medium_001`, `impactPunch_heavy_000`, `impactSoft_heavy_000`
- **Kenney, interface-sounds:** `tick_001`, `click_002`, `back_001`, `error_004`, `confirmation_002`, `confirmation_004`
- **Kenney, rpg-audio:** `bookOpen`, `doorOpen_1`, `doorClose_1`, `creak1`, `cloth1`
- **OpenGameArt:** `leaves-1`, `leaves-3`, `wood_chop-2`, `wood_chop-3`, `wood_chop-4`, `dig-1`, `whoosh-2`, `whoosh-5`, `twig_snap-1`, `eat-1`, `eat-4`, `pop-2`, `hammer-2`, `sheep-1`, `sheep-2`, `sheep-3`, `zombie-1`, `zombie-2`, `zombie-4`, `zombie-5`, `hiss-1`, `hiss-2`, `squish-3`, `frog-1`, `frog-2`, `frog-4`, `squish-1`, `squish-2`, `bird-4`, `bird-5`, `crickets-1`, `splash-1`, `swim-1`, `pour-1`, `arrow-1`, `arrow-2`, `rain-2`, `thunder-1`

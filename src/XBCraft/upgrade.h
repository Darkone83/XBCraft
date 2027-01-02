#ifndef _upgrade_h_
#define _upgrade_h_

/*---------------------------------------------------------------------------
    XbCraft - upgrade.h
    Turns a world from an older version into one of the newest generation.

      1. All files of the world are copied to the backup of the slot.
      2. Chunks that the player has changed move up by DEEP_BASE, if the world
         was a shallow one, and get new depths with caves and ore below them.
      3. The list of these chunks is kept in kept.dat, so that new land
         slopes to meet them.  See world_keep().
      4. The caller moves everything else that has a height, saves, and calls
         Slot_UpgradeDone().

    If the console is turned off before that, Slot_Init() puts the copies back
    at the next start, and the upgrade begins again.
---------------------------------------------------------------------------*/

/* Steps 1 to 3.  Returns 0, with the world as it was, if there is no room on
   the disk or a file cannot be read.  progress may be NULL.                */
int  Upgrade_Run(int seed, int survival, int from_generation,
    void (*progress)(int done, int total));

/* Tell world.cpp about the old chunks of this world                        */
void Upgrade_LoadKept(int seed);

#endif /* _upgrade_h_ */

#ifndef _grow_h_
#define _grow_h_

/*---------------------------------------------------------------------------
    XbCraft - grow.h
    Everything that grows or withers.

    Random columns near the player get a visit, each about every 100 seconds.
      crops      grow one stage, more often with water within 4 blocks
                 or in the rain
      saplings   become trees, if there is room above
      dirt       turns to grass next to grass, and back when it is covered
      grass      grows tufts and flowers again where the player has been
    Crops and saplings need light: the sky, or a torch close by.

    Leaves wither when the last trunk near them is gone.  They drop saplings,
    apples, and sticks.
---------------------------------------------------------------------------*/

#define GROW_LIGHT  9           /* light that plants need, 0 to 15          */

/* Chances are 1 in n, for each block of leaves */
#define LEAF_SAPLING  14
#define LEAF_APPLE    20
#define LEAF_STICK    24

void Grow_Clear(void);
void Grow_TrunkCut(int x, int y, int z);        /* a WOOD block was removed */
void Grow_Update(float dt, float px, float py, float pz);

/* Turns a sapling into a tree.  Returns 0 if there is no room.             */
int  Grow_Tree(int x, int y, int z);

#endif /* _grow_h_ */

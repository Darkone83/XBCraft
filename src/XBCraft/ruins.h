#ifndef _ruins_h_
#define _ruins_h_

/*---------------------------------------------------------------------------
    XbCraft - ruins.h
    Underground ruins.  About one chunk in eight has one.  Everything follows
    from the seed of the world, so nothing has to be stored.

      mineshaft   two long crossing tunnels with timber supports and ore
      shrine      a small lit room around a block of luminite
      sanctuary   a large dark hall, partly collapsed, with two chests

    Some other chunks without a lake have an entrance: a slope that leads from
    the surface into the deep.
---------------------------------------------------------------------------*/

#include "survival.h"

#define RUIN_NONE       0
#define RUIN_MINESHAFT  1
#define RUIN_SHRINE     2
#define RUIN_SANCTUARY  3
#define RUIN_ENTRANCE   4
/* From WORLD_GEN_LANDS on, on the surface:                                 */
#define RUIN_TOWER      5
#define RUIN_CAMP       6
#define RUIN_TEMPLE     7       /* desert: a pyramid with a hall below      */
#define RUIN_VILLAGE    8       /* marsh: huts in the water                 */

/* Choose the ruin of chunk (p,q).  Call before Ruin_Block().               */
void Ruin_Plan(int p, int q, unsigned int seed);

/* The block at local position (dx, y, dz).  w is what would be there
   without the ruin, and EMPTY means air.                                   */
int  Ruin_Block(int dx, int y, int dz, int w);

/* The part of a ruin that stands in the open.  Ruin_SurfaceRows() returns 0
   if the planned chunk has none.  Ruin_Surface() returns a block, EMPTY to
   clear the cell, or -1 to leave it alone.  ground is the first row of air. */
int  Ruin_SurfaceRows(int* y0, int* y1);
int  Ruin_Covers(int dx, int dz);
int  Ruin_Surface(int dx, int y, int dz, int ground);

/* The nearest ruin, other than an entrance, that is at least near_by blocks
   away.  Returns its RUIN_* type, or 0.                                    */
int  Ruin_Nearest(int x, int z, unsigned int seed, int near_by, int* rx, int* rz);

int  Ruin_Type(void);           /* of the last plan                         */
int  Ruin_Floor(void);

/* What a chest in a ruin holds the first time that someone opens it        */
void Ruin_Loot(int x, int y, int z, int seed, ItemStack* slots, int count);

#endif /* _ruins_h_ */

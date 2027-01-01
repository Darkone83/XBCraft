#ifndef _world_h_
#define _world_h_

/*---------------------------------------------------------------------------
    XbCraft - world.h
    Procedural terrain generation.

    create_world_columns() generates local columns [dx0, dx1) of chunk (p,q)
    and calls func(x, y, z, w, arg) for each block.  Generating a few columns
    per call lets the streamer spread one chunk over several frames.
    Call the ranges in ascending order, because later columns overwrite
    earlier ones.  Only blocks inside the chunk are emitted.
---------------------------------------------------------------------------*/

typedef void (*world_func)(int, int, int, int, void*);

/* Seeds terrain noise and ore placement.                                   */
void world_seed(int seed_value);

/* survival != 0 adds dirt, stone, and ore layers under the surface.  The
   shape of the terrain is the same in both modes.

   generation: high ground is the same in all of them, so a world can move to
   a later one and keep the chunks that the player has changed.             */
#define WORLD_GEN_FIRST  1      /* as in the original Craft                 */
#define WORLD_GEN_LAKES  2      /* lakes, and snow in cold regions          */
#define WORLD_GEN_LATEST WORLD_GEN_LAKES

#define SHORE_Y          12     /* beaches end at this height               */
#define WATER_TOP        10     /* highest block row with water             */
void world_generation(int generation);

/* 1 if snow covers this column and falls on it                             */
int  world_is_cold(int x, int z);

void create_world_columns(int p, int q, int dx0, int dx1, int survival,
    world_func func, void* arg);

#endif /* _world_h_ */

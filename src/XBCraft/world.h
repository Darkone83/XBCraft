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
#define WORLD_GEN_CAVES  3      /* caves, ruins, and luminite (survival)    */
#define WORLD_GEN_DEEP   4      /* the same, with the ground 24 blocks up   */
#define WORLD_GEN_LIFE   5      /* caves, with more trees and plants        */
#define WORLD_GEN_DEEP_LIFE 6   /* the same, deep                          */
#define WORLD_GEN_TUNNELS 7     /* the same, with tunnels between the caves */
#define WORLD_GEN_LANDS  8      /* deep, with deserts, marshes, highlands, and
                                   ruins on the surface                    */
#define WORLD_GEN_LATEST WORLD_GEN_LANDS            /* for new worlds      */
/* 1 if the ground of this generation is DEEP_BASE lower than in later ones  */
#define WORLD_GEN_SHALLOW(g) ((g) < WORLD_GEN_DEEP || (g) == WORLD_GEN_LIFE)

#define DEEP_BASE        24

/* Above world_base(): */
#define SHORE_Y          12     /* beaches end at this height               */
#define WATER_TOP        10     /* highest block row with water             */
int  world_has_life(void);      /* generations from v1.10                   */
int  world_has_lands(void);     /* from v1.12                               */
unsigned int world_ruin_seed(void);         /* for Ruin_Nearest()           */
int  world_base(void);          /* 0, or DEEP_BASE for deep worlds          */
void world_generation(int generation);

/* Kinds of land */
#define BIOME_PLAINS   0
#define BIOME_COLD     1
#define BIOME_DESERT   2
#define BIOME_MARSH    3
#define BIOME_HIGHLAND 4
int  world_biome(int x, int z);

/* Chunks that are older than this generation.  The land slopes down to the
   height that it had there, so that no cliffs form around them.  The list is
   copied.                                                                  */
#define KEEP_MAX 4096
void world_keep(const short* pq, int count);

/* 1 while chunks of the first generation stand DEEP_BASE higher: v1.1 edits
   in a world that has been upgraded                                        */
void world_raise_first(int on);

/* 1 if snow covers this column and falls on it                             */
int  world_is_cold(int x, int z);

/* The block of a tree at an offset from the foot of its trunk, or EMPTY.  kind
   is WOOD, PINE_WOOD, or BIRCH_WOOD.                                       */
#define TREE_ROWS 10
int  world_tree(int kind, int ox, int oy, int oz);

/* A random place on dry ground, in any kind of land, for a new game.  roll
   is any number.                                                           */
#define START_REACH 2000        /* blocks from the middle, each way         */
void world_start(unsigned int roll, int* x, int* z);

/* Height of the ground here when the world was made                          */
int  world_ground(int x, int z);

void create_world_columns(int p, int q, int dx0, int dx1, int survival,
    world_func func, void* arg);

#endif /* _world_h_ */

#ifndef _grid_h_
#define _grid_h_

/*---------------------------------------------------------------------------
    XbCraft - grid.h
    Dense block storage for one chunk.  Replaces the hash map in map.h.

    Layout is data[y][x][z], one byte per block, and rows are added in
    steps of GRID_ROW_STEP as the chunk gets taller.  A typical chunk is
    80 rows * 1024 bytes = 80 KB.  The hash map needed 256 KB for the same
    chunk, because it runs at most half full.

    All coordinates are world coordinates.
---------------------------------------------------------------------------*/

#include "config.h"

#define GRID_LAYER      (CHUNK_SIZE * CHUNK_SIZE)
#define GRID_ROW_STEP   16
#define GRID_START_ROWS 80      /* covers terrain, trees, and clouds        */

typedef struct {
    int            ox, oz;      /* world position of local (0,0)            */
    int            rows;        /* allocated rows                           */
    int            top;         /* one past the highest row ever written    */
    int            solid;       /* the same, not counting clouds            */
    unsigned char* data;
} BlockGrid;

/* Buffers of the standard size are recycled, because chunks are packed and
   unpacked all the time.  Main thread only.                                */
#define GRID_RECYCLE    12

int  grid_alloc(BlockGrid* g, int ox, int oz);     /* 1 on success          */
int  grid_live(void);           /* grids allocated now                      */
void grid_free(BlockGrid* g);
void grid_clear(BlockGrid* g);
int  grid_get(const BlockGrid* g, int x, int y, int z);
int  grid_set(BlockGrid* g, int x, int y, int z, int w); /* 1 if stored     */

#endif /* _grid_h_ */

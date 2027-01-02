#ifndef _grid_h_
#define _grid_h_

/*---------------------------------------------------------------------------
    XbCraft - grid.h
    Dense block storage for one chunk.  Replaces the hash map in map.h.

    Layout is data[y][x][z], one byte per block, and rows are added in
    steps of GRID_ROW_STEP as the chunk gets taller.  A typical chunk is
    80 rows * 1024 bytes = 80 KB.  The hash map needed 256 KB for the same
    chunk, because it runs at most half full.

    Ids from BLOCK_WIDE on do not fit in a byte.  No block has a number from
    WIDE_CODE to WIDE_CODE + WIDE_SLOTS - 1, because those are items.  In the
    bytes, they stand for an entry in the table of the chunk, which holds up
    to WIDE_SLOTS different ids.  grid_get() and grid_set() do this by
    themselves.  Only code that reads the bytes has to know.

    All coordinates are world coordinates.
---------------------------------------------------------------------------*/

#include "config.h"

#define GRID_LAYER      (CHUNK_SIZE * CHUNK_SIZE)
#define GRID_ROW_STEP   16
#define GRID_START_ROWS 80      /* covers terrain, trees, and clouds        */

#define WIDE_CODE       64
#define WIDE_SLOTS      64
#define IS_WIDE_CODE(b) (((b) & 0xC0) == WIDE_CODE)

typedef struct {
    int            ox, oz;      /* world position of local (0,0)            */
    int            rows;        /* allocated rows                           */
    int            top;         /* one past the highest row ever written    */
    int            solid;       /* the same, not counting clouds            */
    unsigned char* data;
    int            wides;       /* entries used in wide[]                   */
    unsigned short wide[64];    /* WIDE_SLOTS                               */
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

/* Byte for a block in this grid, or 0 if the table is full.  It adds the id
   to the table if needed.                                                  */
int  grid_code(BlockGrid* g, int w);

#endif /* _grid_h_ */

/*---------------------------------------------------------------------------
    XbCraft - grid.cpp
    Dense block storage for one chunk.  See grid.h.
---------------------------------------------------------------------------*/

#include <stdlib.h>
#include <string.h>
#include "grid.h"
#include "item.h"

static unsigned char* s_spare[GRID_RECYCLE];
static int            s_nspare = 0;
static int            s_live = 0;

int grid_live(void) { return s_live; }

int grid_alloc(BlockGrid* g, int ox, int oz)
{
    g->ox = ox;
    g->oz = oz;
    g->top = 0;
    g->solid = 0;
    g->rows = GRID_START_ROWS;
    if (s_nspare > 0)
    {
        g->data = s_spare[--s_nspare];
        memset(g->data, 0, GRID_START_ROWS * GRID_LAYER);
    }
    else
    {
        g->data = (unsigned char*)calloc(GRID_START_ROWS, GRID_LAYER);
    }
    if (!g->data) { g->rows = 0; return 0; }
    s_live++;
    return 1;
}

void grid_free(BlockGrid* g)
{
    if (g->data)
    {
        if (g->rows == GRID_START_ROWS && s_nspare < GRID_RECYCLE)
            s_spare[s_nspare++] = g->data;
        else
            free(g->data);
        s_live--;
    }
    g->data = NULL;
    g->rows = 0;
    g->top = 0;
    g->solid = 0;
}

void grid_clear(BlockGrid* g)
{
    if (g->data) memset(g->data, 0, (size_t)(g->rows * GRID_LAYER));
    g->top = 0;
    g->solid = 0;
}

int grid_get(const BlockGrid* g, int x, int y, int z)
{
    x -= g->ox;
    z -= g->oz;
    if ((unsigned int)x >= CHUNK_SIZE || (unsigned int)z >= CHUNK_SIZE) return 0;
    if (y < 0 || y >= g->top) return 0;
    return g->data[y * GRID_LAYER + x * CHUNK_SIZE + z];
}

int grid_set(BlockGrid* g, int x, int y, int z, int w)
{
    x -= g->ox;
    z -= g->oz;
    if ((unsigned int)x >= CHUNK_SIZE || (unsigned int)z >= CHUNK_SIZE) return 0;
    if (y < WORLD_Y_MIN || y >= WORLD_Y_MAX) return 0;

    if (y >= g->rows)
    {
        int            rows;
        unsigned char* p;
        if (w == 0) return 1;           /* already air                      */
        rows = (y / GRID_ROW_STEP + 1) * GRID_ROW_STEP;
        p = (unsigned char*)realloc(g->data, (size_t)(rows * GRID_LAYER));
        if (!p) return 0;
        memset(p + g->rows * GRID_LAYER, 0,
            (size_t)((rows - g->rows) * GRID_LAYER));
        g->data = p;
        g->rows = rows;
    }
    g->data[y * GRID_LAYER + x * CHUNK_SIZE + z] = (unsigned char)w;
    if (w && y >= g->top) g->top = y + 1;
    if (w && w != CLOUD && y >= g->solid) g->solid = y + 1;
    return 1;
}

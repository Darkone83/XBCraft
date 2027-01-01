/*---------------------------------------------------------------------------
    XbCraft - water.cpp
    See water.h.  Cells that may have to change wait in a queue.  Each step
    looks at the cells that were queued before it, so flow spreads one block
    per step.
---------------------------------------------------------------------------*/

#include "chunks.h"
#include "item.h"
#include "water.h"

#define STEP_SECONDS  0.25f
#define QUEUE_SIZE    1024          /* power of 2                           */
#define PER_STEP      96
#define REACH         (WATER_LAST - WATER)

typedef struct { int x, y, z; } Cell;

static Cell     s_cell[QUEUE_SIZE];
static unsigned s_head = 0, s_tail = 0;
static float    s_wait = 0.0f;

static const int s_side[4][2] = { { -1, 0 }, { 1, 0 }, { 0, -1 }, { 0, 1 } };

void Water_Clear(void) { s_head = s_tail = 0; }

static void Push(int x, int y, int z)
{
    unsigned i;
    Cell* c;
    if (s_tail - s_head >= QUEUE_SIZE) return;
    /* A recent duplicate is common, and cheap to skip                      */
    for (i = s_tail; i != s_head && s_tail - i < 16; )
    {
        c = &s_cell[--i & (QUEUE_SIZE - 1)];
        if (c->x == x && c->y == y && c->z == z) return;
    }
    c = &s_cell[s_tail++ & (QUEUE_SIZE - 1)];
    c->x = x; c->y = y; c->z = z;
}

void Water_Changed(int x, int y, int z)
{
    int i;
    Push(x, y, z);
    Push(x, y - 1, z);
    for (i = 0; i < 4; i++) Push(x + s_side[i][0], y, z + s_side[i][1]);
}

/* What an empty or flowing cell should hold */
static int Wanted(int x, int y, int z)
{
    int i, w, best = REACH + 1, still = 0;

    if (is_water(Chunks_GetBlock(x, y + 1, z))) return WATER_FLOW;
    for (i = 0; i < 4; i++)
    {
        int nx = x + s_side[i][0], nz = z + s_side[i][1], below;
        w = Chunks_GetBlock(nx, y, nz);
        if (!is_water(w)) continue;
        /* Water that can fall does not spread                              */
        below = Chunks_GetBlock(nx, y - 1, nz);
        if (w != WATER && (below == EMPTY || (is_water(below) && below != WATER)))
            continue;
        if (w == WATER) still++;
        if (w - WATER < best) best = w - WATER;
    }
    if (still >= 2)
    {
        w = Chunks_GetBlock(x, y - 1, z);
        if (w == WATER || is_obstacle(w)) return WATER;
    }
    return best < REACH ? WATER + best + 1 : EMPTY;
}

void Water_Update(float dt)
{
    unsigned end;
    int      n;

    s_wait -= dt;
    if (s_wait > 0.0f || s_head == s_tail) return;
    s_wait = STEP_SECONDS;
    end = s_tail;
    for (n = 0; n < PER_STEP && s_head != end; n++)
    {
        Cell c = s_cell[s_head++ & (QUEUE_SIZE - 1)];
        int  w, want;
        if (c.y < 1 || !Chunks_IsLoaded(c.x, c.z)) continue;
        w = Chunks_GetBlock(c.x, c.y, c.z);
        if (w != EMPTY && (!is_water(w) || w == WATER)) continue;
        want = Wanted(c.x, c.y, c.z);
        if (want == w) continue;
        if (Chunks_SetBlockLater(c.x, c.y, c.z, want)) Water_Changed(c.x, c.y, c.z);
    }
}

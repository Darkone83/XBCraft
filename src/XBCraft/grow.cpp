/*---------------------------------------------------------------------------
    XbCraft - grow.cpp
    See grow.h.
---------------------------------------------------------------------------*/

#include <xtl.h>
#include <math.h>
#include <string.h>
#include "chunks.h"
#include "drops.h"
#include "game.h"
#include "grow.h"
#include "item.h"
#include "util.h"
#include "world.h"
#include "weather.h"

#define RANGE            64         /* blocks around the player             */
#define VISITS_PER_SEC   160.0f
#define TUFT_SECONDS     2.0f       /* at most one new tuft this often      */
#define DECAY_DELAY      2.5f
#define DECAY_STEP       0.35f
#define DECAY_PER_STEP   10
#define TRUNK_REACH      4          /* leaves live this close to a trunk    */
#define MAX_TRUNKS       128
#define MAX_LEAVES       400
#define MAX_CUTS         4

typedef struct { int x, y, z; } Spot;
typedef struct { Spot at; float wait; } Cut;

#define BAMBOO_MAX  6       /* blocks high                                 */

static float s_visits = 0.0f;
static float s_tuft_wait = 0.0f;
static Cut   s_cut[MAX_CUTS];
static Spot  s_trunk[MAX_TRUNKS];
static Spot  s_leaf[MAX_LEAVES];
static int   s_leaves = 0;          /* waiting to fall                      */
static float s_leaf_wait = 0.0f;

static unsigned int s_rand = 777;
static int Rnd(int n)
{
    s_rand = s_rand * 1103515245u + 12345u;
    return (int)((s_rand >> 16) & 0x7FFF) % n;
}

void Grow_Clear(void)
{
    memset(s_cut, 0, sizeof(s_cut));
    s_leaves = 0;
    s_visits = 0.0f;
    s_rand = GetTickCount() | 1;
}

/* =========================================================================
   Trees
========================================================================= */

int Grow_Tree(int x, int y, int z)
{
    int ox, oy, oz, w, b, from = Chunks_GetBlock(x, y, z);
    int kind = from == PINE_SAPLING ? PINE_WOOD : from == BIRCH_SAPLING ? BIRCH_WOOD : WOOD;

    for (oy = 1; oy < TREE_ROWS; oy++)
        for (ox = -1; ox <= 1; ox++)
            for (oz = -1; oz <= 1; oz++)
            {
                if (world_tree(kind, ox, oy, oz) == EMPTY) continue;
                w = Chunks_GetBlock(x + ox, y + oy, z + oz);
                if (w != EMPTY && (!is_leaves(w) || (!ox && !oz))) return 0;
            }
    if (!Chunks_IsLoaded(x - 3, z - 3) || !Chunks_IsLoaded(x + 3, z + 3) ||
        !Chunks_IsLoaded(x - 3, z + 3) || !Chunks_IsLoaded(x + 3, z - 3)) return 0;

    for (oy = 0; oy < TREE_ROWS; oy++)
        for (ox = -3; ox <= 3; ox++)
            for (oz = -3; oz <= 3; oz++)
            {
                b = world_tree(kind, ox, oy, oz);
                if (b == EMPTY) continue;
                if ((ox || oz) && Chunks_GetBlock(x + ox, y + oy, z + oz) != EMPTY) continue;
                Chunks_SetBlockLater(x + ox, y + oy, z + oz, b);
            }
    return 1;
}

void Grow_TrunkCut(int x, int y, int z)
{
    int i, slot = 0;
    /* More cuts on the same tree restart its wait                          */
    for (i = 0; i < MAX_CUTS; i++)
    {
        Cut* c = &s_cut[i];
        if (c->wait > 0.0f && ABS(c->at.x - x) <= 2 && ABS(c->at.z - z) <= 2) break;
    }
    if (i < MAX_CUTS) slot = i;
    else
        for (i = 1; i < MAX_CUTS; i++)
            if (s_cut[i].wait < s_cut[slot].wait) slot = i;
    s_cut[slot].at.x = x;
    s_cut[slot].at.y = y;
    s_cut[slot].at.z = z;
    s_cut[slot].wait = DECAY_DELAY;
}

/* List the leaves around a cut that have no trunk left */
static void FindLoose(const Spot* at)
{
    int x, y, z, i, w, n = 0;
    int reach = TRUNK_REACH * 2;

    for (y = at->y - 12; y <= at->y + 13; y++)
        for (x = at->x - reach; x <= at->x + reach; x++)
            for (z = at->z - reach; z <= at->z + reach; z++)
                if (n < MAX_TRUNKS && is_log(Chunks_GetBlock(x, y, z)))
                {
                    s_trunk[n].x = x; s_trunk[n].y = y; s_trunk[n].z = z;
                    n++;
                }
    for (y = at->y - 8; y <= at->y + 9; y++)
        for (x = at->x - TRUNK_REACH; x <= at->x + TRUNK_REACH; x++)
            for (z = at->z - TRUNK_REACH; z <= at->z + TRUNK_REACH; z++)
            {
                if (s_leaves >= MAX_LEAVES) return;
                w = Chunks_GetBlock(x, y, z);
                if (!is_leaves(w) || w == LEAVES_PLACED) continue;
                for (i = 0; i < n; i++)
                    if (ABS(s_trunk[i].x - x) <= TRUNK_REACH &&
                        ABS(s_trunk[i].y - y) <= TRUNK_REACH &&
                        ABS(s_trunk[i].z - z) <= TRUNK_REACH) break;
                if (i < n) continue;
                s_leaf[s_leaves].x = x; s_leaf[s_leaves].y = y; s_leaf[s_leaves].z = z;
                s_leaves++;
            }
}

static void DropLeaf(const Spot* p)
{
    int id = 0;
    int w = Chunks_GetBlock(p->x, p->y, p->z);
    if (!is_leaves(w) || w == LEAVES_PLACED) return;
    Chunks_SetBlockLater(p->x, p->y, p->z, EMPTY);
    if (g_game_mode != MODE_SURVIVAL) return;
    if (Rnd(LEAF_SAPLING) == 0)
        id = w == PINE_LEAVES ? ITEM_PINE_SAPLING :
            w == BIRCH_LEAVES ? ITEM_BIRCH_SAPLING : ITEM_SAPLING;
    else if (w == LEAVES && Rnd(LEAF_APPLE) == 0) id = ITEM_APPLE;
    else if (Rnd(LEAF_STICK) == 0) id = ITEM_STICK;
    if (id) Drop_Add(id, 1, (float)p->x, (float)p->y, (float)p->z);
}

static void UpdateLeaves(float dt)
{
    int i, k;
    for (i = 0; i < MAX_CUTS; i++)
    {
        if (s_cut[i].wait <= 0.0f) continue;
        s_cut[i].wait -= dt;
        if (s_cut[i].wait <= 0.0f) { FindLoose(&s_cut[i].at); break; }
    }
    if (!s_leaves) return;
    s_leaf_wait -= dt;
    if (s_leaf_wait > 0.0f) return;
    s_leaf_wait = DECAY_STEP;
    for (i = 0; i < DECAY_PER_STEP && s_leaves; i++)
    {
        k = Rnd(s_leaves);
        DropLeaf(&s_leaf[k]);
        s_leaf[k] = s_leaf[--s_leaves];
    }
}

/* =========================================================================
   Columns
========================================================================= */

static int LightAt(int x, int y, int z)
{
    int sun, torch;
    Chunks_Light(x, y, z, &sun, &torch);
    return sun > torch ? sun : torch;
}

static int NearWater(int x, int y, int z)
{
    int dx, dy, dz;
    for (dy = -1; dy <= 0; dy++)
        for (dx = -4; dx <= 4; dx++)
            for (dz = -4; dz <= 4; dz++)
                if (is_water(Chunks_GetBlock(x + dx, y + dy, z + dz))) return 1;
    return 0;
}

/* Crops with water close by, or out in the rain, grow faster */
static int Watered(int x, int y, int z)
{
    return NearWater(x, y - 1, z) ||
        (Weather_RainsAt(x, z) && Chunks_HighestBlock(x, z) < y);
}

static int GrassBeside(int x, int y, int z)
{
    int dx, dy, dz;
    for (dy = -1; dy <= 1; dy++)
        for (dx = -1; dx <= 1; dx++)
            for (dz = -1; dz <= 1; dz++)
                if (Chunks_GetBlock(x + dx, y + dy, z + dz) == GRASS) return 1;
    return 0;
}

/* New tufts and flowers, until the ground around is about as full as the
   world generator leaves it                                                */
static void Tuft(int x, int y, int z)
{
    int dx, dy, dz, n = 0, w = TALL_GRASS;
    for (dy = -1; dy <= 1; dy++)
        for (dx = -2; dx <= 2; dx++)
            for (dz = -2; dz <= 2; dz++)
                if (is_plant(Chunks_GetBlock(x + dx, y + dy, z + dz))) n++;
    if (n >= 4) return;
    if (Rnd(5) == 0) w = Rnd(4) ? YELLOW_FLOWER + Rnd(6) : TULIPS + Rnd(2);
    Chunks_SetBlockLater(x, y, z, w);
    s_tuft_wait = TUFT_SECONDS;
}

static void Visit(int x, int z, int top, int px, int py, int pz)
{
    int y, w, above;

    for (y = top; y > 0; y--)
    {
        w = Chunks_GetBlock(x, y, z);
        if (w == EMPTY) continue;
        if (is_crop(w))
        {
            int chance = Chunks_GetBlock(x, y - 1, z) == COMPOST ? 65 : 35;
            if (w != crop_ripe(w) && LightAt(x, y, z) >= GROW_LIGHT &&
                (Rnd(100) < (Watered(x, y, z) ? chance + 50 : chance)))
                Chunks_SetBlockLater(x, y, z, w + 1);
        }
        else if (w == BERRY_BARE)
        {
            if (LightAt(x, y, z) >= GROW_LIGHT && Rnd(100) < BERRY_CHANCE)
                Chunks_SetBlockLater(x, y, z, BERRY_BUSH);
        }
        else if (w == BAMBOO)
        {
            int n = 0;
            while (Chunks_GetBlock(x, y + n, z) == BAMBOO) n++;
            if (n < BAMBOO_MAX && Chunks_GetBlock(x, y + n, z) == EMPTY &&
                LightAt(x, y + n, z) >= GROW_LIGHT && Rnd(100) < 25)
                Chunks_SetBlockLater(x, y + n, z, BAMBOO);
            return;
        }
        else if (is_sapling(w))
        {
            /* Not on top of the player */
            if (LightAt(x, y, z) >= GROW_LIGHT && Rnd(100) < 35 &&
                (ABS(px - x) > 4 || ABS(pz - z) > 4 || ABS(py - y) > 8))
                Grow_Tree(x, y, z);
        }
        else if (w == DIRT || w == GRASS)
        {
            above = Chunks_GetBlock(x, y + 1, z);
            if (is_obstacle(above) && !is_transparent(above))
            {
                /* Creative ground is grass all the way down */
                if (w == GRASS && g_game_mode == MODE_SURVIVAL && Chunks_IsEdited(x, z))
                    Chunks_SetBlockLater(x, y, z, DIRT);
            }
            else if (is_water(above)) {}
            else if (w == DIRT)
            {
                if (LightAt(x, y + 1, z) >= GROW_LIGHT && Rnd(2) && GrassBeside(x, y, z))
                    Chunks_SetBlockLater(x, y, z, GRASS);
            }
            else if (above == EMPTY && s_tuft_wait <= 0.0f && Chunks_IsEdited(x, z) &&
                LightAt(x, y + 1, z) >= GROW_LIGHT && Rnd(12) == 0)
                Tuft(x, y + 1, z);
        }
        else if (w == COMPOST)
        {
            /* Rich soil: a crop on it gets a second chance to grow         */
            above = Chunks_GetBlock(x, y + 1, z);
            if (is_crop(above) && above != crop_ripe(above) &&
                LightAt(x, y + 1, z) >= GROW_LIGHT && Rnd(100) < 50)
                Chunks_SetBlockLater(x, y + 1, z, above + 1);
        }
        else if (is_obstacle(w) && !is_transparent(w) && y < top - 24) return;
    }
}

void Grow_Around(float px, float py, float pz)
{
    int cx = FastRound(px), cy = FastRound(py), cz = FastRound(pz), i;
    for (i = 0; i < 4; i++)
    {
        int x = cx + Rnd(11) - 5, z = cz + Rnd(11) - 5;
        if (!Chunks_IsLoaded(x, z)) continue;
        s_tuft_wait = 0.0f;
        Visit(x, z, Chunks_HighestBlock(x, z) + 1, cx, cy, cz);
    }
}

void Grow_Update(float dt, float px, float py, float pz)
{
    int cx = FastRound(px), cy = FastRound(py), cz = FastRound(pz);

    UpdateLeaves(dt);
    s_tuft_wait -= dt;
    s_visits += dt * VISITS_PER_SEC;
    while (s_visits >= 1.0f)
    {
        int x = cx + Rnd(RANGE * 2 + 1) - RANGE, z = cz + Rnd(RANGE * 2 + 1) - RANGE;
        s_visits -= 1.0f;
        if (!Chunks_IsLoaded(x, z)) continue;
        Visit(x, z, Chunks_HighestBlock(x, z) + 1, cx, cy, cz);
    }
}

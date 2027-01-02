/*---------------------------------------------------------------------------
    XbCraft - ruins.cpp
    See ruins.h.
---------------------------------------------------------------------------*/

#include <string.h>
#include "config.h"
#include "item.h"
#include "ruins.h"
#include "util.h"
#include "world.h"

#define MID   16                    /* centre of the chunk                  */
#define ROOM_ABOVE 7                /* rows that a ruin needs over its floor */

static int          s_type = RUIN_NONE, s_floor = 0;
static int          s_p, s_q, s_planned = 0, s_plan_base;
static unsigned int s_seed = 0;
static int          s_plan_gen = 0;

/* Entrances */
#define SLOPE_FROM  4               /* dx of the mouth                      */
#define SLOPE_TO    27
static int          s_mouth, s_slope_z;

static unsigned int Hash(int a, int b, int c, unsigned int seed)
{
    unsigned int h = seed;
    h ^= (unsigned int)a * 73856093u;
    h ^= (unsigned int)b * 19349663u;
    h ^= (unsigned int)c * 83492791u;
    h ^= h >> 15; h *= 2246822519u;
    h ^= h >> 13; h *= 3266489917u;
    return h ^ (h >> 16);
}

int Ruin_Type(void) { return s_type; }
int Ruin_Floor(void) { return s_floor; }

static int LowestGround(int p, int q)
{
    int x, z, lowest = 1000;
    for (x = 1; x < CHUNK_SIZE; x += 6)
        for (z = 1; z < CHUNK_SIZE; z += 6)
        {
            int g = world_ground(p * CHUNK_SIZE + x, q * CHUNK_SIZE + z);
            if (g < lowest) lowest = g;
        }
    return lowest;
}

/* A place for a ruin on the surface needs fairly level ground              */
static void PlanSurface(int p, int q, unsigned int h)
{
    int mx = p * CHUNK_SIZE + MID, mz = q * CHUNK_SIZE + MID;
    int biome = world_biome(mx, mz), lo = 1000, hi = 0, x, z, g;
    int shore = world_base() + SHORE_Y;

    for (x = -10; x <= 10; x += 5)
        for (z = -10; z <= 10; z += 5)
        {
            g = world_ground(mx + x, mz + z);
            if (g < lo) lo = g;
            if (g > hi) hi = g;
        }
    g = world_ground(mx, mz);
    if (biome == BIOME_MARSH)
    {
        s_floor = world_base() + WATER_TOP + 1;
        s_type = RUIN_VILLAGE;
    }
    else if (lo <= shore) return;
    else if (biome == BIOME_DESERT)
    {
        if (hi - lo > 7) return;
        s_floor = g;
        s_type = RUIN_TEMPLE;
    }
    else if ((h & 1u) || biome == BIOME_HIGHLAND)
    {
        if (hi - lo > 15) return;
        s_floor = g;
        s_type = RUIN_TOWER;
    }
    else
    {
        if (hi - lo > 8) return;
        s_floor = g;
        s_type = RUIN_CAMP;
    }
}

static void PlanEntrance(int p, int q, unsigned int h)
{
    /* Never next to a lake, so that no water can run in                    */
    if (LowestGround(p, q) < world_base() + SHORE_Y + 1) return;
    s_slope_z = 10 + (int)(h % 12u);
    s_mouth = world_ground(p * CHUNK_SIZE + SLOPE_FROM, q * CHUNK_SIZE + s_slope_z);
    s_type = RUIN_ENTRANCE;
}

/* One step down for each block along X, and a passage across at the end     */
static int Entrance(int dx, int y, int dz, int w)
{
    int down = dx < SLOPE_FROM ? 0 : dx - SLOPE_FROM;
    int floor_y = s_mouth - 2 - down, az = ABS(dz - s_slope_z);
    int last = s_mouth - 2 - (SLOPE_TO - SLOPE_FROM);
    if (last < 3) last = 3;
    if (floor_y < last) floor_y = last;
    if (dx < SLOPE_FROM - 1 || dx > SLOPE_TO) return w;
    if (dx >= SLOPE_TO - 2 && dz > 0 && dz < CHUNK_SIZE - 1 && y > last && y <= last + 3) return EMPTY;
    if (az > 1 || y <= floor_y || y > floor_y + 4) return w;
    return EMPTY;
}

void Ruin_Plan(int p, int q, unsigned int seed)
{
    unsigned int h;
    int i, k, base = world_base();

    if (s_planned && s_p == p && s_q == q && s_seed == seed && s_plan_base == base &&
        s_plan_gen == world_has_lands()) return;
    s_p = p; s_q = q; s_seed = seed; s_plan_base = base; s_planned = 1;
    s_plan_gen = world_has_lands();
    s_type = RUIN_NONE;
    h = Hash(p, q, 77, seed);
    i = (int)(h % 24u);
    h >>= 8;
    if (i >= 3 && i < 20) { PlanEntrance(p, q, h); return; }
    if (i >= 3)
    {
        if (i < 23 && world_has_lands()) PlanSurface(p, q, h);
        return;
    }
    i = (int)(h % 100u);
    k = i < 45 ? RUIN_MINESHAFT : i < 80 ? RUIN_SHRINE : RUIN_SANCTUARY;
    h >>= 8;
    if (base) s_floor = 4 + (int)(h % 9u);
    else
    {
        /* Only hills are thick enough in worlds without the extra depth    */
        s_floor = 3;
        if (LowestGround(p, q) < s_floor + ROOM_ABOVE + 6) return;
    }
    s_type = k;
}

static int Mineshaft(int x, int y, int z, int w, unsigned int h)
{
    int ax = ABS(x), az = ABS(z), along, across;
    if (ax > 14 || az > 14 || y < 0 || y > 4) return w;
    if (ax > 2 && az > 2) return w;
    /* along = distance from the crossing, across = from the middle         */
    if (ax >= az) { along = ax; across = az; } else { along = az; across = ax; }
    if (across > 1 || y == 4)
    {
        /* The miners left some ore in the walls                            */
        if (y > 0 && across <= 2 && w == STONE && h % 100u < 9u)
            return h & 256u ? IRON_ORE : COAL_ORE;
        return w;
    }
    if (y == 0) return h % 100u < 65u ? PLANK : w == EMPTY ? COBBLE : w;
    if (x == 0 && z == 0 && y == 3) return LANTERN_HANGING;
    if (x == 13 && z == 1 && y == 1) return CHEST_LOOT;
    if (along % 5 == 3)
    {
        if (y == 3) return PLANK;
        if (across == 1) return FENCE;
    }
    if (y == 1 && h % 100u < 3u) return COBBLE;
    if (world_has_lands())
    {
        if (y == 1 && h % 100u < 6u) return BONES;
        /* Webs under the ceiling, on the wall beside the passage           */
        if (y == 3 && across == 1 && along > 2 && h % 100u < 9u)
            return COBWEB + (ax >= az ? (z < 0 ? 2 : 3) : (x < 0 ? 0 : 1));
    }
    return EMPTY;
}

/* A straight passage from a room to the edge of the chunk */
static int Passage(int ax, int az, int y, int from)
{
    return az == 0 && ax > from && ax <= 15 && (y == 1 || y == 2);
}

static int Shrine(int x, int y, int z, int w, unsigned int h)
{
    int ax = ABS(x), az = ABS(z), far_ = ax > az ? ax : az;
    if (y < 0 || y > 6) return w;
    if (Passage(ax, az, y, 4) || Passage(az, ax, y, 4)) return EMPTY;
    if (far_ > 5) return w;
    if (y == 0) return (x + z) & 1 ? DARK_STONE : CEMENT;
    if (far_ == 5 || y == 6) return h % 4u ? DARK_STONE : COBBLE;
    if (ax == 3 && az == 3) return y == 3 ? LUMINITE_BRICK : LIGHT_STONE;
    if (far_ <= 1 && y == 1) return DARK_STONE;
    if (far_ == 0 && y <= 3) return LUMINITE_ORE;
    if (x == 4 && z == 2 && y == 1) return CHEST_LOOT;
    return EMPTY;
}

static int Sanctuary(int x, int y, int z, int w, unsigned int h)
{
    int ax = ABS(x), az = ABS(z), far_ = ax > az ? ax : az;
    if (y < 0 || y > 7) return w;
    if (Passage(ax, az, y, 7)) return EMPTY;
    if (far_ > 8) return w;
    if (y == 0 && x == 0 && z == -3 && world_has_lands()) return STATUE;
    if (y == 0) return h % 5u ? DARK_STONE : COBBLE;
    if (far_ == 8 || y == 7)
    {
        /* Part of the roof has come down                                   */
        if (y == 7 && h % 100u < 15u) return w;
        return h % 3u ? DARK_STONE : COBBLE;
    }
    if (ax == 5 && (az == 5 || az == 1))
        return (h >> 4) % 7u == 0 && y > 3 ? EMPTY : LIGHT_STONE;
    if (ABS(x) <= 1 && z >= -6 && z <= -5 && y <= 2) return h % 3u ? LUMINITE_ORE : DARK_STONE;
    if (ax == 6 && z == 6 && y == 1) return CHEST_LOOT;
    if (y == 1 && ax == 4 && az == 5 && world_has_lands()) return CANDLES;
    if (y == 1 && h % 100u < 12u) return COBBLE;
    if (y == 2 && h % 100u < 2u) return COBBLE;
    return EMPTY;
}

static int Aged(int w, unsigned int h)
{
    return w == COBBLE && world_has_life() && (h >> 12) % 5u < 2u ? MOSSY_COBBLE : w;
}

/* =========================================================================
   Ruins on the surface.  x and z from the middle of the chunk, and y from the
   first row above the ground there.
========================================================================= */

#define TOWER_TOP 12

static int Tower(int x, int y, int z, int ground, unsigned int h, unsigned int column)
{
    int ax = ABS(x), az = ABS(z), far_ = ax > az ? ax : az;
    if (far_ > 5) return -1;
    if (far_ == 5) return z == 5 && ax <= 1 && y >= 0 && y < 3 ? EMPTY : -1;
    if (y < 0) return y == -1 || y >= ground - s_floor ? COBBLE : -1;
    if (far_ == 4)
    {
        /* The top of the wall has crumbled, more in some places           */
        if (y > 8 + (int)(column % 4u)) return EMPTY;
        if (z == 4 && x == 0 && y < 3) return EMPTY;
        if ((x == 0 || z == 0) && (y == 5 || y == 10)) return EMPTY;
        return COBBLE;
    }
    /* Stairs along the north wall, up to a floor of planks                 */
    if (z == -3 && y < 7)
    {
        if (y == x + 3) return STAIRS + MATERIAL_COBBLE * 4 + 1;
        return y < x + 3 ? COBBLE : EMPTY;
    }
    if (y == 6) return z == -3 ? EMPTY : h % 12u ? PLANK : EMPTY;
    if (y == 7)
    {
        if (x == -2 && z == 2) return CHEST_LOOT;
        if (x == 2 && z == 2) return LANTERN;
    }
    if (y == 7 && x == 3 && z == 1) return POT;
    if (y == 4 && x == 3 && z == 0) return COBWEB + 1;
    if (y == 0 && x == -3 && z == 3) return HAY;
    if (y == 0 && x == 3 && z == 3) return h & 1u ? CHAIR : BOOKSHELF;
    return EMPTY;
}

static int Tent(int x, int y, int z)
{
    /* x is from the ridge, and z from the back                             */
    int ax = ABS(x);
    if (z < 0 || z > 4 || ax > 2 || y > 2) return -1;
    if (y == 2 - ax) return ax ? STAIRS + MATERIAL_THATCH * 4 + (x < 0 ? 1 : 0) : SLAB + MATERIAL_THATCH;
    if (y > 2 - ax) return EMPTY;
    if (z == 0) return PLANK;
    if (y == 0 && x == 0 && z == 1) return BEDROLL;
    return EMPTY;
}

static int Camp(int x, int y, int z, int ground)
{
    int b, far_ = ABS(x) > ABS(z) ? ABS(x) : ABS(z), edge;
    if (far_ > 9) return -1;
    /* A clearing, with slopes at its sides                                 */
    edge = far_ > 6 ? far_ - 6 : 0;
    if (y < 0)
        return y < ground - s_floor || y >= -edge ? -1 : y == -1 - edge ? GRASS : DIRT;
    if (y > 6) return -1;
    if (y < edge && y < ground - s_floor) return y == edge - 1 ? GRASS : -1;
    b = Tent(x + 6, y, z + 5);
    if (b < 0) b = Tent(x - 6, y, z + 5);
    if (b >= 0) return y == 0 && x == -5 && z == -3 ? CHEST_LOOT : b;
    if (y == 0)
    {
        if (x == 0 && z == 1) return CAMPFIRE_OUT;
        if (x == -2 && z == 1) return CHAIR + 0;
        if (x == 2 && z == 1) return CHAIR + 1;
        if (z == 4 && x >= -1 && x <= 1) return WOOD;
        if (x == 6 && z == 4) return HAY;
        if (x == 7 && z == 4) return WORKBENCH;
    }
    return EMPTY;
}

#define TEMPLE_R     11
#define TEMPLE_DEEP  8

static int Temple(int x, int y, int z, int ground, unsigned int h)
{
    int ax = ABS(x), az = ABS(z), far_ = ax > az ? ax : az, w = -1;
    int r = TEMPLE_R - y;

    /* The way in: a slope from the south side down to the hall             */
    if (ax <= 1 && z >= 3 && z <= TEMPLE_R + 1)
    {
        int step = z - (TEMPLE_R + 1);              /* 0 at the edge        */
        if (step < 1 - TEMPLE_DEEP) step = 1 - TEMPLE_DEEP;
        if (y > step && y <= step + 3) return EMPTY;
        if (y == step && step > 1 - TEMPLE_DEEP) return STAIRS + MATERIAL_STONE * 4 + 3;
        if (y == step - 1 || (y == step && step == 1 - TEMPLE_DEEP)) return SANDSTONE;
    }
    if (y >= 0)
    {
        if (far_ > r || y > TEMPLE_R - 2) return -1;
        /* Each step of the pyramid has carved corners, and some are gone   */
        if (far_ == r && h % 100u < 12u) return EMPTY;
        w = ax == r && az == r ? CARVED_SANDSTONE : SANDSTONE;
        return w;
    }
    if (far_ <= TEMPLE_R && y >= ground - s_floor) return SANDSTONE;
    if (far_ > 8 || y < -TEMPLE_DEEP) return -1;
    if (y == -TEMPLE_DEEP) return x == 0 && z == -5 ? STATUE : (x + z) & 1 ? SANDSTONE : CARVED_SANDSTONE;
    if (far_ == 8 || y == -1) return y == -4 ? CARVED_SANDSTONE : SANDSTONE;
    if (ax == 4 && (az == 4 || az == 0)) return y == -4 ? CARVED_SANDSTONE : SANDSTONE;
    if (z == -7 && ax == 6 && y == -4) return LUMINITE_BRICK;
    if (y == 1 - TEMPLE_DEEP)
    {
        if (ax == 3 && z == -7) return CHEST_LOOT;
        if (ax == 7 && (z == -7 || z == 6)) return VASE;
        if (h % 100u < 7u) return SAND;
        if (h % 100u < 10u) return BONES;
    }
    return EMPTY;
}

static int Hut(int x, int y, int z, int r, int sunk, unsigned int h)
{
    int ax = ABS(x), az = ABS(z), far_ = ax > az ? ax : az;
    y += sunk;
    if (far_ > r || y < -7 || y > 5) return -1;
    if (ax == r && az == r && y < 4) return WOOD;
    if (y < 0) return -1;
    if (y == 0) return h % 100u < 82u ? PLANK : -1;
    if (y == 4) return far_ <= r && h % 100u < (r > 3 ? 70u : 38u) ? SLAB + MATERIAL_THATCH : sunk ? -1 : EMPTY;
    if (y == 5) return -1;
    if (far_ == r)
    {
        if (z == r && ax <= 1 && y < 4) return sunk ? -1 : EMPTY;       /* door */
        if (y == 2 && (x == 0 || z == 0)) return sunk ? -1 : EMPTY;     /* window */
        if (h % 100u < 76u) return y == 1 ? MOSSY_COBBLE : PLANK;
    }
    return sunk ? -1 : EMPTY;
}

static int Village(int x, int y, int z, unsigned int h)
{
    int b;
    /* The main hut, with its guardian, and smaller ones around it          */
    b = Hut(x, y, z + 2, 4, 0, h);
    if (b >= 0)
    {
        if (y == 0 && x == 0 && z == -4) return STATUE;
        if (y == 0 && ABS(x) < 4 && ABS(z + 2) < 4) return PLANK;
        if (y == 1 && x == 3 && z == -5) return CHEST_LOOT;
        if (y == 1 && x == -3 && z == -5) return LANTERN;
        if (y == 1 && x == 3 && z == 1) return POT_FLOWER;
        if (y == 1 && x == -3 && z == 1) return CANDLES;
        return b;
    }
    b = Hut(x + 10, y, z - 6, 2, 0, h);
    if (b >= 0) return y == 1 && x == -11 && z == 5 ? CHEST_LOOT : b;
    b = Hut(x - 10, y, z + 8, 2, 2, h);
    if (b >= 0) return b;
    b = Hut(x - 9, y, z - 8, 3, 1, h);
    if (b >= 0) return b;
    /* What is left of the walkways */
    if (y == 0 && ((ABS(z - 5) <= 0 && ABS(x) <= 12) || (x == 0 && z > 2 && z <= 12)) && h % 100u < 72u)
        return SLAB;
    return -1;
}

int Ruin_SurfaceRows(int* y0, int* y1)
{
    if (s_type < RUIN_TOWER) return 0;
    *y0 = s_floor - 9;
    *y1 = s_floor + (s_type == RUIN_TOWER ? TOWER_TOP : s_type == RUIN_TEMPLE ? TEMPLE_R : 6);
    if (*y0 < 1) *y0 = 1;
    return 1;
}

int Ruin_Covers(int dx, int dz)
{
    int ax = ABS(dx - MID), az = ABS(dz - MID), r;
    r = s_type == RUIN_TOWER ? 5 : s_type == RUIN_CAMP ? 9 : s_type == RUIN_TEMPLE ? TEMPLE_R + 1 : 13;
    return ax <= r && az <= r;
}

int Ruin_Surface(int dx, int y, int dz, int ground)
{
    int x = dx - MID, z = dz - MID, b;
    unsigned int h = Hash(s_p * CHUNK_SIZE + dx, y, s_q * CHUNK_SIZE + dz, s_seed ^ 0x77e1u);
    unsigned int column = Hash(s_p * CHUNK_SIZE + dx, 9, s_q * CHUNK_SIZE + dz, s_seed);
    y -= s_floor;
    switch (s_type)
    {
    case RUIN_TOWER:   b = Tower(x, y, z, ground, h >> 3, column); break;
    case RUIN_CAMP:    return Camp(x, y, z, ground);
    case RUIN_TEMPLE:  return Temple(x, y, z, ground, h >> 3);
    case RUIN_VILLAGE: return Village(x, y, z, h >> 3);
    default:           return -1;
    }
    return b > 0 ? Aged(b, h) : b;
}

int Ruin_Nearest(int x, int z, unsigned int seed, int near_by, int* rx, int* rz)
{
    int p = x >= 0 ? x / CHUNK_SIZE : (x + 1) / CHUNK_SIZE - 1;
    int q = z >= 0 ? z / CHUNK_SIZE : (z + 1) / CHUNK_SIZE - 1;
    int ring, i, k, found = 0;
    float best = 1.0e9f;

    for (ring = 0; ring <= 16; ring++)
    {
        /* A ruin in this ring cannot be closer than one already found      */
        if (found && (float)((ring - 1) * CHUNK_SIZE) * (float)((ring - 1) * CHUNK_SIZE) > best) break;
        for (i = -ring; i <= ring; i++)
            for (k = -ring; k <= ring; k++)
            {
                int   a, b;
                float d;
                if (ABS(i) != ring && ABS(k) != ring) continue;
                /* The draw of Ruin_Plan(), without the costly part         */
                a = (int)(Hash(p + i, q + k, 77, seed) % 24u);
                if (a >= 3 && (a < 20 || a >= 23)) continue;
                a = (p + i) * CHUNK_SIZE + MID; b = (q + k) * CHUNK_SIZE + MID;
                d = (float)(a - x) * (float)(a - x) + (float)(b - z) * (float)(b - z);
                if (d >= best || d < (float)near_by * (float)near_by) continue;
                Ruin_Plan(p + i, q + k, seed);
                if (s_type == RUIN_NONE || s_type == RUIN_ENTRANCE) continue;
                best = d;
                found = s_type;
                *rx = a; *rz = b;
            }
    }
    return found;
}

int Ruin_Block(int dx, int y, int dz, int w)
{
    unsigned int h;
    if (s_type >= RUIN_TOWER) return w;
    if (s_type == RUIN_ENTRANCE) return y ? Entrance(dx, y, dz, w) : w;
    if (s_type == RUIN_NONE || y < s_floor || y > s_floor + ROOM_ABOVE) return w;
    h = Hash(s_p * CHUNK_SIZE + dx, y, s_q * CHUNK_SIZE + dz, s_seed ^ 0x5bd1u);
    dx -= MID; dz -= MID; y -= s_floor;
    if (s_type == RUIN_MINESHAFT) return Mineshaft(dx, y, dz, w, h);
    if (s_type == RUIN_SHRINE)    return Aged(Shrine(dx, y, dz, w, h), h);
    return Aged(Sanctuary(dx, y, dz, w, h), h);
}

/* =========================================================================
   Loot
========================================================================= */

typedef struct { unsigned short id; unsigned char min, max, chance; } Loot;
static const Loot s_loot[] =
{
    { TORCH, 3, 10, 70 },           { ITEM_BREAD, 1, 3, 60 },
    { ITEM_COAL, 2, 8, 60 },        { ITEM_IRON_INGOT, 1, 4, 55 },
    { ITEM_ARROW, 4, 12, 45 },      { ITEM_BANDAGE, 1, 3, 45 },
    { ITEM_SILK, 1, 3, 35 },        { ITEM_SAPLING, 1, 3, 25 },
    { ITEM_RAW_LUMINITE, 1, 3, 40 },{ ITEM_LUMINITE, 1, 2, 30 },
    { ITEM_BUCKET, 1, 1, 15 },      { ITEM_IRON_PICK, 1, 1, 10 },
    { ITEM_HAMMER, 1, 1, 15 },
    { ITEM_PAGE, 1, 1, 40 },        { ITEM_CARROT, 1, 4, 25 },
    { ITEM_POTATO, 1, 4, 25 },      { ITEM_COMPASS, 1, 1, 8 }
};

void Ruin_Loot(int x, int y, int z, int seed, ItemStack* slots, int count)
{
    unsigned int h = Hash(x, y, z, (unsigned int)seed ^ 0xC0FFEEu);
    int i, k, n = 0;
    for (i = 0; i < (int)(sizeof(s_loot) / sizeof(s_loot[0])); i++)
    {
        const Loot* l = &s_loot[i];
        h = Hash((int)h, i, 5, 99u);
        /* Every chest has something */
        if (h % 100u >= l->chance && !(i == 9 && n == 0)) continue;
        k = (int)((h >> 8) % (unsigned int)count);
        while (slots[k].id) k = (k + 1) % count;
        slots[k].id = l->id;
        slots[k].count = (unsigned char)(l->min + (h >> 16) % (unsigned int)(l->max - l->min + 1));
        slots[k].wear = 0;
        n++;
    }
}

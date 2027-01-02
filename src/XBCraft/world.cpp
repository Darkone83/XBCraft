/*---------------------------------------------------------------------------
    XbCraft - world.cpp
    Procedural terrain generation, from the original Craft create_world().

    Creative terrain is block-for-block identical to v1.1.  Survival uses the
    same heights, trees, and plants, with layers under the surface.

    The original also emitted a one-block border with negative block types.
    Chunks are now meshed only when their neighbours are loaded, so the
    border is not needed.
---------------------------------------------------------------------------*/

#include <math.h>
#include "config.h"
#include "noise.h"
#include "item.h"
#include "world.h"
#include "ruins.h"
#include "util.h"

static unsigned int s_ore_seed = 0;
static int          s_field_ok = 0;     /* s_field belongs to this seed     */
static int          s_generation = WORLD_GEN_LATEST;

void world_generation(int generation) { s_generation = generation; }
int  world_has_lands(void) { return s_generation >= WORLD_GEN_LANDS; }
unsigned int world_ruin_seed(void) { return s_ore_seed; }
int  world_has_life(void) { return s_generation >= WORLD_GEN_LIFE; }
static int s_raise_first = 0;
void world_raise_first(int on) { s_raise_first = on; }
int  world_base(void)
{
    if (s_generation == WORLD_GEN_FIRST && s_raise_first) return DEEP_BASE;
    return s_generation == WORLD_GEN_DEEP || s_generation >= WORLD_GEN_DEEP_LIFE ?
        DEEP_BASE : 0;
}

void world_seed(int seed_value)
{
    seed((unsigned int)seed_value);
    s_field_ok = 0;
    s_ore_seed = (unsigned int)seed_value * 2654435761u;
}

static unsigned int OreHash(int x, int y, int z)
{
    unsigned int h = s_ore_seed;
    h ^= (unsigned int)x * 73856093u;
    h ^= (unsigned int)y * 19349663u;
    h ^= (unsigned int)z * 83492791u;
    h ^= h >> 15; h *= 2246822519u;
    h ^= h >> 13; h *= 3266489917u;
    h ^= h >> 16;
    return h;
}

/* Ore comes in 2x2x2 veins, with about a quarter of each vein missing.     */
static int StoneOrOre(int x, int y, int z)
{
    unsigned int roll = OreHash(x >> 1, y >> 1, z >> 1) % 1000u;
    int w = STONE, base = world_base();
    if (s_generation >= WORLD_GEN_LANDS)
    {
        /* Coal in lumps up to 4 blocks across: fewer of them than before,
           but each is worth finding                                       */
        unsigned int lump = OreHash(x >> 2, (y >> 2) + 4096, z >> 2);
        if (lump % 1000u < 26u)
        {
            int ox = (x & 3) * 2 - 3, oy = (y & 3) * 2 - 3, oz = (z & 3) * 2 - 3;
            if (ox * ox + oy * oy + oz * oz < 20 && (OreHash(x, y + 1024, z) & 7u))
                return COAL_ORE;
        }
        if (roll < 22u) roll = 999u;            /* no small veins of coal   */
    }
    if (roll < 22u) w = COAL_ORE;
    else if (roll < 36u && y < (base ? 32 : 26)) w = IRON_ORE;
    else if (roll < 41u && s_generation >= WORLD_GEN_CAVES && y < (base ? 18 : 10))
        w = LUMINITE_ORE;
    if (w != STONE && (OreHash(x, y + 1024, z) & 3u) == 0u) w = STONE;
    return w;
}

static int SurvivalBlock(int x, int y, int z, int h, int surface, int biome)
{
    int depth = h - 1 - y;              /* 0 = surface                      */
    if (y == 0)      return DARK_STONE; /* bedrock: cannot be broken        */
    if (depth == 0)  return surface;
    if (depth <= 3)
        return surface == SAND || surface == CLAY ? SAND : surface == SLATE ? SLATE : DIRT;
    if (biome == BIOME_DESERT && depth < 10) return SANDSTONE;
    /* Bands of slate in the highlands */
    if (biome == BIOME_HIGHLAND && (y + ((x + z) >> 3)) % 7 < 2 && y > world_base()) return SLATE;
    return StoneOrOre(x, y, z);
}

static float Temperature(int x, int z)
{
    return simplex2(x * 0.004f + 500.0f, z * 0.004f - 300.0f, 2, 0.5f, 2);
}

int world_is_cold(int x, int z) { return Temperature(x, z) > 0.68f; }

/* Ground height before beaches and lakes, without the base */
static int RawHeight(int x, int z)
{
    float f = simplex2(x * 0.01f, z * 0.01f, 4, 0.5f, 2);
    float g = simplex2(-x * 0.01f, -z * 0.01f, 2, 0.9f, 2);
    int   mh = (int)(g * 32) + 16;
    return (int)(f * (float)mh);
}

/* =========================================================================
   Lands.  Every biome starts from the same height field and bends it.  Near
   a chunk from an older generation the bending fades to nothing.
========================================================================= */

static short s_keep[KEEP_MAX][2];
static int   s_keeps = 0;
static short s_near[64][2];         /* the ones close to chunk (s_near_p, q) */
static int   s_nears = 0, s_near_p = 0, s_near_q = 0, s_near_ok = 0;

void world_keep(const short* pq, int count)
{
    int i;
    if (count > KEEP_MAX) count = KEEP_MAX;
    for (i = 0; i < count; i++) { s_keep[i][0] = pq[i * 2]; s_keep[i][1] = pq[i * 2 + 1]; }
    s_keeps = count;
    s_near_ok = 0;
}

#define BLEND_FROM  3.0f
#define BLEND_OVER  34.0f

static float Blend(int x, int z)
{
    int   p, q, i;
    float best = 1.0e9f, d;

    if (!s_keeps) return 1.0f;
    p = x >= 0 ? x / CHUNK_SIZE : (x + 1) / CHUNK_SIZE - 1;
    q = z >= 0 ? z / CHUNK_SIZE : (z + 1) / CHUNK_SIZE - 1;
    if (!s_near_ok || p != s_near_p || q != s_near_q)
    {
        s_near_p = p; s_near_q = q; s_near_ok = 1;
        s_nears = 0;
        for (i = 0; i < s_keeps && s_nears < 64; i++)
            if (ABS(s_keep[i][0] - p) <= 2 && ABS(s_keep[i][1] - q) <= 2)
            {
                s_near[s_nears][0] = s_keep[i][0];
                s_near[s_nears++][1] = s_keep[i][1];
            }
    }
    for (i = 0; i < s_nears; i++)
    {
        int x0 = s_near[i][0] * CHUNK_SIZE, z0 = s_near[i][1] * CHUNK_SIZE;
        float dx = (float)(x < x0 ? x0 - x : x >= x0 + CHUNK_SIZE ? x - x0 - CHUNK_SIZE + 1 : 0);
        float dz = (float)(z < z0 ? z0 - z : z >= z0 + CHUNK_SIZE ? z - z0 - CHUNK_SIZE + 1 : 0);
        d = dx * dx + dz * dz;
        if (d < best) best = d;
    }
    if (best > 1.0e8f) return 1.0f;
    d = (sqrtf(best) - BLEND_FROM) / BLEND_OVER;
    return d < 0.0f ? 0.0f : d > 1.0f ? 1.0f : d;
}

static float Ramp(float v, float from, float to)
{
    v = (v - from) / (to - from);
    v = v < 0.0f ? 0.0f : v > 1.0f ? 1.0f : v;
    return v * v * (3.0f - 2.0f * v);
}

/* Ground height without the base, and the kind of land                     */
static int LandAt(int x, int z, int* biome)
{
    int   raw = RawHeight(x, z);
    float r = (float)raw, t, b, high, dry, wet;

    *biome = BIOME_PLAINS;
    if (s_generation < WORLD_GEN_LAKES) return raw;
    t = Temperature(x, z);
    if (t > 0.68f) *biome = BIOME_COLD;
    if (s_generation < WORLD_GEN_LANDS) return raw;
    b = Blend(x, z);
    if (b <= 0.0f) return raw;

    dry = Ramp(0.375f - t, 0.0f, 0.05f) * b;
    high = simplex2(x * 0.0035f + 1300.0f, z * 0.0035f - 1100.0f, 2, 0.5f, 2);
    high = Ramp(high, 0.58f, 0.72f) * b;
    wet = 0.0f;
    if (t <= 0.68f && dry < 1.0f && high < 1.0f)
    {
        wet = simplex2(x * 0.0050f - 700.0f, z * 0.0050f + 900.0f, 2, 0.5f, 2);
        wet = Ramp(wet, 0.60f, 0.68f) * b * (1.0f - dry) * (1.0f - high);
    }
    if (dry > 0.0f)
        r += ((float)(SHORE_Y + 2) + (r - (float)SHORE_Y) * 0.5f +
            2.5f * simplex2(x * 0.03f + 60.0f, z * 0.05f, 1, 0.5f, 2) - r) * dry;
    if (high > 0.0f)
    {
        float n = simplex2(x * 0.018f - 250.0f, z * 0.018f + 120.0f, 2, 0.5f, 2) * 2.0f - 1.0f;
        float top;
        if (n < 0.0f) n = -n;
        r += high * (6.0f + 17.0f * (1.0f - n));
        top = raw > 42 ? (float)raw : 42.0f;    /* stay under the clouds    */
        if (r > top) r = top;
    }
    if (wet > 0.0f)
        r += ((float)WATER_TOP - 1.6f + 4.6f *
            simplex2(x * 0.045f, z * 0.045f - 80.0f, 2, 0.5f, 2) - r) * wet;
    if (dry > 0.5f) *biome = BIOME_DESERT;
    else if (wet > 0.5f) *biome = BIOME_MARSH;
    else if (high > 0.5f) *biome = BIOME_HIGHLAND;
    return (int)r;
}

int world_biome(int x, int z)
{
    int biome;
    LandAt(x, z, &biome);
    return biome;
}

void world_start(unsigned int roll, int* x, int* z)
{
    int i, biome;
    if (s_generation < WORLD_GEN_LANDS) return;
    for (i = 0; i < 64; i++)
    {
        int px, pz;
        roll = roll * 1664525u + 1013904223u;
        px = (int)((roll >> 8) % (2u * START_REACH)) - START_REACH;
        roll = roll * 1664525u + 1013904223u;
        pz = (int)((roll >> 8) % (2u * START_REACH)) - START_REACH;
        if (LandAt(px, pz, &biome) <= SHORE_Y) continue;    /* water, beach */
        *x = px; *z = pz;
        return;
    }
}

int world_ground(int x, int z)
{
    int biome, h = LandAt(x, z, &biome);
    /* Village ruins stand in the water, not on a shore                     */
    return (h < SHORE_Y ? SHORE_Y : h) + world_base();
}

/* =========================================================================
   Caves
   Tunnels run where two noise fields are both close to zero, and rooms where
   a third one is high.  The fields are sampled every CAVE_STEP blocks for a
   whole chunk, and blended in between, which costs less than the clouds.
========================================================================= */

#define CAVE_STEP   4
#define CAVE_SIDE   (CHUNK_SIZE / CAVE_STEP + 1)
#define CAVE_ROWS   16              /* up to y = 60                         */
#define TUNNEL      0.12f
#define ROOM        0.70f
/* The noise is from 0 to 1, so a field is "near zero" around 0.5.  Worlds
   before WORLD_GEN_TUNNELS missed that, and keep the caves that they have:
   many rooms, and next to no tunnels                                       */
#define TUNNEL_HALF 0.072f
#define ROOM_RARE   0.84f
#define ROOM_DEEP   0.79f
#define MOUTH       0.62f
#define HILL        19              /* ground this high may have entrances  */

static float s_field[3][CAVE_SIDE][CAVE_SIDE][CAVE_ROWS];
static int   s_field_p, s_field_q;

static void CaveFields(int p, int q)
{
    int a, b, c;
    if (s_field_ok && s_field_p == p && s_field_q == q) return;
    for (a = 0; a < CAVE_SIDE; a++)
        for (b = 0; b < CAVE_SIDE; b++)
            for (c = 0; c < CAVE_ROWS; c++)
            {
                float x = (float)(p * CHUNK_SIZE + a * CAVE_STEP);
                float z = (float)(q * CHUNK_SIZE + b * CAVE_STEP);
                float y = (float)(c * CAVE_STEP);
                s_field[0][a][b][c] = simplex3(x * 0.036f + 91.0f, y * 0.062f, z * 0.036f, 1, 0.5f, 2);
                s_field[1][a][b][c] = simplex3(x * 0.036f, y * 0.062f + 57.0f, z * 0.036f - 33.0f, 1, 0.5f, 2);
                s_field[2][a][b][c] = simplex3(x * 0.045f - 70.0f, y * 0.080f, z * 0.045f + 12.0f, 1, 0.5f, 2);
            }
    s_field_p = p; s_field_q = q; s_field_ok = 1;
}

/* The three fields along one column, blended across */
static void CaveColumn(int dx, int dz, float out[3][CAVE_ROWS])
{
    int   a = dx / CAVE_STEP, b = dz / CAVE_STEP, k, c;
    float u = (float)(dx % CAVE_STEP) / (float)CAVE_STEP;
    float v = (float)(dz % CAVE_STEP) / (float)CAVE_STEP;
    for (k = 0; k < 3; k++)
        for (c = 0; c < CAVE_ROWS; c++)
        {
            float l = s_field[k][a][b][c] + (s_field[k][a + 1][b][c] - s_field[k][a][b][c]) * u;
            float h = s_field[k][a][b + 1][c] + (s_field[k][a + 1][b + 1][c] - s_field[k][a][b + 1][c]) * u;
            out[k][c] = l + (h - l) * v;
        }
}

static int IsCave(float col[3][CAVE_ROWS], int y, int limit)
{
    int   c = y / CAVE_STEP;
    float t = (float)(y % CAVE_STEP) / (float)CAVE_STEP, a, b, r, w, room = ROOM;
    if (y < 2 || y > limit || c >= CAVE_ROWS - 1) return 0;
    a = col[0][c] + (col[0][c + 1] - col[0][c]) * t;
    b = col[1][c] + (col[1][c + 1] - col[1][c]) * t;
    if (s_generation >= WORLD_GEN_TUNNELS)
    {
        w = TUNNEL_HALF;
        a -= 0.5f; b -= 0.5f;
        /* Larger caverns in the depths                                     */
        room = s_generation >= WORLD_GEN_LANDS && y < 20 ? ROOM_DEEP : ROOM_RARE;
    }
    else w = TUNNEL;
    r = col[2][c] + (col[2][c + 1] - col[2][c]) * t;
    if (a < w && a > -w && b < w && b > -w)
        /* Most tunnels stay under the surface.  A few come out             */
        return s_generation < WORLD_GEN_TUNNELS || limit - y > 4 || r > MOUTH;
    return r > room && limit - y > 3;
}

/* =========================================================================
   Plants and trees
========================================================================= */

/* Birches grow in groves, and pines where it is cold                       */
static int TreeKind(int x, int z, int surface, int biome)
{
    if (s_generation < WORLD_GEN_LIFE) return WOOD;
    if (surface == SNOW || biome == BIOME_HIGHLAND) return PINE_WOOD;
    if (biome == BIOME_MARSH) return WOOD;
    return simplex2(x * 0.007f - 900.0f, z * 0.007f + 400.0f, 1, 0.5f, 2) > 0.66f ?
        BIRCH_WOOD : WOOD;
}

int world_tree(int kind, int ox, int oy, int oz)
{
    int d = ox * ox + oz * oz;
    if (oy < 0) return EMPTY;
    if (kind == PINE_WOOD)
    {
        /* Tiers that get smaller towards the top */
        static const unsigned char wide[10] = { 0, 0, 9, 5, 6, 2, 4, 1, 1, 0 };
        if (d == 0 && oy < 8) return PINE_WOOD;
        return oy < 10 && oy > 1 && (d <= wide[oy] && (d || oy < 9)) ? PINE_LEAVES : EMPTY;
    }
    if (kind == BIRCH_WOOD)
    {
        if (d == 0 && oy < 7) return BIRCH_WOOD;
        return d * 2 + (oy - 6) * (oy - 6) < 11 && oy > 2 ? BIRCH_LEAVES : EMPTY;
    }
    if (d == 0 && oy < 7) return WOOD;
    return oy >= 3 && oy < 8 && d + (oy - 4) * (oy - 4) < 11 ? LEAVES : EMPTY;
}

/* Something for a place where the older generations have a tuft of grass, so
   that the number of plants stays the same                                 */
static int Undergrowth(int x, int z, int biome)
{
    unsigned int roll = OreHash(x, 777, z) % 1000u;
    if (s_generation < WORLD_GEN_LIFE) return TALL_GRASS;
    if (s_generation >= WORLD_GEN_LANDS && biome != BIOME_MARSH && roll >= 880u)
    {
        if (biome == BIOME_HIGHLAND) return roll < 950u ? THISTLE : FROND;
        if (TreeKind(x, z, GRASS, biome) == BIRCH_WOOD) return BLUEBELLS;
        return roll < 940u ? CLOVER : FROND;
    }
    if (biome == BIOME_HIGHLAND) return roll < 650u ? HEATHER : TALL_GRASS;
    if (biome == BIOME_MARSH && roll >= 940u) return BAMBOO;
    if (biome == BIOME_MARSH && roll < 200u) return MARSH_MUSHROOM;
    if (roll < 22u) return BERRY_BUSH;
    if (roll < 100u || (roll < 400u && TreeKind(x, z, GRASS, biome) == BIRCH_WOOD)) return FERN;
    return TALL_GRASS;
}

static int CaveFloor(int x, int y, int z)
{
    unsigned int roll = OreHash(x, y + 2048, z) % 1000u;
    if (s_generation < WORLD_GEN_LIFE) return EMPTY;
    return roll < 9u ? MUSHROOM : roll < 16u ? GLOWCAP : EMPTY;
}

/* A tree, and the vines that hang from it in a marsh                       */
static void Tree(int x, int h, int z, int kind, int biome, world_func func, void* arg)
{
    int y, ox, oz, b;
    for (y = 0; y < 10; y++)
        for (ox = -3; ox <= 3; ox++)
            for (oz = -3; oz <= 3; oz++)
            {
                b = world_tree(kind, ox, y, oz);
                if (b != EMPTY) func(x + ox, h + y, z + oz, b, arg);
                else if (biome == BIOME_MARSH && y == 2 && world_tree(kind, ox, 3, oz) == LEAVES)
                {
                    unsigned int roll = OreHash(x + ox, 888, z + oz) % 5u;
                    if (roll < 3u) func(x + ox, h + 2, z + oz, VINES, arg);
                    if (roll < 1u) func(x + ox, h + 1, z + oz, VINES, arg);
                }
            }
}

/* What grows on sand */
static void DesertPlants(int x, int h, int z, world_func func, void* arg)
{
    unsigned int roll = OreHash(x, 444, z) % 1000u;
    int y, n;
    if (roll < 5u)
    {
        n = 1 + (int)(OreHash(x, 445, z) % 3u);
        for (y = 0; y < n; y++) func(x, h + y, z, CACTUS, arg);
    }
    else if (roll < 15u) func(x, h, z, DEAD_BUSH, arg);
    else if (roll < 50u) func(x, h, z, DRY_GRASS, arg);
}

/* Steep ground in the highlands is bare rock */
static int Steep(int x, int z, int h)
{
    int unused, a = LandAt(x + 1, z, &unused), b = LandAt(x, z + 1, &unused);
    return ABS(a - h) > 1 || ABS(b - h) > 1;
}

void create_world_columns(int p, int q, int dx0, int dx1, int survival,
    world_func func, void* arg)
{
    int dx, dz;
    int x, z, h, w, t;
    int y, fw, lakes = s_generation >= WORLD_GEN_LAKES;
    int base = world_base(), open, limit, below, biome, bed;
    int caves = survival && s_generation >= WORLD_GEN_CAVES;
    int surface_ruin = 0, y0 = 0, y1 = 0, covered;
    float col[3][CAVE_ROWS];

    if (caves)
    {
        CaveFields(p, q);
        Ruin_Plan(p, q, s_ore_seed);
        surface_ruin = Ruin_SurfaceRows(&y0, &y1);
    }

    for (dx = dx0; dx < dx1; dx++)
    {
        for (dz = 0; dz < CHUNK_SIZE; dz++)
        {
            x = p * CHUNK_SIZE + dx;
            z = q * CHUNK_SIZE + dz;

            h = LandAt(x, z, &biome) + base;
            w = GRASS;
            t = SHORE_Y + base;
            open = bed = 0;
            covered = surface_ruin && Ruin_Covers(dx, dz);

            if (h <= t)
            {
                /* Low ground is a beach, or the bed of a lake             */
                if (!lakes) h = t;
                else if (h < t - 8) h = t - 8;
                bed = 1;
                w = biome == BIOME_MARSH ? MUD : SAND;
            }
            else if (biome == BIOME_COLD)
                w = SNOW;
            else if (biome == BIOME_DESERT)
                w = simplex2(x * 0.03f - 20.0f, z * 0.03f + 75.0f, 2, 0.5f, 2) > 0.72f ? CLAY : SAND;
            else if (biome == BIOME_HIGHLAND)
                w = Steep(x, z, h - base) ? SLATE : h > base + 36 ? SNOW : GRASS;
            else if (biome == BIOME_MARSH && OreHash(x >> 1, 222, z >> 1) % 3u == 0)
                w = MUD;

            /* Terrain column */
            if (survival)
            {
                if (caves) CaveColumn(dx, dz, col);
                /* Stay below the beds of lakes, except under hills         */
                limit = h >= base + HILL ? h - 1 : base - 2;
                /* High ground is solid at the top, or its caves would take
                   more memory than all the rest                            */
                if (biome == BIOME_HIGHLAND && limit > base + 12) limit = base + 12;
                below = EMPTY;
                for (y = 0; y < h; y++)
                {
                    int b = SurvivalBlock(x, y, z, h, w, biome), cave = 0;
                    if (caves)
                    {
                        if (y && IsCave(col, y, limit)) { b = EMPTY; cave = 1; }
                        b = Ruin_Block(dx, y, dz, b);
                    }
                    if (b == EMPTY && y == h - 1) open = 1;
                    /* Mushrooms on the floors of caves, well below ground  */
                    if (b == EMPTY && cave && below == STONE && y < h - 8)
                        b = CaveFloor(x, y, z);
                    if (b != EMPTY) func(x, y, z, b, arg);
                    below = b;
                }
            }
            else
            {
                for (y = 0; y < h; y++)
                    func(x, y, z, w, arg);
            }

            if (bed && (lakes || w == SAND))
            {
                for (y = h; y <= WATER_TOP + base; y++) func(x, y, z, WATER, arg);
                /* Reeds in patches along the water line                    */
                if (s_generation >= WORLD_GEN_LIFE && h == WATER_TOP + base + 1 &&
                    simplex2(x * 0.06f + 40.0f, z * 0.06f, 2, 0.5f, 2) >
                        (biome == BIOME_MARSH ? 0.48f : 0.60f) &&
                    OreHash(x, 555, z) % 3u)
                    func(x, h, z, biome == BIOME_MARSH ? CATTAIL : REEDS, arg);
                if (biome == BIOME_MARSH && h <= WATER_TOP + base)
                {
                    unsigned int roll = OreHash(x, 666, z) % 100u;
                    if (roll < 9u)
                        func(x, WATER_TOP + base + 1, z, roll < 2u ? LILY_FLOWER : LILY, arg);
                }
            }
            if (biome == BIOME_DESERT && !bed && !open && !covered) DesertPlants(x, h, z, func, arg);

            /* Nothing grows over the mouth of a cave */
            if ((w == GRASS || w == SNOW || (w == MUD && !bed)) && !open && !covered)
            {
                /* Grass tufts */
                if (w != SNOW &&
                    simplex2_above(-x * 0.1f, z * 0.1f, 4, 0.8f, 2, 0.6f))
                {
                    int plant = Undergrowth(x, z, biome);
                    int n = plant == BAMBOO ? 2 + (int)(OreHash(x, 778, z) % 4u) : 1;
                    for (y = 0; y < n; y++) func(x, h + y, z, plant, arg);
                }

                /* Flowers */
                if (w == GRASS &&
                    simplex2_above(x * 0.05f, -z * 0.05f, 4, 0.8f, 2, 0.7f))
                {
                    fw = 18 + (int)(simplex2(
                        x * 0.1f, z * 0.1f, 4, 0.8f, 2) * 7);
                    if (fw > BLUE_FLOWER) fw = BLUE_FLOWER;
                    if (s_generation >= WORLD_GEN_LANDS && OreHash(x, 779, z) % 10u < 4u)
                        fw = fw < RED_FLOWER ? TALL_SUNFLOWER : fw < SUN_FLOWER ? TULIPS : DAISIES;
                    func(x, h, z, fw, arg);
                }

                /* Trees, kept 4 blocks away from chunk edges */
                if (!surface_ruin && dx - 4 >= 0 && dz - 4 >= 0 &&
                    dx + 4 < CHUNK_SIZE && dz + 4 < CHUNK_SIZE)
                {
                    int kind = TreeKind(x, z, w, biome);
                    if (simplex2_above((float)x, (float)z, 6, 0.5f, 2, kind == WOOD ? 0.84f :
                        biome == BIOME_HIGHLAND ? 0.845f : 0.80f) ||
                        (biome == BIOME_MARSH && OreHash(x, 333, z) % 1000u < 7u))
                        Tree(x, h, z, kind, biome, func, arg);
                }
            }

            /* What stands above the ground, and what it clears away         */
            if (covered)
                for (y = y0; y <= y1; y++)
                {
                    int b = Ruin_Surface(dx, y, dz, h);
                    if (b >= 0) func(x, y, z, b, arg);
                }

            /* Clouds -- always generated; g_show_clouds gates rendering */
            for (y = 64; y < 72; y++)
            {
                if (simplex3_above(
                    x * 0.01f, y * 0.1f, z * 0.01f, 8, 0.5f, 2, 0.75f))
                    func(x, y, z, CLOUD, arg);
            }
        }
    }
}

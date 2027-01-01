/*---------------------------------------------------------------------------
    XbCraft - world.cpp
    Procedural terrain generation, from the original Craft create_world().

    Creative terrain is block-for-block identical to v1.1.  Survival uses the
    same heights, trees, and plants, with layers under the surface.

    The original also emitted a one-block border with negative block types.
    Chunks are now meshed only when their neighbours are loaded, so the
    border is not needed.
---------------------------------------------------------------------------*/

#include "config.h"
#include "noise.h"
#include "item.h"
#include "world.h"

static unsigned int s_ore_seed = 0;
static int          s_generation = WORLD_GEN_LATEST;

void world_generation(int generation) { s_generation = generation; }

void world_seed(int seed_value)
{
    seed((unsigned int)seed_value);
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
    int w = STONE;
    if (roll < 22u) w = COAL_ORE;
    else if (roll < 36u && y < 26) w = IRON_ORE;
    if (w != STONE && (OreHash(x, y + 1024, z) & 3u) == 0u) w = STONE;
    return w;
}

static int SurvivalBlock(int x, int y, int z, int h, int surface)
{
    int depth = h - 1 - y;              /* 0 = surface                      */
    if (y == 0)      return DARK_STONE; /* bedrock: cannot be broken        */
    if (depth == 0)  return surface;
    if (depth <= 3)  return (surface == SAND) ? SAND : DIRT;
    return StoneOrOre(x, y, z);
}

int world_is_cold(int x, int z)
{
    return simplex2(x * 0.004f + 500.0f, z * 0.004f - 300.0f, 2, 0.5f, 2) > 0.68f;
}

void create_world_columns(int p, int q, int dx0, int dx1, int survival,
    world_func func, void* arg)
{
    int dx, dz;
    int x, z, mh, h, w, t;
    int y, ox, oz, d, fw, lakes = s_generation >= WORLD_GEN_LAKES;
    float f, g;

    for (dx = dx0; dx < dx1; dx++)
    {
        for (dz = 0; dz < CHUNK_SIZE; dz++)
        {
            x = p * CHUNK_SIZE + dx;
            z = q * CHUNK_SIZE + dz;

            f = simplex2(x * 0.01f, z * 0.01f, 4, 0.5f, 2);
            g = simplex2(-x * 0.01f, -z * 0.01f, 2, 0.9f, 2);
            mh = (int)(g * 32) + 16;
            h = (int)(f * (float)mh);
            w = GRASS;
            t = SHORE_Y;

            if (h <= t)
            {
                /* Low ground is a beach, or the bed of a lake             */
                if (!lakes) h = t;
                else if (h < t - 8) h = t - 8;
                w = SAND;
            }
            else if (lakes && world_is_cold(x, z))
                w = SNOW;

            /* Terrain column */
            if (survival)
            {
                for (y = 0; y < h; y++)
                    func(x, y, z, SurvivalBlock(x, y, z, h, w), arg);
            }
            else
            {
                for (y = 0; y < h; y++)
                    func(x, y, z, w, arg);
            }

            if (w == SAND)
                for (y = h; y <= WATER_TOP; y++) func(x, y, z, WATER, arg);

            if (w == GRASS || w == SNOW)
            {
                /* Grass tufts */
                if (w == GRASS &&
                    simplex2_above(-x * 0.1f, z * 0.1f, 4, 0.8f, 2, 0.6f))
                    func(x, h, z, TALL_GRASS, arg);

                /* Flowers */
                if (w == GRASS &&
                    simplex2_above(x * 0.05f, -z * 0.05f, 4, 0.8f, 2, 0.7f))
                {
                    fw = 18 + (int)(simplex2(
                        x * 0.1f, z * 0.1f, 4, 0.8f, 2) * 7);
                    if (fw > BLUE_FLOWER) fw = BLUE_FLOWER;
                    func(x, h, z, fw, arg);
                }

                /* Trees, kept 4 blocks away from chunk edges */
                if (dx - 4 >= 0 && dz - 4 >= 0 &&
                    dx + 4 < CHUNK_SIZE && dz + 4 < CHUNK_SIZE &&
                    simplex2_above((float)x, (float)z, 6, 0.5f, 2, 0.84f))
                {
                    /* Leaf sphere */
                    for (y = h + 3; y < h + 8; y++)
                    {
                        for (ox = -3; ox <= 3; ox++)
                        {
                            for (oz = -3; oz <= 3; oz++)
                            {
                                d = (ox * ox) + (oz * oz) +
                                    (y - (h + 4)) * (y - (h + 4));
                                if (d < 11)
                                    func(x + ox, y, z + oz, LEAVES, arg);
                            }
                        }
                    }
                    /* Trunk */
                    for (y = h; y < h + 7; y++)
                        func(x, y, z, WOOD, arg);
                }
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

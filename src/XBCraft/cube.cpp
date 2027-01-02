/*---------------------------------------------------------------------------
    XbCraft - cube.cpp
    Voxel geometry builders.  See cube.h for the vertex and atlas layout.
---------------------------------------------------------------------------*/

#include <math.h>
#include <xtl.h>       /* DWORD */
#include "cube.h"
#include "item.h"
#include "util.h"

/* Per-face brightness, indexed like the FACE_* bits.  The top is brightest
   and the bottom darkest.                                                  */
static const DWORD s_faceColor[6] =
{
    0xFF999999,   /* left   (-X)  0.60 */
    0xFF999999,   /* right  (+X)  0.60 */
    0xFFFFFFFF,   /* top    (+Y)  1.00 */
    0xFF7F7F7F,   /* bottom (-Y)  0.50 */
    0xFFCCCCCC,   /* front  (-Z)  0.80 */
    0xFFCCCCCC    /* back   (+Z)  0.80 */
};
/* Clouds stay bright underneath                                           */
static const DWORD s_cloudColor[6] =
{
    0xFFF0F0F0, 0xFFF0F0F0, 0xFFFFFFFF, 0xFFE0E0E0, 0xFFF6F6F6, 0xFFF6F6F6
};

/* Corner signs and texture corners, in quad order.  Every quad is
   counter-clockwise when seen from outside the cube.                       */
static const signed char s_corner[6][4][3] =
{
    {{-1,-1,-1},{-1,-1, 1},{-1, 1, 1},{-1, 1,-1}},
    {{ 1,-1,-1},{ 1, 1,-1},{ 1, 1, 1},{ 1,-1, 1}},
    {{-1, 1,-1},{-1, 1, 1},{ 1, 1, 1},{ 1, 1,-1}},
    {{-1,-1,-1},{ 1,-1,-1},{ 1,-1, 1},{-1,-1, 1}},
    {{-1,-1,-1},{-1, 1,-1},{ 1, 1,-1},{ 1,-1,-1}},
    {{-1,-1, 1},{ 1,-1, 1},{ 1, 1, 1},{-1, 1, 1}}
};
static const unsigned char s_uv[6][4][2] =
{
    {{0,0},{1,0},{1,1},{0,1}},
    {{1,0},{1,1},{0,1},{0,0}},
    {{0,1},{0,0},{1,0},{1,1}},
    {{0,0},{1,0},{1,1},{0,1}},
    {{0,0},{0,1},{1,1},{1,0}},
    {{1,0},{0,0},{0,1},{1,1}}
};

/* cos and sin of 0, 22.5, 45, 67.5 degrees... for plant rotation           */
static const float s_cos16[16] =
{
    1.0f, 0.92388f, 0.70711f, 0.38268f, 0.0f, -0.38268f, -0.70711f, -0.92388f,
    -1.0f, -0.92388f, -0.70711f, -0.38268f, 0.0f, 0.38268f, 0.70711f, 0.92388f
};

void atlas_uv(int tile, float* u0, float* v0, float* u1, float* v1)
{
    const float px = 1.0f / (float)ATLAS_SIZE;
    tile &= ~TILE_FLIP;
    *u0 = (float)((tile & 15) * ATLAS_CELL + ATLAS_GUTTER) * px;
    *v0 = (float)((tile >> 4) * ATLAS_CELL + ATLAS_GUTTER) * px * 0.5f;
    *u1 = *u0 + (float)ATLAS_TILE * px;
    *v1 = *v0 + (float)ATLAS_TILE * px * 0.5f;
}

const signed char* cube_corner(int face, int vertex)
{
    return s_corner[face][vertex];
}

int cube_shade(int face, int w)
{
    return (int)((w == CLOUD ? s_cloudColor : s_faceColor)[face] & 0xFF);
}

/* Sunlight plus torchlight of a vertex colour */
static int Glow(DWORD c)
{
    return (int)(c & 0xFF) + (int)(c >> 24);
}

int make_cube(float* data, int faces,
    float x, float y, float z, float n, int w, const DWORD* colors)
{
    const DWORD* color = (w == CLOUD) ? s_cloudColor : s_faceColor;
    float* d = data;
    float  u[2], v[2];
    int    i, k, v4, first;

    for (i = 0; i < 6; i++)
    {
        if (!(faces & (1 << i))) continue;
        atlas_uv(cube_tile(w, i), &u[0], &v[0], &u[1], &v[1]);
        first = 0;
        if (colors)
        {
            /* Start the quad on its brighter diagonal, so that the two
               triangles of every face blend the corner light the same way   */
            first = Glow(colors[0]) + Glow(colors[2]) <
                Glow(colors[1]) + Glow(colors[3]);
        }
        for (v4 = 0; v4 < 4; v4++)
        {
            k = (v4 + first) & 3;
            d[0] = x + n * (float)s_corner[i][k][0];
            d[1] = y + n * (float)s_corner[i][k][1];
            d[2] = z + n * (float)s_corner[i][k][2];
            *((DWORD*)(d + 3)) = colors ? colors[k] : color[i];
            d[4] = u[s_uv[i][k][0]];
            d[5] = v[s_uv[i][k][1]];
            d += CRAFT_VERT_FLOATS;
        }
        if (colors) colors += 4;
    }
    return (int)(d - data) / CRAFT_VERT_FLOATS;
}

int cube_tile(int w, int face)
{
    if (w == LEAVES_PLACED) w = LEAVES;
    if (w == CHEST_LOOT)    w = CHEST;
    if (w >= ITEM_PINE_LOG && w <= ITEM_MOSSY_COBBLE) w = item_places(w);
    if (block_kind(w) == FURNACE || block_kind(w) == CHEST)
    {
        static const unsigned char face_of[4] = { 0, 1, 4, 5 };
        int front = face == face_of[block_front(w)];
        if (block_kind(w) == CHEST) return front ? 161 : 13;
        return front ? (w >= FURNACE_LIT ? 68 : TILE_FURNACE_COLD) : face == 2 || face == 3 ? 70 : 69;
    }
    switch (w)
    {
    case PINE_WOOD:    return face == 2 || face == 3 ? 23 : 22;
    case BIRCH_WOOD:   return face == 2 || face == 3 ? 26 : 25;
    case PINE_LEAVES:  return 27;
    case BIRCH_LEAVES: return 28;
    case MOSSY_STONE:  return 29;
    case MOSSY_COBBLE: return 30;
    case BOOKSHELF:    return face == 2 || face == 3 ? 7 : 135;
    case PANEL:        return 134;
    case HAY:          return face == 2 || face == 3 ? 138 : 137;
    case THATCH:       return 139;
    case COMPOST:      return 140;
    case SANDSTONE:    return face == 2 || face == 3 ? 175 : 174;
    case CARVED_SANDSTONE: case STATUE: return face == 2 || face == 3 ? 175 : 208;
    case CLAY:         return 210;
    case MUD:          return 213;
    case SLATE:        return 214;
    }
    if (w >= BLOCK_WIDE)
    {
        /* Offsets into the sheet of the lost builders                      */
        static const unsigned char city[INLAID_FLOOR + 1 - BLACK_BRICK] = {
            0, 1, 2, 3, 4, 6, 7, 8, 9, 10, 11, 14, 15 };
        int level = face == 2 || face == 3;
        if (w <= CHECKER_FLOOR)
        {
            /* The beams are only at the sides                              */
            if (w == TIMBER_FRAME && level) return TILE_WIDE + PLASTER - PINE_PLANK;
            return TILE_WIDE + w - PINE_PLANK;
        }
        if (w >= STONE_FACE && w < WOKEN_FACE + 4)
        {
            static const unsigned char face_of[4] = { 0, 1, 4, 5 };
            if (face == face_of[block_front(w)]) return TILE_CITY + (w >= WOKEN_FACE ? 13 : 12);
            return TILE_CITY + 3;
        }
        if (level)
        {
            if (w == BLACK_PILLAR) return TILE_CITY + 5;
            if (w == BLACK_CARVED || w == BLACK_RUNES || w == SEALED_DOOR || w == WOKEN_DOOR)
                return TILE_CITY + 3;
        }
        return w <= INLAID_FLOOR ? TILE_CITY + city[w - BLACK_BRICK] : 0;
    }
    return blocks[w][face];
}

int make_box(float* data, int faces, float x, float y, float z,
    const unsigned char* lo, const unsigned char* hi,
    const unsigned short* tile, const DWORD* colors)
{
    /* Axes across and up the texture of each face                          */
    static const unsigned char across[6] = { 2, 2, 0, 0, 0, 0 };
    static const unsigned char up[6] = { 1, 1, 2, 2, 1, 1 };
    float  base[3];
    float* d = data;
    int    i, k, a;

    base[0] = x - 0.5f; base[1] = y - 0.5f; base[2] = z - 0.5f;
    for (i = 0; i < 6; i++)
    {
        float u0, v0, u1, v1;
        if (!(faces & (1 << i))) continue;
        atlas_uv(tile[i], &u0, &v0, &u1, &v1);
        if (tile[i] & TILE_FLIP) { float t = u0; u0 = u1; u1 = t; }
        for (k = 0; k < 4; k++)
        {
            float p[3];
            for (a = 0; a < 3; a++)
                p[a] = (float)(s_corner[i][k][a] > 0 ? hi[a] : lo[a]) * (1.0f / 16.0f);
            d[0] = base[0] + p[0];
            d[1] = base[1] + p[1];
            d[2] = base[2] + p[2];
            *((DWORD*)(d + 3)) = colors[i];
            d[4] = u0 + (u1 - u0) * p[across[i]];
            d[5] = v0 + (v1 - v0) * p[up[i]];
            d += CRAFT_VERT_FLOATS;
        }
    }
    return (int)(d - data) / CRAFT_VERT_FLOATS;
}

int make_plant(float* data, float x, float y, float z, float n,
    int w, int rotation, DWORD color)
{
    static const signed char side[4] = { -1, -1, 1, 1 };
    static const signed char up[4] = { -1, 1, 1, -1 };
    float  c = n * s_cos16[rotation & 15];
    float  s = n * s_cos16[(rotation + 12) & 15];
    float  u0, v0, u1, v1;
    float* d = data;
    int    q, k;

    atlas_uv(plant_tile(w), &u0, &v0, &u1, &v1);
    for (q = 0; q < 2; q++)
    {
        /* The second quad is the first one turned by 90 degrees            */
        float ax = q ? -s : c;
        float az = q ? c : s;
        for (k = 0; k < 4; k++)
        {
            d[0] = x + ax * (float)side[k];
            d[1] = y + n * (float)up[k];
            d[2] = z + az * (float)side[k];
            *((DWORD*)(d + 3)) = color;
            d[4] = side[k] < 0 ? u0 : u1;
            d[5] = up[k] < 0 ? v0 : v1;
            d += CRAFT_VERT_FLOATS;
        }
    }
    return 8;
}

/* 24 XYZ-only vertices for the block selection box                         */
void make_cube_wireframe(float* data, float x, float y, float z, float n)
{
    static const float positions[8][3] = {
        {-1,-1,-1},{-1,-1,+1},{-1,+1,-1},{-1,+1,+1},
        {+1,-1,-1},{+1,-1,+1},{+1,+1,-1},{+1,+1,+1}
    };
    static const int indices[24] = {
        0,1, 0,2, 0,4, 1,3,
        1,5, 2,3, 2,6, 3,7,
        4,5, 4,6, 5,7, 6,7
    };
    float* d = data;
    int i;
    for (i = 0; i < 24; i++)
    {
        int j = indices[i];
        *(d++) = x + n * positions[j][0];
        *(d++) = y + n * positions[j][1];
        *(d++) = z + n * positions[j][2];
    }
}

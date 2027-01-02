/*---------------------------------------------------------------------------
    XbCraft - map.cpp
    See map.h.
---------------------------------------------------------------------------*/

#include <xtl.h>
#include <d3dx8.h>
#include <string.h>
#include "chunks.h"
#include "cube.h"
#include "item.h"
#include "map.h"
#include "render.h"
#include "shape.h"
#include "util.h"
#include "voxel.h"

#define ROWS_PER_FRAME 4
#define UNKNOWN        0xFF181818
#define TILE_WATER     72

int g_map = MAP_FAR;

static IDirect3DTexture8* s_tex[2] = { NULL, NULL };
static int   s_shown = -1;              /* texture on screen, or -1         */
static int   s_at[2][3];                /* middle x, z, and blocks per texel */
static DWORD s_pixel[MAP_SCAN][MAP_SCAN];
static short s_height[MAP_SCAN];        /* of the row before this one       */
static int   s_row = -1;                /* next row to look up, or -1       */
static int   s_x, s_y, s_z, s_scale, s_cave;

int Map_Init(void)
{
    int i;
    Map_Free();
    for (i = 0; i < 2; i++)
        if (FAILED(D3DXCreateTexture(g_pd3dDevice, MAP_TEX, MAP_TEX, 1, 0,
            D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &s_tex[i]))) { s_tex[i] = NULL; Map_Free(); return 0; }
    return 1;
}

void Map_Free(void)
{
    int i;
    for (i = 0; i < 2; i++) if (s_tex[i]) { s_tex[i]->Release(); s_tex[i] = NULL; }
    s_shown = s_row = -1;
}

void Map_Clear(void) { s_shown = s_row = -1; }

static DWORD Shade(DWORD c, int percent)
{
    int r = (int)((c >> 16) & 0xFF) * percent / 100;
    int g = (int)((c >> 8) & 0xFF) * percent / 100;
    int b = (int)(c & 0xFF) * percent / 100;
    return 0xFF000000 | ((r > 255 ? 255 : r) << 16) | ((g > 255 ? 255 : g) << 8) | (b > 255 ? 255 : b);
}

static DWORD ColorOf(int w)
{
    if (is_water(w)) return g_tile_color[TILE_WATER];
    if (is_shape(w))
    {
        ShapeBox box[SHAPE_MAX];
        return Shape_Boxes(w, 0, box) ? g_tile_color[box[0].tile[2]] : UNKNOWN;
    }
    return g_tile_color[cube_tile(w, 2)];
}

static DWORD Surface(int x, int z, int* height)
{
    int y = Chunks_HighestBlock(x, z), above = Chunks_GetBlock(x, y + 1, z), n;
    if (is_water(above))
    {
        /* Deeper water is darker */
        for (n = 1; n < 8 && is_water(Chunks_GetBlock(x, y + 1 + n, z)); n++) {}
        *height = y + n;
        return Shade(ColorOf(above), 112 - n * 7);
    }
    *height = y;
    return ColorOf(Chunks_GetBlock(x, y, z));
}

/* The part of a cave that the player can know about                        */
static DWORD Cave(int x, int z, int* height)
{
    int dx = x - s_x, dz = z - s_z, y = s_y, n, w, sun, torch;
    *height = y;
    w = Chunks_GetBlock(x, y, z);
    if (is_obstacle(w) && !is_partial(w))
    {
        if (!is_obstacle(Chunks_GetBlock(x, y + 1, z))) { *height = y; }
        else return UNKNOWN;
    }
    Chunks_Light(x, *height + (is_obstacle(w) ? 1 : 0), z, &sun, &torch);
    if (!torch && !sun && dx * dx + dz * dz > 49) return UNKNOWN;
    if (is_obstacle(w)) return Shade(ColorOf(w), 110);
    for (n = 1; n < 6; n++)
    {
        w = Chunks_GetBlock(x, y - n, z);
        if (is_water(w) || is_obstacle(w)) { *height = y - n; return Shade(ColorOf(w), 104 - n * 9); }
    }
    return 0xFF000000;                      /* a drop                       */
}

static void Row(int row)
{
    int i, h;
    int z = s_z + (row - MAP_SCAN / 2) * s_scale;
    for (i = 0; i < MAP_SCAN; i++)
    {
        int   x = s_x + (i - MAP_SCAN / 2) * s_scale;
        DWORD c = UNKNOWN;
        h = 0;
        if (Chunks_IsLoaded(x, z))
        {
            c = s_cave ? Cave(x, z, &h) : Surface(x, z, &h);
            /* Slopes that face north catch the light                       */
            if (row && s_height[i] && !s_cave && c != UNKNOWN)
            {
                int step = h - s_height[i];
                if (step) c = Shade(c, step > 1 ? 122 : step > 0 ? 112 : step < -1 ? 74 : 86);
            }
        }
        s_height[i] = (short)h;
        s_pixel[row][i] = c;
    }
}

/* Textures in Xbox memory are stored in Z order                            */
static int Morton(int x, int y)
{
    int i, m = 0;
    for (i = 0; i < 6; i++) m |= ((x >> i) & 1) << (i * 2) | ((y >> i) & 1) << (i * 2 + 1);
    return m;
}

static void Upload(void)
{
    int            to = s_shown == 0 ? 1 : 0, x, y;
    D3DLOCKED_RECT lr;
    DWORD*         out;
    if (!s_tex[to] || FAILED(s_tex[to]->LockRect(0, &lr, NULL, 0))) return;
    out = (DWORD*)lr.pBits;
    for (y = 0; y < MAP_SCAN; y++)
        for (x = 0; x < MAP_SCAN; x++) out[Morton(x, y)] = s_pixel[y][x];
    s_tex[to]->UnlockRect(0);
    s_at[to][0] = s_x; s_at[to][1] = s_z; s_at[to][2] = s_scale;
    s_shown = to;
}

void Map_Update(float x, float y, float z, int underground)
{
    int n;
    if (g_map == MAP_OFF || !s_tex[0]) return;
    if (s_row < 0)
    {
        s_scale = underground ? 1 : g_map;
        s_x = FastRound(x); s_y = FastRound(y); s_z = FastRound(z);
        s_cave = underground;
        s_row = 0;
    }
    for (n = 0; n < ROWS_PER_FRAME && s_row < MAP_SCAN; n++) Row(s_row++);
    if (s_row >= MAP_SCAN) { Upload(); s_row = -1; }
}

IDirect3DTexture8* Map_Picture(float* cx, float* cz, int* scale)
{
    if (s_shown < 0) return NULL;
    *cx = (float)s_at[s_shown][0];
    *cz = (float)s_at[s_shown][1];
    *scale = s_at[s_shown][2];
    return s_tex[s_shown];
}

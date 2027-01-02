/*---------------------------------------------------------------------------
    XbCraft - voxel.cpp
    See voxel.h.
---------------------------------------------------------------------------*/

#include <xtl.h>
#include <string.h>
#include "chunks.h"
#include "cube.h"
#include "item.h"
#include "render.h"
#include "shape.h"
#include "voxel.h"

#define THICK   (0.5f / 16.0f)      /* half of one pixel                    */

typedef struct { float x, y, z; DWORD c; float u, v; } VoxelVert;
typedef struct { int first, quads; } Model;

unsigned short g_tile_mask[TILES][16];
DWORD g_tile_color[TILES];

static IDirect3DVertexBuffer8* s_vb = NULL;
static Model s_model[ID_TOP];

int Voxel_IsCube(int id) { return item_tile(id) < 0; }
int Voxel_Quads(int id) { return s_model[id].quads; }

static int Solid(int tile, int x, int y)
{
    if (x < 0 || y < 0 || x > 15 || y > 15) return 0;
    return (g_tile_mask[tile][y] >> x) & 1;
}

static void Put(VoxelVert* v, float x, float y, float z, DWORD c, float u, float w)
{
    v->x = x; v->y = y; v->z = z; v->c = c; v->u = u; v->v = w;
}

/* The rim of a flat icon: one quad for each straight run of outline pixels.
   Pass v = NULL to count.  Returns the number of quads.                    */
static int Rim(int tile, VoxelVert* v)
{
    /* Left, right, bottom, top */
    static const int   ox[4] = { -1, 1, 0, 0 }, oy[4] = { 0, 0, -1, 1 };
    static const DWORD shade[4] = { 0xFFB0B0B0, 0xFFB0B0B0, 0xFF808080, 0xFFFFFFFF };
    float u0, v0, u1, v1, px, py;
    int   side, a, b, start, n = 0;

    atlas_uv(tile, &u0, &v0, &u1, &v1);
    px = (u1 - u0) / 16.0f;
    py = (v1 - v0) / 16.0f;
    for (side = 0; side < 4; side++)
        for (a = 0; a < 16; a++)
            for (b = 0; b < 16; b++)
            {
                /* a is the column for the left and right sides, or else the
                   row.  b walks along it.                                  */
                #define EDGE(i) (side < 2 ? \
                    Solid(tile, a, i) && !Solid(tile, a + ox[side], i) : \
                    Solid(tile, i, a) && !Solid(tile, i, a + oy[side]))
                float at, lo, hi, mid;
                if (!EDGE(b)) continue;
                for (start = b; b < 15 && EDGE(b + 1); b++) {}
                #undef EDGE
                n++;
                if (!v) continue;
                at = (float)(a + (side & 1)) / 16.0f - 0.5f;
                lo = (float)start / 16.0f - 0.5f;
                hi = (float)(b + 1) / 16.0f - 0.5f;
                mid = ((float)a + 0.5f) * (side < 2 ? px : py);
                if (side < 2)
                {
                    float w0 = v0 + (float)start * py, w1 = v0 + (float)(b + 1) * py;
                    Put(v + 0, at, lo, -THICK, shade[side], u0 + mid, w0);
                    Put(v + 1, at, lo, THICK, shade[side], u0 + mid, w0);
                    Put(v + 2, at, hi, THICK, shade[side], u0 + mid, w1);
                    Put(v + 3, at, hi, -THICK, shade[side], u0 + mid, w1);
                }
                else
                {
                    float w0 = u0 + (float)start * px, w1 = u0 + (float)(b + 1) * px;
                    Put(v + 0, lo, at, -THICK, shade[side], w0, v0 + mid);
                    Put(v + 1, hi, at, -THICK, shade[side], w1, v0 + mid);
                    Put(v + 2, hi, at, THICK, shade[side], w1, v0 + mid);
                    Put(v + 3, lo, at, THICK, shade[side], w0, v0 + mid);
                }
                v += 4;
            }
    return n;
}

static void Flat(int tile, VoxelVert* v)
{
    float u0, v0, u1, v1, z;
    int   k;
    atlas_uv(tile, &u0, &v0, &u1, &v1);
    for (k = 0; k < 2; k++, v += 4)
    {
        z = k ? THICK : -THICK;
        Put(v + 0, -0.5f, -0.5f, z, 0xFFE8E8E8, u0, v0);
        Put(v + 1, 0.5f, -0.5f, z, 0xFFE8E8E8, u1, v0);
        Put(v + 2, 0.5f, 0.5f, z, 0xFFE8E8E8, u1, v1);
        Put(v + 3, -0.5f, 0.5f, z, 0xFFE8E8E8, u0, v1);
    }
    Rim(tile, v);
}

int Voxel_Build(void)
{
    VoxelVert cube[48];
    BYTE* p = NULL;
    int   id, n = 0;

    Voxel_Free();
    memset(s_model, 0, sizeof(s_model));
    for (id = 1; id < ID_TOP; id++)
    {
        int tile = item_tile(id);
        if (id == CLOUD || !is_item(id)) continue;
        s_model[id].first = n * 4;
        s_model[id].quads = tile >= 0 ? 2 + Rim(tile, NULL) :
            is_shape(id) ? Shape_Model(id, (float*)cube) / 4 : 6;
        n += s_model[id].quads;
    }
    if (FAILED(g_pd3dDevice->CreateVertexBuffer((UINT)n * 4 * sizeof(VoxelVert),
        0, CRAFT_FVF, D3DPOOL_DEFAULT, &s_vb)))
    {
        s_vb = NULL;
        return 0;
    }
    if (FAILED(s_vb->Lock(0, 0, &p, 0))) { Voxel_Free(); return 0; }
    for (id = 1; id < ID_TOP; id++)
    {
        /* Built on the stack first: buffer memory is slow to read, and
           make_cube() may not write in order                               */
        VoxelVert* v = (VoxelVert*)p + s_model[id].first;
        if (!s_model[id].quads) continue;
        if (item_tile(id) >= 0) { Flat(item_tile(id), v); continue; }
        if (is_shape(id)) Shape_Model(id, (float*)cube);
        else make_cube((float*)cube, FACE_ALL, 0.0f, 0.0f, 0.0f, 0.5f, id, NULL);
        memcpy(v, cube, s_model[id].quads * 4 * sizeof(VoxelVert));
    }
    s_vb->Unlock();
    return n;
}

void Voxel_Free(void)
{
    if (s_vb) { s_vb->Release(); s_vb = NULL; }
}

int Voxel_Begin(void)
{
    if (!s_vb) return 0;
    /* texture * face shade * light */
    g_pd3dDevice->SetVertexShader(CRAFT_FVF);
    g_pd3dDevice->SetStreamSource(0, s_vb, sizeof(VoxelVert));
    g_pd3dDevice->SetTexture(0, Chunks_GetAtlas());
    g_pd3dDevice->SetRenderState(D3DRS_ALPHATESTENABLE, TRUE);
    g_pd3dDevice->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_MAGFILTER, D3DTEXF_POINT);
    g_pd3dDevice->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_MODULATE);
    g_pd3dDevice->SetTextureStageState(1, D3DTSS_COLORARG1, D3DTA_CURRENT);
    g_pd3dDevice->SetTextureStageState(1, D3DTSS_COLORARG2, D3DTA_TFACTOR);
    g_pd3dDevice->SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
    g_pd3dDevice->SetTextureStageState(1, D3DTSS_ALPHAARG1, D3DTA_CURRENT);
    return 1;
}

void Voxel_Draw(int id, const float* m, DWORD light)
{
    D3DMATRIX world;
    if (id <= 0 || id >= ID_TOP || !s_model[id].quads) return;
    memcpy(&world, m, sizeof(world));
    g_pd3dDevice->SetRenderState(D3DRS_TEXTUREFACTOR, light);
    g_pd3dDevice->SetTransform(D3DTS_WORLD, &world);
    g_pd3dDevice->DrawPrimitive(D3DPT_QUADLIST, (UINT)s_model[id].first,
        (UINT)s_model[id].quads);
}

void Voxel_End(void)
{
    D3DMATRIX id;
    memset(&id, 0, sizeof(id));
    id._11 = id._22 = id._33 = id._44 = 1.0f;
    g_pd3dDevice->SetTransform(D3DTS_WORLD, &id);
    g_pd3dDevice->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
    g_pd3dDevice->SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
    g_pd3dDevice->SetRenderState(D3DRS_CULLMODE, D3DCULL_CW);
    g_pd3dDevice->SetTexture(0, NULL);
}

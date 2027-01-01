/*---------------------------------------------------------------------------
    XbCraft - font.cpp
    Text from a baked glyph atlas.  See font.h.
---------------------------------------------------------------------------*/

#include <xtl.h>
#include <d3dx8.h>
#include <math.h>
#include <stdlib.h>
#include "font.h"
#include "font_data.h"
#include "render.h"   /* g_pd3dDevice */

#define FONT_FVF   (D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1)
#define BATCH_MAX  128      /* glyphs per draw call                        */

typedef struct { float x, y, z, rhw; DWORD color; float u, v; } FontVert;

struct Font_s
{
    const short (*glyph)[7];
    float scale;
    float shadow;
};

static IDirect3DTexture8* s_atlas = NULL;
static FontVert           s_vert[BATCH_MAX * 4];
static int                s_count = 0;

/* One texture for every font, made on first use and kept */
static int LoadAtlas(void)
{
    D3DLOCKED_RECT lr;
    unsigned short* out;
    int i, k;

    if (s_atlas) return 1;
    if (FAILED(D3DXCreateTexture(g_pd3dDevice, FONT_ATLAS_W, FONT_ATLAS_H, 1, 0,
        D3DFMT_A4R4G4B4, D3DPOOL_DEFAULT, &s_atlas)))
    {
        s_atlas = NULL;
        return 0;
    }
    if (FAILED(s_atlas->LockRect(0, &lr, NULL, 0))) return 0;
    /* White, with coverage in alpha.  The data is already swizzled.        */
    out = (unsigned short*)lr.pBits;
    for (i = 0; i < FONT_ATLAS_W * FONT_ATLAS_H / 8; i++)
        for (k = 0; k < 8; k++)
            *out++ = (unsigned short)((((FONT_BITS[i] >> (k * 4)) & 15) << 12) | 0x0FFF);
    s_atlas->UnlockRect(0);
    return 1;
}

Font* Font_Load(const char* pszPath, unsigned uHeightPx)
{
    Font* f;
    int   i, best = 0;
    float want = (float)uHeightPx;
    (void)pszPath;

    if (!LoadAtlas()) return NULL;
    f = (Font*)malloc(sizeof(Font));
    if (!f) return NULL;
    /* The closest size, and the larger one if in doubt                     */
    for (i = 1; i < FONT_SIZES; i++)
        if (fabsf((float)FONT_CAP[i] - want) <= fabsf((float)FONT_CAP[best] - want))
            best = i;
    f->glyph = FONT_GLYPH + best * FONT_COUNT;
    f->scale = want / (float)FONT_CAP[best];
    if (f->scale > 0.92f && f->scale < 1.09f) f->scale = 1.0f;
    f->shadow = want < 12.0f ? 1.0f : (float)(int)(want / 12.0f + 0.5f);
    return f;
}

void Font_Free(Font* pFont)
{
    if (pFont) free(pFont);
}

static const short* Glyph(const Font* f, char c)
{
    int i = (unsigned char)c - FONT_FIRST;
    return f->glyph[(i < 0 || i >= FONT_COUNT) ? 0 : i];
}

static void Flush(void)
{
    if (!s_count) return;
    g_pd3dDevice->DrawPrimitiveUP(D3DPT_QUADLIST, (UINT)s_count, s_vert,
        sizeof(FontVert));
    s_count = 0;
}

static void Pass(const Font* f, const char* p, float x, float y, DWORD color)
{
    for (; *p; p++)
    {
        const short* g = Glyph(f, *p);
        if (g[2] > 0)
        {
            FontVert* v = s_vert + s_count * 4;
            float x0 = x + (float)g[4] * f->scale, y0 = y + (float)g[5] * f->scale;
            float x1, y1, u0, v0, u1, v1;
            int   i;
            /* Whole pixels keep 1:1 glyphs sharp.  Pixel centres are on
               whole coordinates, hence the half.                           */
            x0 = floorf(x0 + 0.5f) - 0.5f;
            y0 = floorf(y0 + 0.5f) - 0.5f;
            x1 = x0 + (float)g[2] * f->scale;
            y1 = y0 + (float)g[3] * f->scale;
            u0 = (float)g[0] / (float)FONT_ATLAS_W;
            v0 = (float)g[1] / (float)FONT_ATLAS_H;
            u1 = (float)(g[0] + g[2]) / (float)FONT_ATLAS_W;
            v1 = (float)(g[1] + g[3]) / (float)FONT_ATLAS_H;
            v[0].x = x0; v[0].y = y0; v[0].u = u0; v[0].v = v0;
            v[1].x = x1; v[1].y = y0; v[1].u = u1; v[1].v = v0;
            v[2].x = x1; v[2].y = y1; v[2].u = u1; v[2].v = v1;
            v[3].x = x0; v[3].y = y1; v[3].u = u0; v[3].v = v1;
            for (i = 0; i < 4; i++)
            {
                v[i].z = 0.0f;
                v[i].rhw = 1.0f;
                v[i].color = color;
            }
            if (++s_count == BATCH_MAX) Flush();
        }
        x += (float)g[6] * (1.0f / 16.0f) * f->scale;
    }
}

void Font_Draw(Font* pFont, const char* pszText, float x, float y, DWORD color)
{
    DWORD alpha = color >> 24;
    DWORD filter;

    if (!pFont || !pszText || !alpha) return;
    filter = pFont->scale == 1.0f ? D3DTEXF_POINT : D3DTEXF_LINEAR;

    /* Do not rely on what the caller drew last                             */
    g_pd3dDevice->SetTexture(0, s_atlas);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_DIFFUSE);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_MAGFILTER, filter);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_MINFILTER, filter);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_MIPFILTER, D3DTEXF_NONE);
    g_pd3dDevice->SetVertexShader(FONT_FVF);
    g_pd3dDevice->SetRenderState(D3DRS_ZENABLE, FALSE);
    g_pd3dDevice->SetRenderState(D3DRS_LIGHTING, FALSE);
    g_pd3dDevice->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
    g_pd3dDevice->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
    g_pd3dDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
    g_pd3dDevice->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
    g_pd3dDevice->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);

    Pass(pFont, pszText, x + pFont->shadow, y + pFont->shadow,
        (alpha * 200 / 255) << 24);
    Pass(pFont, pszText, x, y, color);
    Flush();

    g_pd3dDevice->SetTexture(0, NULL);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
    g_pd3dDevice->SetRenderState(D3DRS_ZENABLE, TRUE);
    g_pd3dDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
}

float Font_Width(Font* pFont, const char* pszText)
{
    int w = 0;
    if (!pFont || !pszText) return 0.0f;
    for (; *pszText; pszText++) w += Glyph(pFont, *pszText)[6];
    return (float)w * (1.0f / 16.0f) * pFont->scale;
}

float Font_Height(Font* pFont)
{
    return pFont ? (float)FONT_CAP[(pFont->glyph - FONT_GLYPH) / FONT_COUNT] *
        pFont->scale : 0.0f;
}

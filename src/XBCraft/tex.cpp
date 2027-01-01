/*---------------------------------------------------------------------------
    ScorchedXB - tex.cpp
    DDS texture loading, 2D quad rendering, and background preload cache.

    Preload system
    --------------
    Tex_PreloadQueue / Tex_PreloadStart / Tex_PreloadFinish hide disk I/O
    behind other startup work:

        Tex_PreloadQueue( "D:\\tex\\splash.dds" );
        Tex_PreloadQueue( "D:\\tex\\ui.dds"     );
        Tex_PreloadStart();                    // spawns background read thread
        ... other setup ...
        Tex_PreloadFinish();                   // waits; data already in RAM
        UI_Init();          // Tex_Load hits the cache -- D3D creation only,
                            // no disk I/O, no wait

    The background thread does only raw ReadFile into heap buffers (no D3D).
    Tex_Load calls D3DXCreateTextureFromFileInMemory on the main thread after
    the wait, which just parses the header and swizzles (~10ms vs ~500ms+).

    Fallback: if a path was not preloaded Tex_Load calls
    D3DXCreateTextureFromFile as before.

    Link: d3dx8.lib, xgraphics.lib
---------------------------------------------------------------------------*/

#include <xtl.h>
#include <d3dx8.h>
#include "tex.h"
#include "render.h"
#include <stdlib.h>
#include <string.h>

/* -------------------------------------------------------------------------
   Textured vertex
------------------------------------------------------------------------- */

#define TEX_FVF  ( D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1 )

typedef struct
{
    float x, y, z, rhw;
    DWORD color;
    float u, v;
} TexVert;

/* -------------------------------------------------------------------------
   Preload cache
------------------------------------------------------------------------- */

#define TEX_PRELOAD_MAX  8
#define TEX_PATH_MAX     64

typedef struct
{
    char  szPath[TEX_PATH_MAX];
    BYTE* pData;
    DWORD dwSize;
    int   bReady;
} TexPreloadSlot;

static TexPreloadSlot  s_cache[TEX_PRELOAD_MAX];
static int             s_nCacheCount = 0;
static HANDLE          s_hReadThread = NULL;

/* Simple string compare -- avoids pulling in strcmp */
static int PathEq(const char* a, const char* b)
{
    while (*a && *b && *a == *b) { a++; b++; }
    return *a == *b;
}

/* Background thread: raw file reads, no D3D */
static DWORD WINAPI PreloadThreadProc(LPVOID pParam)
{
    int   i;
    (void)pParam;

    for (i = 0; i < s_nCacheCount; i++)
    {
        HANDLE hFile;
        DWORD  dwSize, dwRead;

        hFile = CreateFile(s_cache[i].szPath, GENERIC_READ, FILE_SHARE_READ,
            NULL, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, NULL);
        if (hFile == INVALID_HANDLE_VALUE) continue;

        dwSize = GetFileSize(hFile, NULL);
        if (dwSize && dwSize != 0xFFFFFFFF)
        {
            s_cache[i].pData = (BYTE*)malloc(dwSize);
            if (s_cache[i].pData)
            {
                ReadFile(hFile, s_cache[i].pData, dwSize, &dwRead, NULL);
                s_cache[i].dwSize = dwRead;
                s_cache[i].bReady = 1;
            }
        }
        CloseHandle(hFile);
    }
    return 0;
}

/* -------------------------------------------------------------------------
   Preload public API
------------------------------------------------------------------------- */

void Tex_PreloadQueue(const char* pszPath)
{
    const char* src;
    char* dst;
    int         i;

    if (s_nCacheCount >= TEX_PRELOAD_MAX) return;

    i = s_nCacheCount++;
    dst = s_cache[i].szPath;
    src = pszPath;
    while (*src && (dst - s_cache[i].szPath) < TEX_PATH_MAX - 1)
        *dst++ = *src++;
    *dst = '\0';

    s_cache[i].pData = NULL;
    s_cache[i].dwSize = 0;
    s_cache[i].bReady = 0;
}

void Tex_PreloadStart(void)
{
    if (s_nCacheCount == 0) return;
    s_hReadThread = CreateThread(NULL, 0, PreloadThreadProc, NULL, 0, NULL);
    if (s_hReadThread)
        SetThreadPriority(s_hReadThread, THREAD_PRIORITY_BELOW_NORMAL);
}

void Tex_PreloadFinish(void)
{
    if (!s_hReadThread) return;
    WaitForSingleObject(s_hReadThread, INFINITE);
    CloseHandle(s_hReadThread);
    s_hReadThread = NULL;
}

/* -------------------------------------------------------------------------
   Tex_Load
   Checks the preload cache first.  On a hit, creates the texture from the
   in-memory DDS data (D3D only, no disk I/O) and frees the cache slot.
   Falls back to D3DXCreateTextureFromFile if not preloaded.
------------------------------------------------------------------------- */


/* Create a texture from a DDS file in memory.  A DXT1 file with power-of-two
   sides is copied straight into the texture.  D3DX handles anything else, but
   it is slow: it rescales the image to power-of-two sides, builds mipmaps,
   and compresses it all again on the CPU.                                  */
static IDirect3DTexture8* CreateFromDDS(const BYTE* pData, DWORD dwSize)
{
    IDirect3DTexture8* pTex = NULL;
    D3DLOCKED_RECT     lr;
    DWORD              w, h, row, y;

    if (dwSize > 128 && pData[0] == 'D' && pData[1] == 'D' && pData[2] == 'S' &&
        pData[84] == 'D' && pData[85] == 'X' && pData[86] == 'T' && pData[87] == '1')
    {
        memcpy(&h, pData + 12, 4);
        memcpy(&w, pData + 16, 4);
        row = w * 2;                    /* 8 bytes per 4x4 block            */
        if (w >= 4 && h >= 4 && w <= 2048 && h <= 2048 &&
            (w & (w - 1)) == 0 && (h & (h - 1)) == 0 &&
            dwSize >= 128 + row * (h / 4) &&
            SUCCEEDED(D3DXCreateTexture(g_pd3dDevice, w, h, 1, 0,
                D3DFMT_DXT1, D3DPOOL_DEFAULT, &pTex)))
        {
            if (SUCCEEDED(pTex->LockRect(0, &lr, NULL, 0)))
            {
                for (y = 0; y < h / 4; y++)
                    memcpy((BYTE*)lr.pBits + y * lr.Pitch,
                        pData + 128 + y * row, row);
                pTex->UnlockRect(0);
                return pTex;
            }
            pTex->Release();
            pTex = NULL;
        }
    }
    D3DXCreateTextureFromFileInMemory(g_pd3dDevice, pData, dwSize, &pTex);
    return pTex;
}

IDirect3DTexture8* Tex_Load(const char* pszPath)
{
    IDirect3DTexture8* pTex = NULL;
    HANDLE             hFile;
    BYTE*              pData = NULL;
    DWORD              dwSize, dwRead = 0;
    int                i;

    for (i = 0; i < s_nCacheCount; i++)
    {
        if (!s_cache[i].bReady || !PathEq(s_cache[i].szPath, pszPath)) continue;
        pTex = CreateFromDDS(s_cache[i].pData, s_cache[i].dwSize);
        free(s_cache[i].pData);
        s_cache[i].pData = NULL;
        s_cache[i].bReady = 0;
        return pTex;
    }

    /* Not preloaded -- synchronous fallback */
    hFile = CreateFile(pszPath, GENERIC_READ, FILE_SHARE_READ,
        NULL, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, NULL);
    if (hFile == INVALID_HANDLE_VALUE) return NULL;
    dwSize = GetFileSize(hFile, NULL);
    if (dwSize && dwSize != 0xFFFFFFFF) pData = (BYTE*)malloc(dwSize);
    if (pData && ReadFile(hFile, pData, dwSize, &dwRead, NULL) && dwRead == dwSize)
        pTex = CreateFromDDS(pData, dwSize);
    CloseHandle(hFile);
    if (pData) free(pData);
    return pTex;
}

/* -------------------------------------------------------------------------
   Tex_Free
------------------------------------------------------------------------- */

void Tex_Free(IDirect3DTexture8* pTex)
{
    if (pTex) pTex->Release();
}

/* -------------------------------------------------------------------------
   Render state helpers
------------------------------------------------------------------------- */

static void SetTexStates(IDirect3DTexture8* pTex)
{
    g_pd3dDevice->SetVertexShader(TEX_FVF);
    g_pd3dDevice->SetTexture(0, pTex);

    g_pd3dDevice->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);

    g_pd3dDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
    g_pd3dDevice->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
    g_pd3dDevice->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
    g_pd3dDevice->SetRenderState(D3DRS_ZENABLE, FALSE);
    g_pd3dDevice->SetRenderState(D3DRS_LIGHTING, FALSE);
    g_pd3dDevice->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
}

static void RestoreTexStates(void)
{
    g_pd3dDevice->SetTexture(0, NULL);
    g_pd3dDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
    g_pd3dDevice->SetRenderState(D3DRS_ZENABLE, TRUE);
}

static void DrawQuad(float x, float y, float w, float h,
    float u0, float v0, float u1, float v1,
    DWORD dwColor)
{
    TexVert v[4];

    v[0].x = x;   v[0].y = y;   v[0].z = 0.f; v[0].rhw = 1.f; v[0].color = dwColor; v[0].u = u0; v[0].v = v0;
    v[1].x = x + w; v[1].y = y;   v[1].z = 0.f; v[1].rhw = 1.f; v[1].color = dwColor; v[1].u = u1; v[1].v = v0;
    v[2].x = x;   v[2].y = y + h; v[2].z = 0.f; v[2].rhw = 1.f; v[2].color = dwColor; v[2].u = u0; v[2].v = v1;
    v[3].x = x + w; v[3].y = y + h; v[3].z = 0.f; v[3].rhw = 1.f; v[3].color = dwColor; v[3].u = u1; v[3].v = v1;

    g_pd3dDevice->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, v, sizeof(TexVert));
}

/* -------------------------------------------------------------------------
   Public draw API
------------------------------------------------------------------------- */

void Tex_DrawFullscreen(IDirect3DTexture8* pTex, DWORD dwColor)
{
    if (!pTex) return;
    SetTexStates(pTex);
    DrawQuad(0.f, 0.f, (float)g_dwDisplayW, (float)g_dwDisplayH,
        0.f, 0.f, 1.f, 1.f, dwColor);
    RestoreTexStates();
}

void Tex_DrawRect(IDirect3DTexture8* pTex,
    float x, float y, float w, float h,
    DWORD dwColor)
{
    if (!pTex) return;
    SetTexStates(pTex);
    DrawQuad(x, y, w, h, 0.f, 0.f, 1.f, 1.f, dwColor);
    RestoreTexStates();
}
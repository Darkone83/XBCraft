/*---------------------------------------------------------------------------
    CraftXB - render.cpp
    D3D8 device creation and frame control.

    Based on the ScorchedXB / XbJazz render pattern:
      - Direct3DCreate8() then Direct3D_CreateDevice() free functions
      - D3DFMT_X8R8G8B8 backbuffer
      - D3DFMT_D24S8 depth buffer (16 bits is too coarse with a near plane
        of 0.1 blocks)
      - D3DPRESENT_INTERVAL_ONE (vsync 60fps)
      - XGetVideoFlags() progressive/widescreen detection
      - 2x multisampling, as in the EOS loader
      - Fallback to plain 480i if requested mode fails

    Fixed-function world render states are set once after device creation
    and never changed during normal rendering:
      - D3DRS_LIGHTING     FALSE  -- vertex diffuse is baked, not computed
      - D3DRS_ZENABLE       TRUE  -- depth test always on for 3D
      - D3DRS_ZWRITEENABLE  TRUE  -- write depth for opaque geometry
      - D3DRS_CULLMODE      CCW   -- standard backface cull
      - D3DRS_DITHERENABLE  TRUE  -- smooths color banding

    BeginFrame clears both TARGET and ZBUFFER every frame.
---------------------------------------------------------------------------*/

#include <xtl.h>
#include "render.h"
#include "config.h"
#include "trace.h"

/* --- exported globals ---------------------------------------------------- */

IDirect3DDevice8* g_pd3dDevice = NULL;
LPDIRECTSOUND     g_pDS = NULL;
DWORD             g_dwDisplayW = 640;
DWORD             g_dwDisplayH = 480;

int g_video_res = VIDEO_AUTO;
int g_video_aa = 0;

static int         s_samples = 1;
static const char* s_mode = "480i";
static int         s_bootRes, s_bootAa;

int         Render_Samples(void) { return s_samples; }
const char* Render_ModeName(void) { return s_mode; }

int Render_NeedsRestart(void)
{
    return g_video_res != s_bootRes || g_video_aa != s_bootAa;
}

/* --- internal: resolve display mode -------------------------------------
   As in EOS and DarkDash.  A standard-definition display must be asked for
   with D3DPRESENTFLAG_INTERLACED, or device creation can fail on a 1.6.     */

static DWORD SetupDisplayMode(void)
{
    DWORD vid = XGetVideoFlags();

    g_dwDisplayW = 640;
    g_dwDisplayH = 480;
    if ((vid & XC_VIDEO_FLAGS_HDTV_720p) && g_video_res != VIDEO_480)
    {
        g_dwDisplayW = 1280;
        g_dwDisplayH = 720;
        s_mode = "720p";
        return D3DPRESENTFLAG_PROGRESSIVE | D3DPRESENTFLAG_WIDESCREEN;
    }
    if (vid & XC_VIDEO_FLAGS_HDTV_480p)
    {
        s_mode = "480p";
        return D3DPRESENTFLAG_PROGRESSIVE;
    }
    s_mode = "480i";
    return D3DPRESENTFLAG_INTERLACED;
}

/* Multisampling falls back to none at the same resolution.  It also falls
   back when it would leave too little memory for the world.                */
static HRESULT CreateDevice(D3DPRESENT_PARAMETERS* pp, int aa)
{
    MEMORYSTATUS ms;
    HRESULT hr;

    s_samples = 1;
    if (aa)
    {
        pp->MultiSampleType = D3DMULTISAMPLE_2_SAMPLES_MULTISAMPLE_LINEAR;
        hr = Direct3D_CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, NULL,
            D3DCREATE_HARDWARE_VERTEXPROCESSING, pp, &g_pd3dDevice);
        if (SUCCEEDED(hr) && g_pd3dDevice)
        {
            GlobalMemoryStatus(&ms);
            if (ms.dwAvailPhys >= VIDEO_MIN_FREE)
            {
                s_samples = 2;
                return hr;
            }
        }
        if (g_pd3dDevice) { g_pd3dDevice->Release(); g_pd3dDevice = NULL; }
    }
    pp->MultiSampleType = D3DMULTISAMPLE_NONE;
    return Direct3D_CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, NULL,
        D3DCREATE_HARDWARE_VERTEXPROCESSING, pp, &g_pd3dDevice);
}

/* --- internal: set permanent fixed-function render states --------------- */

static void SetWorldRenderStates(void)
{
    /* Lighting off -- vertex diffuse color carries all shading.
       Without this D3D would compute per-vertex lighting and stomp
       the baked AO / face brightness we put into the vertex color. */
    g_pd3dDevice->SetRenderState(D3DRS_LIGHTING, FALSE);

    /* Depth buffer -- always on for 3D world rendering */
    g_pd3dDevice->SetRenderState(D3DRS_ZENABLE, TRUE);
    g_pd3dDevice->SetRenderState(D3DRS_ZWRITEENABLE, TRUE);
    g_pd3dDevice->SetRenderState(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);

    /* Backface culling -- CCW winding from cube.c */
    g_pd3dDevice->SetRenderState(D3DRS_CULLMODE, D3DCULL_CW);

    /* Dither -- smooths colour banding */
    g_pd3dDevice->SetRenderState(D3DRS_DITHERENABLE, TRUE);

    /* Alpha test -- discard magenta (1,0,1) transparent pixels in atlas.
       Craft uses solid magenta as the transparency key colour. */
    g_pd3dDevice->SetRenderState(D3DRS_ALPHATESTENABLE, TRUE);
    g_pd3dDevice->SetRenderState(D3DRS_ALPHAREF, 0x80);
    g_pd3dDevice->SetRenderState(D3DRS_ALPHAFUNC, D3DCMP_GREATER);

    /* Texture stage 0 -- modulate atlas colour by vertex diffuse.
       This applies the baked AO / face brightness to the texture. */
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);

    /* Stage 1 off */
    g_pd3dDevice->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
    g_pd3dDevice->SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);

    /* Texture filtering -- bilinear on atlas */
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);
}

/* --- public functions ---------------------------------------------------- */

HRESULT Render_Init(void)
{
    D3DPRESENT_PARAMETERS pp;
    DWORD   dwPresentFlags;
    HRESULT hr;

    dwPresentFlags = SetupDisplayMode();

    ZeroMemory(&pp, sizeof(pp));
    pp.BackBufferWidth = g_dwDisplayW;
    pp.BackBufferHeight = g_dwDisplayH;
    pp.BackBufferFormat = D3DFMT_X8R8G8B8;
    pp.BackBufferCount = 1;
    pp.MultiSampleType = D3DMULTISAMPLE_NONE;
    pp.SwapEffect = D3DSWAPEFFECT_DISCARD;
    pp.EnableAutoDepthStencil = TRUE;
    pp.AutoDepthStencilFormat = D3DFMT_D24S8;
    pp.FullScreen_PresentationInterval = D3DPRESENT_INTERVAL_ONE;
    pp.Flags = dwPresentFlags;

    Direct3DCreate8(D3D_SDK_VERSION);

    s_bootRes = g_video_res;
    s_bootAa = g_video_aa;
    hr = CreateDevice(&pp, g_video_aa);

    /* Fallback: plain 480i if the requested mode failed */
    if (FAILED(hr))
    {
        g_dwDisplayW = 640;
        g_dwDisplayH = 480;

        pp.BackBufferWidth = 640;
        pp.BackBufferHeight = 480;
        pp.Flags = D3DPRESENTFLAG_INTERLACED;
        s_mode = "480i";
        hr = CreateDevice(&pp, 0);
    }

    if (FAILED(hr))
        return hr;

    /* Set permanent fixed-function world render states */
    SetWorldRenderStates();
    g_pd3dDevice->SetRenderState(D3DRS_MULTISAMPLEANTIALIAS, TRUE);

    /* DirectSound -- required before any audio */
    DirectSoundCreate(NULL, &g_pDS, NULL);

    return S_OK;
}

void Render_Shutdown(void)
{
    if (g_pd3dDevice) { g_pd3dDevice->Release(); g_pd3dDevice = NULL; }
    if (g_pDS) { g_pDS->Release();         g_pDS = NULL; }
}

void Render_BeginFrame(D3DCOLOR clearColor)
{
    g_pd3dDevice->Clear(
        0, NULL,
        D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER | D3DCLEAR_STENCIL,
        clearColor, 1.0f, 0);

    g_pd3dDevice->BeginScene();
}

void Render_EndFrame(void)
{
    Trace_Phase(TRACE_MAIN, "Present");
    g_pd3dDevice->EndScene();
    g_pd3dDevice->Present(NULL, NULL, NULL, NULL);
    Trace_Phase(TRACE_MAIN, "after Present");
}

void Render_SetFog(float fStart, float fEnd, D3DCOLOR color)
{
    /* Linear table fog -- applied per-pixel based on depth.
       fStart and fEnd are in world units (blocks).
       Call once after Render_Init; call again to retune at runtime. */
    DWORD dwStart = *(DWORD*)&fStart;
    DWORD dwEnd = *(DWORD*)&fEnd;

    g_pd3dDevice->SetRenderState(D3DRS_FOGENABLE, TRUE);
    g_pd3dDevice->SetRenderState(D3DRS_FOGTABLEMODE, D3DFOG_LINEAR);
    g_pd3dDevice->SetRenderState(D3DRS_FOGSTART, dwStart);
    g_pd3dDevice->SetRenderState(D3DRS_FOGEND, dwEnd);
    g_pd3dDevice->SetRenderState(D3DRS_FOGCOLOR, color);
}
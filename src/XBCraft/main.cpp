/*---------------------------------------------------------------------------
    CraftXB - main.cpp
    Xbox entry point, game state machine, main loop.

    Modelled directly on the ScorchedXB main.cpp pattern.

    State flow:
        STATE_TITLE    Black screen, title music, wait for A or START.
        STATE_LOADING  Draw one loading frame, then Chunks_RebuildAll().
        STATE_PLAY     In-game world loop.
        STATE_SHUTDOWN Cleanup.

    Fade system:
        FADE_OUT  black quad alpha 0->255 over FADE_MS milliseconds.
        FADE_IN   black quad alpha 255->0 over FADE_MS milliseconds.
        State_Enter is called at full-black so the swap is invisible.
        Input is blocked during any active fade.
---------------------------------------------------------------------------*/

#include <xtl.h>
#include <d3dx8.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "config.h"
#include "render.h"
#include "input.h"
#include "audio.h"
#include "tex.h"
#include "font.h"
#include "chunks.h"
#include "cube.h"
#include "item.h"
#include "matrix.h"
#include "util.h"
#include "db.h"
#include "menu.h"
#include "chunkcache.h"
#include "game.h"
#include "survival.h"
#include "hud.h"
#include "world.h"
#include "stream.h"
#include "trace.h"
#include "mob.h"
#include "mobdef.h"
#include "drops.h"
#include "sound.h"
#include "shape.h"
#include "water.h"
#include "grow.h"
#include "fire.h"
#include "map.h"
#include "upgrade.h"
#include "chest.h"
#include "slot.h"
#include "smelt.h"
#include "weather.h"
#include "ruins.h"
#include "sonar.h"
#include "ambient.h"

/* =========================================================================
   Loading screen -- shown while heavy assets load.
   Matches the ScorchedXB pattern exactly.
========================================================================= */

static int s_world_seed = WORLD_SEED;
static int s_world_gen = WORLD_GEN_LATEST;  /* saved in mode.dat            */
static int s_load_weather = 0, s_load_weather_left = 0;
static int s_world_upgraded = 0;            /* made by an older version     */
static int s_loading_resume = 0;
static int s_loading_saved_label = 0;
static int s_loading_phase_base = 0;
static int s_loading_phase_range = 100;

static void LoadingProgress(int done, int total)
{

    /* Font_Load BEFORE BeginFrame -- font engine uses shared state,
       loading inside BeginScene corrupts any cached font pointers.       */
    float  u = (float)g_dwDisplayH / 480.f;
    Font* pFont = Font_Load(NULL, (unsigned)(13.f * u + 0.5f));
    float  w = (float)g_dwDisplayW;
    float  h = (float)g_dwDisplayH;
    float  bw = w * 0.6f;
    float  bh = 14.f * u;
    float  bx = (w - bw) * 0.5f;
    float  by = h * 0.5f + 20.f;
    float  fill = (total > 0) ? bw * (float)done / (float)total : 0.f;
    typedef struct { float x, y, z, rhw; DWORD c; } FV;
    FV bg[4] = {
        {bx,      by,    1.f,1.f, 0xFF333333},
        {bx + bw,   by,    1.f,1.f, 0xFF333333},
        {bx,      by + bh, 1.f,1.f, 0xFF333333},
        {bx + bw,   by + bh, 1.f,1.f, 0xFF333333}
    };
    FV fg[4] = {
        {bx,      by,    1.f,1.f, 0xFF00AA00},
        {bx + fill, by,    1.f,1.f, 0xFF00AA00},
        {bx,      by + bh, 1.f,1.f, 0xFF00AA00},
        {bx + fill, by + bh, 1.f,1.f, 0xFF00AA00}
    };

    Trace_Beat();
    Trace_Phase(TRACE_MAIN, "loading the world");
    Render_BeginFrame(0xFF000000);

    g_pd3dDevice->SetTexture(0, NULL);
    g_pd3dDevice->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
    g_pd3dDevice->SetRenderState(D3DRS_FOGENABLE, FALSE);
    g_pd3dDevice->SetRenderState(D3DRS_ZENABLE, FALSE);
    g_pd3dDevice->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
    g_pd3dDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_DIFFUSE);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_DIFFUSE);
    g_pd3dDevice->SetVertexShader(D3DFVF_XYZRHW | D3DFVF_DIFFUSE);
    g_pd3dDevice->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, bg, sizeof(FV));
    if (fill > 0.f)
        g_pd3dDevice->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, fg, sizeof(FV));
    g_pd3dDevice->SetRenderState(D3DRS_ZENABLE, TRUE);
    g_pd3dDevice->SetRenderState(D3DRS_ALPHATESTENABLE, TRUE);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);

    if (pFont)
    {
        const char* msg = s_loading_saved_label ? "Loading saved world..." : "Creating world...";
        float tw = Font_Width(pFont, msg);
        Font_Draw(pFont, msg,
            (w - tw) * 0.5f, h * 0.5f - 8.f * u, 0xFFFFFFFF);
    }

    Render_EndFrame();

    /* Font_Free AFTER EndFrame                                            */
    if (pFont) Font_Free(pFont);
}

static void LoadingProgressPhase(int done, int total)
{
    int scaled;
    if (total <= 0) total = 1;
    if (done < 0) done = 0;
    if (done > total) done = total;
    scaled = s_loading_phase_base +
        (int)((long)s_loading_phase_range * (long)done / (long)total);
    LoadingProgress(scaled, 100);
}

static void LoadingSetPhase(int base, int range)
{
    s_loading_phase_base = base;
    s_loading_phase_range = range;
}

static void ShowLoadingScreen(void)
{
    Font* pFont = Font_Load(NULL, 13 * g_dwDisplayH / 480);   /* before BeginFrame           */
    float  tw;

    Render_BeginFrame(0xFF000000);
    if (pFont)
    {
        tw = Font_Width(pFont, "Loading...");
        Font_Draw(pFont, "Loading...",
            ((float)g_dwDisplayW - tw) * 0.5f,
            (float)g_dwDisplayH * 0.5f - 14.f,
            0xFFFFFFFF);
    }
    Render_EndFrame();

    if (pFont) Font_Free(pFont);          /* after EndFrame              */
}

static void ShowSavedWorldLoadingScreen(void)
{
    /* Cold-boot resume can immediately enter blocking chunk IO/rebuild work.
       Present the message twice with a tiny delay so the Xbox has a real
       scanout frame before the loader owns the CPU.  This intentionally has
       no progress bar; saved-world loading is a simple blocking message. */
    int i;

    for (i = 0; i < 2; i++)
    {
        Font* pFont = Font_Load(NULL, 13 * g_dwDisplayH / 480);
        float tw;

        Render_BeginFrame(0xFF000000);

        g_pd3dDevice->SetTexture(0, NULL);
        g_pd3dDevice->SetRenderState(D3DRS_ZENABLE, FALSE);
        g_pd3dDevice->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
        g_pd3dDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);

        if (pFont)
        {
            tw = Font_Width(pFont, "Loading saved world...");
            Font_Draw(pFont, "Loading saved world...",
                ((float)g_dwDisplayW - tw) * 0.5f,
                (float)g_dwDisplayH * 0.5f - 14.f,
                0xFFFFFFFF);
        }

        g_pd3dDevice->SetRenderState(D3DRS_ZENABLE, TRUE);
        g_pd3dDevice->SetRenderState(D3DRS_ALPHATESTENABLE, TRUE);

        Render_EndFrame();

        if (pFont) Font_Free(pFont);
        Sleep(33);
    }
}

/* =========================================================================
   Title texture -- loaded once, fullscreen quad scaled to display size.
   title.dds is authored at 480p (640x480); we stretch to fill whatever
   resolution is active via g_dwDisplayW / g_dwDisplayH.
========================================================================= */

static IDirect3DTexture8* s_pTitleTex = NULL;

static void TitleTex_Load(void)
{
    if (!s_pTitleTex)
        s_pTitleTex = Tex_Load("D:\\tex\\title.dds");
}

static void TitleTex_Free(void)
{
    if (s_pTitleTex) { Tex_Free(s_pTitleTex); s_pTitleTex = NULL; }
}

static void TitleTex_Draw(void)
{
    Tex_DrawFullscreen(s_pTitleTex, 0xFFFFFFFF);
}

/* =========================================================================
   Game state
========================================================================= */

typedef enum
{
    STATE_TITLE = 0,
    STATE_MAIN_MENU,
    STATE_WORLDS,       /* save slots, and the setup of a new world        */
    STATE_SETTINGS,
    STATE_HELP,
    STATE_LOADING,
    STATE_PLAY,
    STATE_PAUSED,
    STATE_INVENTORY,    /* survival inventory and crafting                 */
    STATE_CHEST,        /* chest next to the inventory                     */
    STATE_FURNACE,      /* the same for a furnace                          */
    STATE_DEAD,         /* survival death screen                           */
    STATE_GUIDE,        /* recipe guide, opened from the help screen       */
    STATE_SHUTDOWN
} GameState;

/* Game mode -- persisted in mode.dat                                      */
int g_game_mode = MODE_CREATIVE;

static GameState s_eState = STATE_TITLE;
static GameState s_ePrevState = STATE_TITLE;
static WORD      s_wPrevBtns = 0;
static WORD      s_wPrevBtns_last = 0;  /* for START edge detect in play loop */
static int       s_bFirstLoad = 1;

/* =========================================================================
   Fade system  (copied from ScorchedXB)
========================================================================= */

#define FADE_MS  350u

static int s_trace_frames = 0;      /* log this many frames after a switch  */

typedef enum { FADE_NONE = 0, FADE_OUT, FADE_IN } FadeMode;

static FadeMode  s_eFade = FADE_NONE;
static DWORD     s_dwFadeStart = 0;
static GameState s_eFadeTarget = STATE_TITLE;

static void DrawFadeOverlay(BYTE nAlpha)
{
    typedef struct { float x, y, z, rhw; DWORD c; } FV;
    float w = (float)g_dwDisplayW;
    float h = (float)g_dwDisplayH;
    DWORD c = ((DWORD)nAlpha << 24);
    FV    v[4];

    v[0].x = 0.f; v[0].y = 0.f; v[0].z = 0.f; v[0].rhw = 1.f; v[0].c = c;
    v[1].x = w;   v[1].y = 0.f; v[1].z = 0.f; v[1].rhw = 1.f; v[1].c = c;
    v[2].x = 0.f; v[2].y = h;   v[2].z = 0.f; v[2].rhw = 1.f; v[2].c = c;
    v[3].x = w;   v[3].y = h;   v[3].z = 0.f; v[3].rhw = 1.f; v[3].c = c;

    g_pd3dDevice->SetVertexShader(D3DFVF_XYZRHW | D3DFVF_DIFFUSE);
    g_pd3dDevice->SetTexture(0, NULL);
    /* Screen quads are clockwise, so world culling would discard them     */
    g_pd3dDevice->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
    g_pd3dDevice->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
    g_pd3dDevice->SetRenderState(D3DRS_FOGENABLE, FALSE);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_DIFFUSE);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG2);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
    g_pd3dDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
    g_pd3dDevice->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
    g_pd3dDevice->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
    g_pd3dDevice->SetRenderState(D3DRS_ZENABLE, FALSE);
    g_pd3dDevice->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, v, sizeof(FV));
    g_pd3dDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
    g_pd3dDevice->SetRenderState(D3DRS_ZENABLE, TRUE);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
}

static void StartFadeOut(GameState eTarget)
{
    if (s_eFade != FADE_NONE) return;
    s_eFade = FADE_OUT;
    s_dwFadeStart = GetTickCount();
    s_eFadeTarget = eTarget;
}

static void State_Enter(GameState eNew);
static void SaveCurrentGameState(void);
static void SaveEverything(void);
static void LoadGameMode(void);

static void FadeUpdate(void)
{
    DWORD elapsed = GetTickCount() - s_dwFadeStart;
    if (s_eFade == FADE_NONE) return;

    if (s_eFade == FADE_OUT && elapsed >= FADE_MS)
    {
        Trace_Phase(TRACE_MAIN, "State_Enter");
        State_Enter(s_eFadeTarget);
        Trace("state entered");
        s_trace_frames = 3;
        /* STATE_LOADING draws its own frames -- no fade-in overlay     */
        if (s_eFadeTarget == STATE_LOADING)
        {
            s_eFade = FADE_NONE;
        }
        else
        {
            s_eFade = FADE_IN;
            s_dwFadeStart = GetTickCount();
        }
    }
    else if (s_eFade == FADE_IN && elapsed >= FADE_MS)
    {
        s_eFade = FADE_NONE;
    }
}

static void FadeDraw(void)
{
    DWORD elapsed;
    BYTE  alpha;
    if (s_eFade == FADE_NONE) return;
    elapsed = GetTickCount() - s_dwFadeStart;
    if (elapsed > FADE_MS) elapsed = FADE_MS;
    alpha = (s_eFade == FADE_OUT)
        ? (BYTE)(elapsed * 255u / FADE_MS)
        : (BYTE)((FADE_MS - elapsed) * 255u / FADE_MS);
    DrawFadeOverlay(alpha);
}

/* =========================================================================
   Player
========================================================================= */

#define PLAYER_HEIGHT  1.625f
/* The eyes are EYE_HEIGHT above the feet, or lower under something solid: see
   UpdateEye().  s_eye_up is from s_player.y.                               */
#define EYE_HEIGHT     1.5f
#define EYE_UP         (EYE_HEIGHT - FEET_BELOW)
#define EYE_ROOM       0.2f    /* to a ceiling, so as not to look through it */
#define EYE_RISE       4.0f    /* blocks per second, back up                */
#define EYE_OFFSET     (-s_eye_up)
static float s_eye_up = 0.25f;
#define REACH_DIST     8.0f
#define SURVIVAL_REACH 5.0f
#define MOB_REACH      4.0f    /* reach for hitting mobs            */
#define MAX_DT         0.1f
#define LOOK_YAW       2.4f
#define LOOK_PITCH     2.0f
#define STICK_DEAD     0.15f   /* analog deadzone (normalised 0..1) */
#define LOOK_DEAD      0.20f   /* look stick deadzone, rescaled to 0 */
#define LOOK_LINEAR    0.25f   /* rest of the response is quadratic  */
#define LOOK_MINING    0.55f   /* look speed while mining a block    */
/* Physics -- identical to original Craft so feel matches exactly   */
#define DY_GRAVITY     25.0f   /* fall accel per second             */
#define DY_MAX        250.0f   /* terminal fall velocity            */
#define DY_JUMP        8.0f    /* upward dy impulse on jump         */
#define DY_SHORE       8.6f    /* out of the water onto a block     */
/* =========================================================================
   Sky backdrop -- drawn before world geometry
========================================================================= */

/* Sky_Draw -- gradient from horizon to zenith, no texture.
   No Z write, so the world renders cleanly on top.                   */
#define SKY_BLEND  0.7f     /* radians from horizon colour to zenith  */
static D3DCOLOR SkyColor(float daylight); /* forward declaration */
static D3DCOLOR SkyHorizon(float daylight); /* forward declaration */
static void Sky_Draw(float daylight, float ry, float fov)
{
    typedef struct { float x, y, z, rhw; DWORD c; } FV;
    float    w = (float)g_dwDisplayW;
    float    h = (float)g_dwDisplayH;
    D3DCOLOR zenith = SkyColor(daylight);
    D3DCOLOR horizon = SkyHorizon(daylight);
    float    px = h * 0.5f / tanf(fov * PI / 360.0f);   /* pixels per unit slope */
    float    hy, ty;
    FV       v[8];
    int      i;

    /* The horizon follows the camera pitch, so the fogged edge of the world
       always meets the sky colour that it fades to.  The gradient spans
       SKY_BLEND radians above it.                                         */
    hy = (ry > 1.4f) ? 1.0e6f : (ry < -1.4f) ? -1.0e6f : h * 0.5f + px * tanf(ry);
    ty = (ry - SKY_BLEND < -1.4f) ? -1.0e6f : h * 0.5f + px * tanf(ry - SKY_BLEND);
    if (hy > 4.0f * h)  hy = 4.0f * h;
    if (hy < -4.0f * h) hy = -4.0f * h;
    if (ty > hy)        ty = hy;
    if (ty < hy - 4.0f * h) ty = hy - 4.0f * h;

    /* Strip: zenith band, gradient, horizon band                          */
    v[0].y = v[1].y = (ty < 0.f) ? ty : 0.f;
    v[2].y = v[3].y = ty;
    v[4].y = v[5].y = hy;
    v[6].y = v[7].y = (hy > h) ? hy : h;
    for (i = 0; i < 8; i++)
    {
        v[i].x = (i & 1) ? w : 0.f;
        v[i].z = 1.f;
        v[i].rhw = 1.f;
        v[i].c = (i < 4) ? zenith : horizon;
    }

    g_pd3dDevice->SetRenderState(D3DRS_ZENABLE, FALSE);
    g_pd3dDevice->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
    g_pd3dDevice->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
    g_pd3dDevice->SetRenderState(D3DRS_FOGENABLE, FALSE);
    g_pd3dDevice->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
    g_pd3dDevice->SetTexture(0, NULL);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_DIFFUSE);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_DIFFUSE);
    g_pd3dDevice->SetVertexShader(D3DFVF_XYZRHW | D3DFVF_DIFFUSE);
    g_pd3dDevice->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 6, v, sizeof(FV));
    /* Restore state for world geometry */
    g_pd3dDevice->SetRenderState(D3DRS_ZENABLE, TRUE);
    g_pd3dDevice->SetRenderState(D3DRS_ZWRITEENABLE, TRUE);
    g_pd3dDevice->SetRenderState(D3DRS_FOGENABLE, TRUE);
    g_pd3dDevice->SetRenderState(D3DRS_CULLMODE, D3DCULL_CW);
}

#define WALK_SPEED     5.0f    /* blocks/sec walk                   */
#define FLY_SPEED     20.0f    /* blocks/sec fly                    */

typedef struct {
    float x, y, z;
    float rx, ry;
    float vy;
    int   flying;
    int   ground;
    int   item;             /* creative: index into items[]            */
    int   hit;
    int   hx, hy, hz;
    int   fx, fy, fz;
} Player;

static Player s_player;
static DWORD  s_last_tick = 0;
static float  s_day_time = 0.80f;   /* 0 = noon, 0.5 = midnight    */
static int    s_days = 1;           /* since the world began               */
static float  s_played = 0.0f;      /* seconds in this world               */
static float  s_commit_timer = 0.0f;
static int    s_autosave = 0;       /* 1 = writing out edited chunks */

/* Survival mining */
#define MINE_STICKY    0.35f        /* aim may leave the block by this much */
#define MINE_GRACE     0.75f        /* seconds that progress is kept        */
static float  s_mine_time = 0.0f;
static int    s_mine_x, s_mine_y, s_mine_z;
static int    s_mine_valid = 0;     /* s_mine_* name a block in progress    */
static float  s_mine_idle = 0.0f;   /* seconds since it was last worked on  */
static int    s_mining = 0;
static float  s_swing = 0.0f;

/* Combat */
#define FEET_BELOW     1.25f        /* s_player.y is this far above the feet */
#define ATTACK_SECONDS 0.45f        /* time between hits                   */
#define ATTACK_SWING   0.22f
#define BOW_SECONDS    0.7f
#define STRIKE_SECONDS 0.9f

/* How far knockers hear things, in blocks */
#define NOISE_STEP     6.0f
#define NOISE_DIG      13.0f
#define NOISE_BREAK    16.0f
#define NOISE_PLACE    11.0f
#define SAFE_SECONDS   0.5f         /* no second blow for this long        */
#define FLASH_SECONDS  0.4f
static int    s_target_mob = -1;    /* mob under the crosshair, or -1      */
static float  s_attack_wait = 0.0f;
static WORD   s_last_btns = 0;
static float  s_safe = 0.0f;
static float  s_flash = 0.0f;
static int    s_last_health = 0;
static float  s_push_x = 0.0f, s_push_z = 0.0f;

/* Sounds */
#define STEP_BLOCKS    2.1f         /* distance between footsteps          */
#define DIG_SECONDS    0.27f
static float  s_walked = 0.0f;
static float  s_air = 0.0f;
static float  s_dig_wait = 0.0f;
static float  s_ambient_wait = 10.0f;

/* Water */
#define BREATH_SECONDS 12.0f
#define SWIM_UP        3.5f
#define SINK_SPEED     2.2f
static float  s_breath = BREATH_SECONDS;
static float  s_drown = 0.0f;
static int    s_in_water = 0;       /* body, used for movement             */
static int    s_eye_water = 0;      /* eyes, used for the view             */
static float  s_bow_wait = 0.0f;
static float  s_burn_wait = 0.0f;

/* Runtime feature toggles -- adjusted via settings menu                  */
int g_show_plants = 1;
int g_show_trees = 0;
int g_show_clouds = 0;
int g_show_wireframe = 1;
int g_show_item = 1;
static int s_show_info = 0;     /* performance overlay, BACK button */
int g_show_crosshairs = 1;
int g_view_distance = VIEW_DIST_DEFAULT;
int g_has_128mb = 0;

/* =========================================================================
   HUD helpers
========================================================================= */

typedef struct { float x, y, z;      DWORD color; } WireVert;

/* Hit area of a plant, relative to the block centre.  A full block here
   would hide the ground behind every tuft of grass.                       */
#define PLANT_HALF  0.25f
#define PLANT_TOP   0.25f

static void DrawWireframe(Player* p)
{
    float    tmp[24 * CRAFT_WIRE_FLOATS];
    WireVert wire[24];
    int      i;
    if (!p->hit) return;
    make_cube_wireframe(tmp,
        (float)p->hx, (float)p->hy, (float)p->hz, 0.505f);
    i = Chunks_GetBlock(p->hx, p->hy, p->hz);
    if (i >= HOME_FIRST && is_shape(i))
    {
        /* Fit the box around slabs, rugs, and furniture                    */
        ShapeBox box[SHAPE_MAX];
        float    at[3], lo, hi;
        int      n = Shape_Boxes(i, 0, box), a, k;
        at[0] = (float)p->hx; at[1] = (float)p->hy; at[2] = (float)p->hz;
        for (a = 0; a < 3; a++)
        {
            lo = 16.0f; hi = 0.0f;
            for (k = 0; k < n; k++)
            {
                if (box[k].lo[a] < lo) lo = box[k].lo[a];
                if (box[k].hi[a] > hi) hi = box[k].hi[a];
            }
            for (k = 0; k < 24; k++)
                tmp[k * 3 + a] = at[a] - 0.5f + (tmp[k * 3 + a] > at[a] ?
                    hi / 16.0f + 0.005f : lo / 16.0f - 0.005f);
        }
    }
    if (is_plant(Chunks_GetBlock(p->hx, p->hy, p->hz)))
        for (i = 0; i < 24; i++)
        {
            /* Shrink the box to the plant's own hit area                  */
            tmp[i * 3 + 0] = (float)p->hx + (tmp[i * 3 + 0] - (float)p->hx) * (PLANT_HALF * 2.f);
            tmp[i * 3 + 2] = (float)p->hz + (tmp[i * 3 + 2] - (float)p->hz) * (PLANT_HALF * 2.f);
            if (tmp[i * 3 + 1] > (float)p->hy) tmp[i * 3 + 1] = (float)p->hy + PLANT_TOP;
        }
    for (i = 0; i < 24; i++) {
        wire[i].x = tmp[i * 3 + 0];
        wire[i].y = tmp[i * 3 + 1];
        wire[i].z = tmp[i * 3 + 2];
        wire[i].color = s_mining ? 0xFFFFFFFF : 0xFF101010;
    }
    g_pd3dDevice->SetTexture(0, NULL);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG2);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
    g_pd3dDevice->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
    g_pd3dDevice->SetVertexShader(D3DFVF_XYZ | D3DFVF_DIFFUSE);
    g_pd3dDevice->DrawPrimitiveUP(D3DPT_LINELIST, 12, wire, sizeof(WireVert));
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
}

/* =========================================================================
   Physics helpers
========================================================================= */

/* Block as the player experiences it: types that are turned off in the
   settings menu count as air.                                         */
static int WorldBlock(int x, int y, int z)
{
    int w = Chunks_GetBlock(x, y, z);
    return Chunks_IsHidden(w) ? EMPTY : w;
}

static int SolidAt(int x, int y, int z)
{
    return is_obstacle(WorldBlock(x, y, z));
}

/* Direct port of original Craft collide(height=2).
   Uses fractional pad=0.25 offsets -- player slides along surfaces
   rather than hard-stopping on the block grid.
   Returns HIT_FLOOR or HIT_CEILING bits.                              */
#define HIT_FLOOR    1
#define HIT_CEILING  2

/* As SolidAt(), for whole blocks only                                      */
static int CubeAt(int x, int y, int z)
{
    int w = WorldBlock(x, y, z);
    return is_obstacle(w) && !is_partial(w);
}

/* Slabs, stairs, chairs, and shutters.  The player is a box 0.5 wide and 1.5
   high here, as in Collide(), and walks up half a block without a jump.    */
#define STEP_HEIGHT  0.5625f
#define STEP_RATE    7.0f           /* blocks per second, for a smooth view */
#define BODY_HALF    0.25f
#define HEAD_ABOVE   0.25f

/* 1 if a player at this place would be inside one of those blocks          */
static int InParts(float x, float y, float z)
{
    const float e = 0.001f;
    ShapeBox box[SHAPE_MAX];
    int cx, cy, cz, i, n, w;
    for (cy = FastRound(y - FEET_BELOW); cy <= FastRound(y + HEAD_ABOVE); cy++)
        for (cx = FastRound(x - BODY_HALF); cx <= FastRound(x + BODY_HALF); cx++)
            for (cz = FastRound(z - BODY_HALF); cz <= FastRound(z + BODY_HALF); cz++)
            {
                w = WorldBlock(cx, cy, cz);
                if (!is_partial(w)) continue;
                n = Shape_Solid(w, box);
                for (i = 0; i < n; i++)
                    if (x + BODY_HALF > (float)cx - 0.5f + box[i].lo[0] / 16.f + e &&
                        x - BODY_HALF < (float)cx - 0.5f + box[i].hi[0] / 16.f - e &&
                        z + BODY_HALF > (float)cz - 0.5f + box[i].lo[2] / 16.f + e &&
                        z - BODY_HALF < (float)cz - 0.5f + box[i].hi[2] / 16.f - e &&
                        y + HEAD_ABOVE > (float)cy - 0.5f + box[i].lo[1] / 16.f + e &&
                        y - FEET_BELOW < (float)cy - 0.5f + box[i].hi[1] / 16.f - e) return 1;
            }
    return 0;
}

static int CollideParts(float* x, float* y, float* z, float vy, float dt)
{
    const float half = BODY_HALF, above = HEAD_ABOVE, e = 0.0005f;
    ShapeBox box[SHAPE_MAX];
    int   result = 0, cx, cy, cz, i, n, w;
    int   x0 = FastRound(*x - half), x1 = FastRound(*x + half);
    int   y0 = FastRound(*y - FEET_BELOW), y1 = FastRound(*y + above);
    int   z0 = FastRound(*z - half), z1 = FastRound(*z + half);

    for (cy = y0; cy <= y1; cy++)
        for (cx = x0; cx <= x1; cx++)
            for (cz = z0; cz <= z1; cz++)
            {
                w = WorldBlock(cx, cy, cz);
                if (!is_partial(w)) continue;
                n = Shape_Solid(w, box);
                for (i = 0; i < n; i++)
                {
                    float lx = (float)cx - 0.5f + box[i].lo[0] / 16.f, hx = (float)cx - 0.5f + box[i].hi[0] / 16.f;
                    float ly = (float)cy - 0.5f + box[i].lo[1] / 16.f, hy = (float)cy - 0.5f + box[i].hi[1] / 16.f;
                    float lz = (float)cz - 0.5f + box[i].lo[2] / 16.f, hz = (float)cz - 0.5f + box[i].hi[2] / 16.f;
                    float feet = *y - FEET_BELOW, up, a, b, c, d;
                    if (*x + half <= lx + e || *x - half >= hx - e ||
                        *z + half <= lz + e || *z - half >= hz - e ||
                        *y + above <= ly + e || feet >= hy - e) continue;
                    up = hy - feet;
                    if (up <= STEP_HEIGHT && vy <= 0.f &&
                        !CubeAt(FastRound(*x), FastRound(*y + above + up - e), FastRound(*z)))
                    {
                        /* Something taller stands on it, such as the high
                           half of stairs.  That one is the wall            */
                        if (up >= 0.13f && InParts(*x, *y + up, *z)) continue;
                        /* Land on it at once, or climb in a few frames     */
                        *y += (up < 0.13f || up < STEP_RATE * dt) ? up : STEP_RATE * dt;
                        result |= HIT_FLOOR;
                        continue;
                    }
                    if (vy > 0.f && *y + above - ly < 0.3f)
                    {
                        *y = ly - above;
                        result |= HIT_CEILING;
                        continue;
                    }
                    /* Out through the nearest side */
                    a = *x + half - lx; b = hx - (*x - half);
                    c = *z + half - lz; d = hz - (*z - half);
                    if (a <= b && a <= c && a <= d) *x -= a;
                    else if (b <= c && b <= d) *x += b;
                    else if (c <= d) *z -= c;
                    else *z += d;
                }
            }
    return result;
}

/* The body is not as tall as the view is high, which keeps low passages easy
   to walk through.  So look for a ceiling here.                            */
static void UpdateEye(float dt)
{
    float want = EYE_UP, low;
    int   top = FastRound(s_player.y + EYE_UP + EYE_ROOM);
    int   y, x, z, hit = 0;

    for (y = FastRound(s_player.y) + 1; y <= top && !hit; y++)
        for (x = FastRound(s_player.x - 0.2f); x <= FastRound(s_player.x + 0.2f); x++)
            for (z = FastRound(s_player.z - 0.2f); z <= FastRound(s_player.z + 0.2f); z++)
                if (is_obstacle(WorldBlock(x, y, z)) && !hit)
                {
                    hit = 1;
                    low = (float)y - 0.5f - EYE_ROOM - s_player.y;
                    if (low < want) want = low;
                }
    if (want < -0.2f) want = -0.2f;
    if (want < s_eye_up) s_eye_up = want;
    else if (s_eye_up + EYE_RISE * dt < want) s_eye_up += EYE_RISE * dt;
    else s_eye_up = want;
}

/* Whole blocks */
static int Collide(float* x, float* y, float* z)
{
    int   result = 0;
    int   nx = FastRound(*x);
    int   ny = FastRound(*y);
    int   nz = FastRound(*z);
    float px = *x - (float)nx;
    float py = *y - (float)ny;
    float pz = *z - (float)nz;
    float pad = 0.25f;
    int   dy;

    for (dy = 0; dy < 2; dy++)
    {
        if (px < -pad && CubeAt(nx - 1, ny - dy, nz)) *x = (float)nx - pad;
        if (px > pad && CubeAt(nx + 1, ny - dy, nz))  *x = (float)nx + pad;
        if (py < -pad && CubeAt(nx, ny - dy - 1, nz))
        {
            *y = (float)ny - pad; result |= HIT_FLOOR;
        }
        if (py > pad && CubeAt(nx, ny - dy + 1, nz))
        {
            *y = (float)ny + pad; result |= HIT_CEILING;
        }
        if (pz < -pad && CubeAt(nx, ny - dy, nz - 1)) *z = (float)nz - pad;
        if (pz > pad && CubeAt(nx, ny - dy, nz + 1))  *z = (float)nz + pad;
    }
    return result;
}

/* Ray against the box lo..hi.  Returns 1 and the entry distance if the ray
   touches the box within reach.                                       */
static int RayBox(const float* o, const float* d, const float* lo,
    const float* hi, float reach, float* t_hit)
{
    float t0 = 0.f, t1 = reach, a, b, c;
    int   i;
    for (i = 0; i < 3; i++)
    {
        if (fabsf(d[i]) < 1.0e-6f)
        {
            if (o[i] < lo[i] || o[i] > hi[i]) return 0;
            continue;
        }
        a = (lo[i] - o[i]) / d[i];
        b = (hi[i] - o[i]) / d[i];
        if (a > b) { c = a; a = b; b = c; }
        if (a > t0) t0 = a;
        if (b < t1) t1 = b;
        if (t0 > t1) return 0;
    }
    *t_hit = t0;
    return 1;
}

static void LookRay(const Player* p, float yaw, float pitch, float* o, float* d)
{
    d[0] = cosf(pitch) * sinf(yaw);
    d[1] = sinf(pitch);
    d[2] = -cosf(pitch) * cosf(yaw);
    o[0] = p->x; o[1] = p->y - EYE_OFFSET; o[2] = p->z;
}

/* 1 if a ray touches a door, fence, or other small block                   */
static int RayShape(const float* o, const float* d, const int* cell, int w, float reach)
{
    ShapeBox box[SHAPE_MAX];
    float    lo[3], hi[3], t;
    int      joins = 0, n, i, k;

    if (w == FENCE || w == TABLE)
    {
        if (Shape_Links(w, WorldBlock(cell[0] - 1, cell[1], cell[2]))) joins |= 1;
        if (Shape_Links(w, WorldBlock(cell[0] + 1, cell[1], cell[2]))) joins |= 2;
        if (Shape_Links(w, WorldBlock(cell[0], cell[1], cell[2] - 1))) joins |= 4;
        if (Shape_Links(w, WorldBlock(cell[0], cell[1], cell[2] + 1))) joins |= 8;
    }
    n = Shape_Boxes(w, joins, box);
    for (i = 0; i < n; i++)
    {
        for (k = 0; k < 3; k++)
        {
            /* A little larger, to make aiming at thin parts forgiving      */
            lo[k] = (float)cell[k] - 0.5f + (float)box[i].lo[k] / 16.f - 0.06f;
            hi[k] = (float)cell[k] - 0.5f + (float)box[i].hi[k] / 16.f + 0.06f;
        }
        if (RayBox(o, d, lo, hi, reach, &t)) return 1;
    }
    return 0;
}

/* First block along a ray.  Walks the grid cell by cell, so it cannot skip
   a corner, and visits at most a few dozen cells.  Blocks are centred on
   integer coordinates, so cell n covers n-0.5 to n+0.5.               */
static int CastRay(Player* p, const float* o, const float* d, float reach)
{
    float t_max[3], t_delta[3], t = 0.f, unused;
    int   cell[3], prev[3], step[3];
    int   i, axis, w;

    for (i = 0; i < 3; i++)
    {
        cell[i] = prev[i] = FastFloor(o[i] + 0.5f);
        if (d[i] > 1.0e-6f)
        {
            step[i] = 1;
            t_delta[i] = 1.f / d[i];
            t_max[i] = ((float)cell[i] + 0.5f - o[i]) * t_delta[i];
        }
        else if (d[i] < -1.0e-6f)
        {
            step[i] = -1;
            t_delta[i] = -1.f / d[i];
            t_max[i] = (o[i] - ((float)cell[i] - 0.5f)) * t_delta[i];
        }
        else
        {
            step[i] = 0;
            t_delta[i] = 0.f;
            t_max[i] = 1.0e9f;
        }
    }

    while (t <= reach)
    {
        w = WorldBlock(cell[0], cell[1], cell[2]);
        if (is_plant(w))
        {
            float lo[3], hi[3];
            for (i = 0; i < 3; i++)
            {
                lo[i] = (float)cell[i] - (i == 1 ? 0.5f : PLANT_HALF);
                hi[i] = (float)cell[i] + (i == 1 ? PLANT_TOP : PLANT_HALF);
            }
            if (!RayBox(o, d, lo, hi, reach, &unused)) w = EMPTY;
        }
        if (is_shape(w) && !RayShape(o, d, cell, w, reach)) w = EMPTY;
        if (w != EMPTY && is_destructable(w))
        {
            p->hit = 1;
            p->hx = cell[0]; p->hy = cell[1]; p->hz = cell[2];
            p->fx = prev[0]; p->fy = prev[1]; p->fz = prev[2];
            /* Building onto a plant replaces the plant                 */
            if (is_plant(w))
            {
                p->fx = p->hx; p->fy = p->hy; p->fz = p->hz;
            }
            return 1;
        }
        prev[0] = cell[0]; prev[1] = cell[1]; prev[2] = cell[2];
        axis = (t_max[0] < t_max[1]) ?
            (t_max[0] < t_max[2] ? 0 : 2) : (t_max[1] < t_max[2] ? 1 : 2);
        t = t_max[axis];
        t_max[axis] += t_delta[axis];
        cell[axis] += step[axis];
    }
    return 0;
}

/* Block under the crosshair.  If the crosshair is on nothing, looks up to
   about 6 degrees around it, so a near miss still counts.             */
static void UpdateHitTest(Player* p, float reach)
{
    static const signed char ring[8][2] = {
        { 0,-1 }, { -1,0 }, { 1,0 }, { 0,1 },
        { -1,-1 }, { 1,-1 }, { -1,1 }, { 1,1 }
    };
    float o[3], d[3], a;
    int   r, i;

    p->hit = 0;
    LookRay(p, p->rx, p->ry, o, d);
    if (CastRay(p, o, d, reach)) return;
    for (r = 1; r <= 2; r++)
    {
        a = 0.05f * (float)r;
        for (i = 0; i < 8; i++)
        {
            LookRay(p, p->rx + a * (float)ring[i][0],
                p->ry + a * (float)ring[i][1], o, d);
            if (CastRay(p, o, d, reach)) return;
        }
    }
}

/* 1 if the aim is still on or close to the block being mined          */
static int MineTargetHeld(float reach)
{
    float o[3], d[3], lo[3], hi[3], t;
    float h = 0.5f + MINE_STICKY;
    lo[0] = (float)s_mine_x - h; hi[0] = (float)s_mine_x + h;
    lo[1] = (float)s_mine_y - h; hi[1] = (float)s_mine_y + h;
    lo[2] = (float)s_mine_z - h; hi[2] = (float)s_mine_z + h;
    LookRay(&s_player, s_player.rx, s_player.ry, o, d);
    return RayBox(o, d, lo, hi, reach, &t);
}

/* Look stick position to turn rate, -1 to 1 per axis.  The deadzone is
   circular and the output starts from zero at its edge.  Cutting the
   deadzone off without rescaling made the slowest turn 34 degrees per
   second.                                                             */
static void LookInput(float* x, float* y)
{
    int   lx, ly, rx, ry;
    float fx, fy, mag, t, k;

    GetRawSticks(lx, ly, rx, ry);
    fx = (float)rx / 32767.f;
    fy = (float)ry / 32767.f;
    mag = sqrtf(fx * fx + fy * fy);
    *x = *y = 0.f;
    if (mag <= LOOK_DEAD) return;
    t = (mag - LOOK_DEAD) / (1.f - LOOK_DEAD);
    if (t > 1.f) t = 1.f;
    k = t * (LOOK_LINEAR + (1.f - LOOK_LINEAR) * t) / mag;
    *x = fx * k;
    *y = fy * k;
}

/* =========================================================================
   Block editing
========================================================================= */

/* The bottom layer cannot be broken, so nobody falls out of the world  */
static int CanBreak(int x, int y, int z)
{
    (void)x; (void)z;
    return y > WORLD_Y_MIN;
}

/* Torches hold on to the block below or to any wall beside them        */
static int TorchHolds(int x, int y, int z)
{
    return CubeAt(x, y - 1, z) || CubeAt(x - 1, y, z) ||
        CubeAt(x + 1, y, z) || CubeAt(x, y, z - 1) || CubeAt(x, y, z + 1);
}

static void  OpenInventory(int tab);
static void  StopMining(void);
static float Daylight(void);

/* Put a broken block in the inventory, and leave the rest on the ground.
   Returns the number of items that did not fit.                          */
static int Collect(int x, int y, int z, int w)
{
    int id, count, lost = 0;
    if (g_game_mode != MODE_SURVIVAL) return 0;
    Surv_BlockBroken(w);
    while (Surv_TakeSpill(&id, &count))
    {
        Drop_Add(id, count, (float)x, (float)y - 0.3f, (float)z);
        lost += count;
    }
    return lost;
}

/* Drop torches around a removed block that have lost their support     */
static int DropTorches(int x, int y, int z)
{
    static const int off[5][3] = {
        { 0,1,0 }, { -1,0,0 }, { 1,0,0 }, { 0,0,-1 }, { 0,0,1 }
    };
    int i, lost = 0;
    for (i = 0; i < 5; i++)
    {
        int tx = x + off[i][0], ty = y + off[i][1], tz = z + off[i][2];
        if (Chunks_GetBlock(tx, ty, tz) != TORCH || TorchHolds(tx, ty, tz)) continue;
        Chunks_SetBlock(tx, ty, tz, EMPTY);
        lost += Collect(tx, ty, tz, TORCH);
    }
    return lost;
}

/* Sets a block that the player changed, and tells the water about it       */
static int EditBlock(int x, int y, int z, int w)
{
    if (!Chunks_SetBlock(x, y, z, w)) return 0;
    Water_Changed(x, y, z);
    return 1;
}

/* Things that hang from the block above, or from more of themselves         */
static int Hangs(int w) { return w == VINES || w == CHAIN; }

/* Things that fall off when the block under them goes */
static int NeedsGround(int w)
{
    return (is_plant(w) && w != TORCH && !Hangs(w)) || w == BEDROLL || w == LANTERN ||
        (w >= RUG && w < RUG + 4) || is_campfire(w) ||
        w == TABLE || (w >= CHAIR && w < CHAIR + 4) || w == CACTUS ||
        (is_door(w) && !(w & DOOR_UPPER));
}

/* Remove a door half together with the other one.  Other blocks as they
   are.  Returns the number of items that were lost to a full inventory.   */
static int TakeBlock(int x, int y, int z, int w)
{
    if (is_campfire(w)) Fire_Removed(x, y, z);
    EditBlock(x, y, z, EMPTY);
    if (is_door(w))
    {
        int other = (w & DOOR_UPPER) ? y - 1 : y + 1;
        if (is_door(Chunks_GetBlock(x, other, z))) EditBlock(x, other, z, EMPTY);
    }
    return Collect(x, y, z, w);
}

#define TOO_MANY_CHESTS "Too many full chests. Empty one first"

/* A chest in a ruin gets its contents the first time that someone touches
   it, and is an ordinary chest from then on                               */
static int FillLoot(int x, int y, int z)
{
    ItemStack* slots = Chest_Open(x, y, z);
    if (!slots) return 0;
    Ruin_Loot(x, y, z, s_world_seed, slots, CHEST_SLOTS);
    if (EditBlock(x, y, z, CHEST)) return 1;
    memset(slots, 0, CHEST_SLOTS * sizeof(ItemStack));
    return 0;
}

/* Remove a block, plus whatever needed it */
static void BreakBlock(int x, int y, int z)
{
    int w = Chunks_GetBlock(x, y, z);
    int above, base = y, top = y, lost, i;

    if (w == CHEST_LOOT && g_game_mode == MODE_SURVIVAL)
    {
        /* With no room to keep the contents, leave the chest as it is      */
        if (!FillLoot(x, y, z)) { Hud_Message(TOO_MANY_CHESTS); return; }
        w = CHEST;
    }
    if (block_kind(w) == CHEST && !Chest_IsEmpty(x, y, z))
    {
        Hud_Message("Empty the chest first");
        return;
    }
    if (block_kind(w) == FURNACE && !Smelt_IsEmpty(x, y, z))
    {
        Hud_Message("Empty the furnace first");
        return;
    }
    if (is_door(w)) { if (w & DOOR_UPPER) base = y - 1; else top = y + 1; }
    Sound_Break(w);
    Mob_Noise((float)x, (float)y, (float)z, NOISE_BREAK);
    lost = TakeBlock(x, y, z, w);
    if (Chunks_GetBlock(x, y, z) == w) return;      /* could not be stored */
    if (is_log(w)) Grow_TrunkCut(x, y, z);
    if (g_game_mode == MODE_SURVIVAL)
    {
        if (!is_plant(w) && Surv_WearHeld())
        {
            Hud_Message("Your tool broke");
            Sound_Play(SND_TOOL_BREAK);
        }
        Surv_Exhaust(0.02f);
    }
    if (!is_plant(w)) { lost += DropTorches(x, base, z); if (top != base) lost += DropTorches(x, top, z); }
    /* A table falls with the floor, and then whatever stood on the table   */
    for (i = 0; i < 4 && !is_plant(w); i++)
    {
        above = Chunks_GetBlock(x, top + 1, z);
        if (!NeedsGround(above)) break;
        lost += TakeBlock(x, top + 1, z, above);
        if (!is_obstacle(above)) break;
        top++;
    }
    /* All of the bamboo above the cut                                      */
    for (i = top + 1; i < WORLD_Y_MAX && Chunks_GetBlock(x, i, z) == BAMBOO; i++)
        lost += TakeBlock(x, i, z, BAMBOO);
    for (i = base - 1; i > 0 && Hangs(Chunks_GetBlock(x, i, z)); i--)
        lost += TakeBlock(x, i, z, Chunks_GetBlock(x, i, z));
    if (Chunks_GetBlock(x, i, z) == LANTERN_HANGING)
        lost += TakeBlock(x, i, z, LANTERN_HANGING);
    if (lost) Hud_Message("Inventory full");
}

/* The side of the cell that the player looks at: 0 is -X, 1 is +X, 2 is -Z,
   and 3 is +Z                                                              */
static int FacingSide(void)
{
    float dx = sinf(s_player.rx), dz = -cosf(s_player.rx);
    if (fabsf(dx) > fabsf(dz)) return dx > 0.f;
    return dz > 0.f ? 3 : 2;
}

/* A second slab on top of the first makes a whole block                    */
static int StackSlab(int id)
{
    int x = s_player.hx, y = s_player.hy, z = s_player.hz;
    if (!is_slab(id) || Chunks_GetBlock(x, y, z) != id || s_player.fy != y + 1) return 0;
    if (Mob_InCell(x, y, z) || (fabsf(s_player.x - (float)x) < 0.75f &&
        fabsf(s_player.z - (float)z) < 0.75f && s_player.y - FEET_BELOW < (float)y + 0.5f &&
        s_player.y > (float)y - 0.5f)) return 0;
    if (!EditBlock(x, y, z, material_block(block_material(id)))) return 0;
    Sound_Place(id);
    Mob_Noise((float)x, (float)y, (float)z, NOISE_PLACE);
    return 1;
}

/* Returns 1 if the block was placed */
static int PlaceBlock(int x, int y, int z, int id)
{
    int w = item_places(id);
    int there = WorldBlock(x, y, z);
    int below = WorldBlock(x, y - 1, z);
    int facing_x = fabsf(sinf(s_player.rx)) > fabsf(cosf(s_player.rx));
    int px = FastRound(s_player.x), py = FastRound(s_player.y);
    int pz = FastRound(s_player.z);

    if (StackSlab(id)) return 1;
    if (y <= WORLD_Y_MIN || y >= WORLD_Y_MAX) return 0;
    if (w == EMPTY) return 0;
    if (there != EMPTY && !is_water(there) &&
        (!is_plant(there) || there == TORCH || is_crop(there) || is_sapling(there) ||
            there == BERRY_BUSH || there == BERRY_BARE || there == BAMBOO ||
            there == CHAIN || is_pot(there))) return 0;
    if (is_water(there) && is_plant(w)) return 0;
    /* The player fills the cell at eye height and the one below it         */
    if (is_obstacle(w) && x == px && z == pz && (y == py || y == py - 1)) return 0;
    if (is_obstacle(w) && Mob_InCell(x, y, z)) return 0;
    if (w == TORCH) { if (!TorchHolds(x, y, z)) return 0; }
    else if (is_crop(w) || is_sapling(w))
    {
        if (!is_soil(below) && !(below == SNOW && w == PINE_SAPLING)) { Hud_Message("Plant it on dirt or grass"); return 0; }
    }
    else if (w == CACTUS)
    {
        if (below != SAND && below != CACTUS) { Hud_Message("Plant it on sand"); return 0; }
    }
    else if (w == BAMBOO)
    {
        if (below != BAMBOO && !is_soil(below)) { Hud_Message("Plant it on dirt or grass"); return 0; }
    }
    else if (Hangs(w))
    {
        int over = WorldBlock(x, y + 1, z);
        if (over != w && !is_obstacle(over)) { Hud_Message("They need something to hang from"); return 0; }
    }
    else if (is_lily(w)) return 0;              /* see PlaceLily()          */
    else if (w == LANTERN && !CubeAt(x, y - 1, z))
    {
        if (!SolidAt(x, y + 1, z) && WorldBlock(x, y + 1, z) != CHAIN) return 0;
        w = LANTERN_HANGING;
    }
    else if (NeedsGround(w) && !CubeAt(x, y - 1, z)) return 0;
    if (w == DOOR)
    {
        int over = WorldBlock(x, y + 1, z);
        if (over != EMPTY && (!is_plant(over) || over == TORCH)) return 0;
        if (Mob_InCell(x, y + 1, z) || (x == px && z == pz && (y + 1 == py || y + 1 == py - 1))) return 0;
        if (facing_x) w |= DOOR_ALONG_Z;
        EditBlock(x, y + 1, z, w | DOOR_UPPER);
    }
    if (w == GATE && facing_x) w |= GATE_ALONG_Z;
    if (w == CHAIR || is_stairs(w)) w += FacingSide();
    /* The front of these looks at the player                               */
    if (w == FURNACE || w == CHEST || w == STONE_FACE || w == WOKEN_FACE) w = block_turned(w, FacingSide() ^ 1);
    if (w == CAMPFIRE)
    {
        w = CAMPFIRE_OUT;
        if (g_game_mode == MODE_SURVIVAL) Hud_Message("Light it with a torch");
    }
    if (w == SHUTTER)
    {
        /* Against the wall that was clicked                                */
        int dx = s_player.hx - x, dz = s_player.hz - z;
        w += dx < 0 ? 0 : dx > 0 ? 1 : dz < 0 ? 2 : dz > 0 ? 3 : FacingSide();
    }
    if (w == COBWEB)
    {
        /* On the wall that was clicked, or else on any                     */
        static const signed char out[4][2] = { { -1, 0 }, { 1, 0 }, { 0, -1 }, { 0, 1 } };
        int side = 0, k;
        for (k = 0; k < 4; k++)
            if (s_player.hx == x + out[k][0] && s_player.hz == z + out[k][1] && s_player.hy == y) break;
        if (k < 4) side = k;
        else
            for (side = 0; side < 4 && !CubeAt(x + out[side][0], y, z + out[side][1]); side++) {}
        if (side == 4) { Hud_Message("It needs a wall"); return 0; }
        w += side;
    }
    if (!EditBlock(x, y, z, w))
    {
        if (w >= BLOCK_WIDE) Hud_Message("Too many kinds of blocks here");
        return 0;
    }
    if (w == CAMPFIRE_OUT) Fire_Placed(x, y, z);
    if (is_plant(w) && w != TORCH && w != CHAIN && !is_pot(w)) Sound_Play(SND_PLANT);
    else Sound_Place(w);
    Mob_Noise((float)x, (float)y, (float)z, NOISE_PLACE);
    return 1;
}

/* Open or close a door or gate */
static void Toggle(int x, int y, int z, int w)
{
    int bit = is_door(w) ? DOOR_OPEN : GATE_OPEN;
    int px = FastRound(s_player.x), py = FastRound(s_player.y);
    int pz = FastRound(s_player.z);
    int y0 = y, y1 = y;

    if (is_door(w)) { if (w & DOOR_UPPER) y0 = y - 1; else y1 = y + 1; }
    /* Do not close it on anyone */
    if ((w & bit) && ((x == px && z == pz && y0 <= py && y1 >= py - 1) ||
        Mob_InCell(x, y0, z) || Mob_InCell(x, y1, z))) return;
    for (y = y0; y <= y1; y++)
    {
        int b = Chunks_GetBlock(x, y, z);
        if (is_door(b) || is_gate(b)) EditBlock(x, y, z, b ^ bit);
    }
    Sound_Play((w & bit) ? SND_DOOR_CLOSE : SND_DOOR_OPEN);
}

/* Shows how long a campfire will burn                                     */
static void FuelMessage(int x, int y, int z)
{
    static char buf[40];
    int  minutes = (int)(Fire_Fuel(x, y, z) / 60.f + 0.5f);
    char* p = buf;
    strcpy(buf, "Fuel for about ");
    p = buf + strlen(buf);
    if (minutes >= 10) *p++ = (char)('0' + minutes / 10);
    *p++ = (char)('0' + minutes % 10);
    strcpy(p, minutes == 1 ? " minute" : " minutes");
    Hud_Message(buf);
}

/* Put a log, coal, or other fuel from the hand on a campfire.  Returns 1 if
   the hand holds fuel and the fire took it.                                */
static int FeedFire(int x, int y, int z)
{
    int held = Surv_HeldId();
    if (g_game_mode != MODE_SURVIVAL || Fire_FuelValue(held) <= 0.f ||
        !Fire_Feed(x, y, z, held)) return 0;
    Surv_UseHeldOne();
    Sound_Play(SND_PLACE_WOOD);
    FuelMessage(x, y, z);
    return 1;
}

/* A bucket of water puts a campfire out                                    */
static void Douse(int x, int y, int z)
{
    if (!EditBlock(x, y, z, CAMPFIRE_OUT)) return;
    Fire_Out(x, y, z, 1);
    Sound_Play(SND_FIRE_OUT);
    if (g_game_mode != MODE_SURVIVAL) return;
    Surv_UseHeldOne();
    Surv_AddItem(ITEM_BUCKET, 1);
}

/* A torch lights a campfire, and is not used up                            */
static void Relight(int x, int y, int z)
{
    int held = Surv_HeldId(), ember = Surv_CountItem(ITEM_EMBER);
    if (!ember && Fire_Wet(x, y, z) && Fire_Fuel(x, y, z) < FIRE_DROWNS * 2.f)
    {
        Hud_Message("It needs more fuel to burn in the rain");
        return;
    }
    if (g_game_mode == MODE_SURVIVAL && Fire_Fuel(x, y, z) < 1.f)
    {
        Hud_Message("It needs fuel: a log, coal, or charcoal");
        return;
    }
    if (g_game_mode != MODE_SURVIVAL && Fire_Fuel(x, y, z) < FIRE_NEW) Fire_Placed(x, y, z);
    if (g_game_mode == MODE_SURVIVAL && held != TORCH && !ember)
    {
        Hud_Message("Hold a torch and press RT to light it");
        return;
    }
    if (!EditBlock(x, y, z, CAMPFIRE)) return;
    Fire_Add(x, y, z);
    Sound_Play(SND_FIRE);
}

/* Use the animal under the crosshair.  Returns 1 if it did something.      */
static int UseMob(void)
{
    int held = Surv_HeldId(), made = 0, r;
    if (s_target_mob < 0) return 0;
    if (held == ITEM_BUCKET && g_surv.slot[g_surv.selected].count > 1 && !Surv_HasFreeSlot())
    {
        Hud_Message("Inventory full");
        return 1;
    }
    r = Mob_Use(s_target_mob, held, &made);
    switch (r)
    {
    case MOB_USE_NONE: return 0;
    case MOB_USE_TAMED:
        Surv_NoteTamed();
        Hud_Message("It is yours now, and will stay here");
        break;
    case MOB_USE_FED:   Hud_Message("It likes you"); break;
    case MOB_USE_READY: Hud_Message("It looks for a mate"); break;
    case MOB_USE_FULL:  Hud_Message("It is not hungry"); return 1;
    case MOB_USE_MANY:  Hud_Message("You have no room for more animals"); return 1;
    case MOB_USE_WAIT:
        Hud_Message(held == ITEM_SHEARS ? "The wool has to grow back" : "It has no milk right now");
        return 1;
    case MOB_USE_WOOL:
        made = Surv_AddItem(ITEM_WOOL, made);
        if (made) Drop_Add(ITEM_WOOL, made, s_player.x, s_player.y - 0.5f, s_player.z);
        Sound_Play(SND_SHEAR);
        if (Surv_WearHeld()) { Hud_Message("Your shears broke"); Sound_Play(SND_TOOL_BREAK); }
        else Hud_Message("Wool");
        return 1;
    case MOB_USE_MILK:
        Surv_UseHeldOne();
        Surv_AddItem(ITEM_MILK, 1);
        Hud_Message("Milk");
        Sound_Play(SND_BUCKET);
        return 1;
    }
    Surv_UseHeldOne();
    Sound_PlayAny(SND_EAT1, 2);
    return 1;
}

#define MORNING  0.75f              /* when the sun comes up                */

/* Sleep until the morning.  Furnaces do not sleep.                         */
static void PassNight(void)
{
    float slept = 0.80f - s_day_time;
    if (slept < 0.f) slept += 1.f;
    if (s_day_time < MORNING) s_days++;
    s_day_time = 0.80f;
    Smelt_Skip(slept * (float)DAY_LENGTH);
}

static void MorningMessage(void)
{
    static char buf[32];
    char  digits[12];
    char* p;
    int   n = s_days, i = 0;
    strcpy(buf, "Good morning. Day ");
    p = buf + strlen(buf);
    do { digits[i++] = (char)('0' + n % 10); n /= 10; } while (n > 0 && i < 8);
    while (i > 0) *p++ = digits[--i];
    *p = '\0';
    Hud_Message(buf);
}

/* Use the block under the crosshair.  Returns 1 if it did something.       */
static int UseBlock(void)
{
    int x = s_player.hx, y = s_player.hy, z = s_player.hz, w;
    ItemStack* slots;

    if (!s_player.hit) return 0;
    w = Chunks_GetBlock(x, y, z);
    if (w == CHEST_LOOT && g_game_mode == MODE_SURVIVAL)
    {
        if (!FillLoot(x, y, z)) { Hud_Message(TOO_MANY_CHESTS); return 1; }
        w = CHEST;
    }
    if (is_door(w) || is_gate(w)) { Toggle(x, y, z, w); return 1; }
    if (is_shutter(w))
    {
        w = SHUTTER + ((w - SHUTTER) ^ SHUTTER_OPEN);
        if (is_obstacle(w) && Mob_InCell(x, y, z)) return 1;
        EditBlock(x, y, z, w);
        Sound_Play(is_obstacle(w) ? SND_DOOR_CLOSE : SND_DOOR_OPEN);
        return 1;
    }
    if (is_campfire(w))
    {
        int held = g_game_mode == MODE_SURVIVAL ? Surv_HeldId() : items[s_player.item];
        if (is_burning(w) && held == ITEM_WATER_BUCKET) { Douse(x, y, z); return 1; }
        if (FeedFire(x, y, z)) return 1;
        if (!is_burning(w)) { Relight(x, y, z); return 1; }
    }
    if (g_game_mode != MODE_SURVIVAL)
    {
        if (block_kind(w) != FURNACE) return 0;
        /* Just for the looks                                               */
        EditBlock(x, y, z, furnace_lit(w, w < FURNACE_LIT));
        Sound_Play(w < FURNACE_LIT ? SND_FIRE : SND_FIRE_OUT);
        return 1;
    }
    if (w == WORKBENCH)
    {
        StopMining();
        Sound_Play(SND_UI_OPEN);
        Hud_BenchOpen();
        s_eState = STATE_INVENTORY;
        return 1;
    }
    if (block_kind(w) == FURNACE)
    {
        Furnace* f = Smelt_Open(x, y, z);
        if (!f) { Hud_Message("Too many furnaces in use. Empty one first"); return 1; }
        StopMining();
        Sound_Play(SND_UI_OPEN);
        Hud_FurnaceOpen(f);
        s_eState = STATE_FURNACE;
        return 1;
    }
    if (is_burning(w)) { OpenInventory(HUD_TAB_CRAFT); return 1; }
    if (block_kind(w) == CHEST)
    {
        /* Opening a chest does not go unnoticed                            */
        Mob_Wake((float)x, (float)y, (float)z);
        slots = Chest_Open(x, y, z);
        if (!slots) { Hud_Message(TOO_MANY_CHESTS); return 1; }
        StopMining();
        Sound_Play(SND_CHEST_OPEN);
        Hud_ChestOpen(slots);
        s_eState = STATE_CHEST;
        return 1;
    }
    if (w == BERRY_BUSH)
    {
        int n = 2 + (int)(GetTickCount() % 3);
        int left = Surv_AddItem(ITEM_BERRIES, n);
        if (left == n) { Hud_Message("Inventory full"); return 1; }
        EditBlock(x, y, z, BERRY_BARE);
        /* What does not fit falls to the ground                            */
        if (left) Drop_Add(ITEM_BERRIES, left, (float)x, (float)y - 0.3f, (float)z);
        Hud_Message(left ? "Inventory full" : "Berries");
        Sound_Play(SND_PLANT);
        return 1;
    }
    if (w == BEDROLL)
    {
        g_surv.spawn_x = (float)x;
        g_surv.spawn_y = (float)y + 2.f;
        g_surv.spawn_z = (float)z;
        if (Daylight() > 0.35f) Hud_Message("You will wake up here. Sleep at night");
        else if (Mob_EnemyNear(s_player.x, s_player.y, s_player.z, 12.f))
            Hud_Message("You cannot sleep with enemies nearby");
        else
        {
            PassNight();
            Weather_Clear();
            Mob_ClearHostile();
            Sound_Play(SND_SLEEP);
            MorningMessage();
        }
        return 1;
    }
    return 0;
}

/* Lily pads go on still water, which the crosshair looks through          */
static int PlaceLily(void)
{
    float o[3], d[3], t;
    int   x, y, z, w;
    LookRay(&s_player, s_player.rx, s_player.ry, o, d);
    for (t = 0.f; t < SURVIVAL_REACH; t += 0.1f)
    {
        x = FastFloor(o[0] + d[0] * t + 0.5f);
        y = FastFloor(o[1] + d[1] * t + 0.5f);
        z = FastFloor(o[2] + d[2] * t + 0.5f);
        w = WorldBlock(x, y, z);
        if (w == WATER && WorldBlock(x, y + 1, z) == EMPTY)
        {
            if (!EditBlock(x, y + 1, z, LILY)) return 0;
            Sound_Play(SND_PLANT);
            return 1;
        }
        if (is_obstacle(w)) break;
    }
    Hud_Message("Put it on still water");
    return 0;
}

/* A journal page shows the way to the closest ruin that is not right here   */
static void ReadPage(void)
{
    static const char* const where[9] = { "", "a mineshaft", "a shrine", "a sanctuary", "",
        "a tower", "an old camp", "a desert temple", "a marsh village" };
    static char buf[56];
    int x, z, type = Ruin_Nearest(FastRound(s_player.x), FastRound(s_player.z),
        world_ruin_seed(), 48, &x, &z);
    if (!type) { Hud_Message("You cannot make sense of it here"); return; }
    g_surv.marked = 1;
    g_surv.mark_x = x;
    g_surv.mark_z = z;
    strcpy(buf, "The page tells of ");
    strcat(buf, where[type]);
    Hud_Message(buf);
    Sound_Play(SND_GOAL);
    Surv_UseHeldOne();
}

/* Cactus spines, and the chime of the deep bell                            */
static float s_sting_wait = 0.0f, s_bell_wait = 0.0f;
static void Hazards(float dt)
{
    int x, y, z;
    s_sting_wait -= dt;
    s_bell_wait -= dt;
    if (s_sting_wait <= 0.f)
    {
        for (y = FastRound(s_player.y - FEET_BELOW - 0.1f); y <= FastRound(s_player.y + 0.25f); y++)
            for (x = FastRound(s_player.x - 0.3f); x <= FastRound(s_player.x + 0.3f); x++)
                for (z = FastRound(s_player.z - 0.3f); z <= FastRound(s_player.z + 0.3f); z++)
                    if (s_sting_wait <= 0.f && WorldBlock(x, y, z) == CACTUS &&
                        fabsf(s_player.x - (float)x) < 0.72f && fabsf(s_player.z - (float)z) < 0.72f)
                    {
                        s_sting_wait = 0.8f;
                        Surv_Damage(1);
                    }
    }
    if (s_bell_wait <= 0.f)
    {
        s_bell_wait = 0.5f;
        if (Surv_CountItem(ITEM_BELL) &&
            Mob_EnemyNear(s_player.x, s_player.y, s_player.z, 12.f))
        {
            s_bell_wait = 9.f;
            Sound_Play(SND_ECHO_IRON);
        }
    }
}

/* Fill an empty bucket from still water, or pour a full one                */
static int UseBucket(int id)
{
    float o[3], d[3], t;
    int   x, y, z, w;

    LookRay(&s_player, s_player.rx, s_player.ry, o, d);
    if (id == ITEM_BUCKET)
    {
        for (t = 0.f; t < SURVIVAL_REACH; t += 0.1f)
        {
            x = FastFloor(o[0] + d[0] * t + 0.5f);
            y = FastFloor(o[1] + d[1] * t + 0.5f);
            z = FastFloor(o[2] + d[2] * t + 0.5f);
            w = WorldBlock(x, y, z);
            if (w == WATER) break;
            if (is_obstacle(w)) return 0;
        }
        if (t >= SURVIVAL_REACH) return 0;
        if (g_game_mode == MODE_SURVIVAL)
        {
            if (g_surv.slot[g_surv.selected].count > 1 &&
                !Surv_HasFreeSlot()) { Hud_Message("Inventory full"); return 1; }
            Surv_UseHeldOne();
            Surv_AddItem(ITEM_WATER_BUCKET, 1);
        }
        EditBlock(x, y, z, EMPTY);
    }
    else
    {
        if (!s_player.hit) return 0;
        x = s_player.fx; y = s_player.fy; z = s_player.fz;
        w = WorldBlock(x, y, z);
        if (y <= WORLD_Y_MIN || w == WATER || (w != EMPTY && !is_water(w) && !is_plant(w)))
            return 0;
        EditBlock(x, y, z, WATER);
        if (g_game_mode == MODE_SURVIVAL)
        {
            Surv_UseHeldOne();
            Surv_AddItem(ITEM_BUCKET, 1);
        }
    }
    Sound_Play(SND_BUCKET);
    return 1;
}

/* Bone meal: one stage for a crop, and a tree from a sapling               */
static int Fertilize(void)
{
    int x = s_player.hx, y = s_player.hy, z = s_player.hz, w;
    if (!s_player.hit) return 0;
    w = Chunks_GetBlock(x, y, z);
    if (is_crop(w) && w != crop_ripe(w)) Chunks_SetBlock(x, y, z, w + 1);
    else if (w == BERRY_BARE) Chunks_SetBlock(x, y, z, BERRY_BUSH);
    else if (!is_sapling(w)) return 0;
    else if (!Grow_Tree(x, y, z)) { Hud_Message("There is no room for a tree"); return 1; }
    Surv_UseHeldOne();
    Sound_Play(SND_PLANT);
    return 1;
}

static void Strike(void)
{
    int in[3];
    if (s_bow_wait > 0.f || !s_player.hit) return;
    if (!SolidAt(s_player.hx, s_player.hy, s_player.hz)) return;
    s_bow_wait = STRIKE_SECONDS;
    s_attack_wait = ATTACK_SECONDS;         /* swing                       */
    in[0] = s_player.hx - s_player.fx;
    in[1] = s_player.hy - s_player.fy;
    in[2] = s_player.hz - s_player.fz;
    Sonar_Strike(s_player.hx, s_player.hy, s_player.hz, in);
    Mob_Strike((float)s_player.hx, (float)s_player.hy, (float)s_player.hz);
    if (Surv_WearHeld())
    {
        Hud_Message("Your hammer broke");
        Sound_Play(SND_TOOL_BREAK);
    }
}

static void FireBow(void)
{
    float o[3], d[3];
    if (s_bow_wait > 0.f) return;
    if (!Surv_CountItem(ITEM_ARROW)) { Hud_Message("No arrows"); return; }
    s_bow_wait = BOW_SECONDS;
    Surv_RemoveItem(ITEM_ARROW, 1);
    LookRay(&s_player, s_player.rx, s_player.ry, o, d);
    Mob_Arrow(o, d);
    Sound_Play(SND_BOW);
    if (Surv_WearHeld())
    {
        Hud_Message("Your bow broke");
        Sound_Play(SND_TOOL_BREAK);
    }
}

/* Crafting stations within 4 blocks of the player */
static int NearbyStations(void)
{
    int px = FastRound(s_player.x), py = FastRound(s_player.y);
    int pz = FastRound(s_player.z);
    int x, y, z, w, found = 0;
    for (y = py - 3; y <= py + 2; y++)
        for (x = px - 4; x <= px + 4; x++)
            for (z = pz - 4; z <= pz + 4; z++)
            {
                w = Chunks_GetBlock(x, y, z);
                if (w == WORKBENCH) found |= STATION_WORKBENCH;
                if (is_burning(w))  found |= STATION_FIRE;
            }
    return found;
}

static void StopMining(void)
{
    s_mining = 0;
    s_mine_time = 0.f;
    s_mine_valid = 0;
}

static void OpenInventory(int tab)
{
    StopMining();
    Sound_Play(SND_UI_OPEN);
    Hud_InvOpen(tab, NearbyStations());
    s_eState = STATE_INVENTORY;
}

/* A mob in front of the targeted block takes the crosshair                */
static void UpdateMobTarget(float reach)
{
    float o[3], d[3], t, block, lo[3], hi[3];
    int   i;

    LookRay(&s_player, s_player.rx, s_player.ry, o, d);
    i = Mob_Cast(o, d, reach < MOB_REACH ? reach : MOB_REACH, &t);
    if (i >= 0 && s_player.hit)
    {
        lo[0] = (float)s_player.hx - 0.5f; hi[0] = lo[0] + 1.0f;
        lo[1] = (float)s_player.hy - 0.5f; hi[1] = lo[1] + 1.0f;
        lo[2] = (float)s_player.hz - 0.5f; hi[2] = lo[2] + 1.0f;
        if (!is_plant(Chunks_GetBlock(s_player.hx, s_player.hy, s_player.hz)) &&
            RayBox(o, d, lo, hi, reach, &block) && block < t) i = -1;
    }
    s_target_mob = i;
    if (i >= 0) s_player.hit = 0;
}

/* Hold LT to keep hitting.  Returns 1 if LT is taken by the fight.        */
static int UpdateAttack(WORD btns, float dt)
{
    int survival = (g_game_mode == MODE_SURVIVAL);
    s_attack_wait -= dt;
    /* A swing at nothing */
    if (survival && s_target_mob < 0 && !s_player.hit &&
        (btns & ~s_last_btns & CRAFT_BTN_BREAK))
        Sound_PlayAny(SND_SWING1, 2);
    s_last_btns = btns;
    if (s_target_mob < 0 || !(btns & CRAFT_BTN_BREAK)) return 0;
    if (s_mining) return 0;                 /* a mob walked into the way   */
    if (s_attack_wait > 0.0f) return 1;
    s_attack_wait = ATTACK_SECONDS;
    Sound_PlayAny(SND_HIT1, 2);
    Mob_Hit(s_target_mob, !survival ? 20 : Mob_IsSentinel(s_target_mob) ?
        Surv_StoneDamage(Surv_HeldId()) : Surv_AttackDamage(Surv_HeldId()),
        sinf(s_player.rx), -cosf(s_player.rx));
    if (survival)
    {
        if (Surv_WearHeld())
        {
            Hud_Message("Your weapon broke");
            Sound_Play(SND_TOOL_BREAK);
        }
        Surv_Exhaust(0.05f);
    }
    return 1;
}

static void UpdateMobs(float dt, float daylight)
{
    MobPlayer p;
    MobBlow   blow;
    float     len;
    int       got;

    p.x = s_player.x;
    p.y = s_player.y - FEET_BELOW;
    p.z = s_player.z;
    p.eye = FEET_BELOW - EYE_OFFSET;
    p.rx = s_player.rx;
    p.prey = (g_game_mode == MODE_SURVIVAL && g_surv.health > 0);
    p.lure = p.prey && Mob_Food(Surv_HeldId());
    Mob_Update(dt, &p, daylight, &blow);

    s_safe -= dt;
    s_flash -= dt;
    if (!p.prey) return;
    if (blow.damage && s_safe <= 0.0f)
    {
        s_safe = SAFE_SECONDS;
        if (Surv_Struck(blow.damage)) { Hud_Message("Your armor broke"); Sound_Play(SND_TOOL_BREAK); }
        len = sqrtf(blow.push_x * blow.push_x + blow.push_z * blow.push_z);
        if (len > 0.001f)
        {
            s_push_x = blow.push_x / len * 7.0f;
            s_push_z = blow.push_z / len * 7.0f;
        }
        if (s_player.ground) { s_player.vy = 4.0f; s_player.ground = 0; }
    }
    got = Drop_Update(dt, p.x, p.y, p.z);
    if (got > 0)
    {
        Hud_Message(Surv_ItemName(got));
        Sound_Play(SND_PICKUP);
    }
    if (got < 0) Hud_Message("Inventory full");
}

static void UpdateCreativeActions(WORD pressed)
{
    if ((pressed & CRAFT_BTN_BREAK) && s_player.hit &&
        CanBreak(s_player.hx, s_player.hy, s_player.hz))
        BreakBlock(s_player.hx, s_player.hy, s_player.hz);
    if ((pressed & CRAFT_BTN_PLACE) && !UseBlock())
    {
        int id = items[s_player.item];
        if (id == ITEM_BUCKET || id == ITEM_WATER_BUCKET) UseBucket(id);
        else if (id == LILY) PlaceLily();
        else if (s_player.hit) PlaceBlock(s_player.fx, s_player.fy, s_player.fz, items[s_player.item]);
    }
    if (pressed & CRAFT_BTN_ITEM_NEXT) s_player.item = (s_player.item + 1) % item_count;
    if (pressed & CRAFT_BTN_ITEM_PREV) s_player.item = (s_player.item + item_count - 1) % item_count;
}

static void UpdateSurvivalActions(WORD btns, WORD pressed, float dt)
{
    /* Hold to mine.  The block stays selected while the aim is on or near
       it, and keeps its progress for a moment after the aim slips off. */
    s_mining = 0;
    if (btns & CRAFT_BTN_BREAK)
    {
        if (s_mine_valid && s_mine_idle == 0.f &&
            WorldBlock(s_mine_x, s_mine_y, s_mine_z) != EMPTY &&
            MineTargetHeld(SURVIVAL_REACH + MINE_STICKY))
        {
            s_player.hit = 1;
            s_player.hx = s_mine_x;
            s_player.hy = s_mine_y;
            s_player.hz = s_mine_z;
        }
        if (s_player.hit && !CanBreak(s_player.hx, s_player.hy, s_player.hz))
            Hud_Message("Bedrock cannot be mined");
        else if (s_player.hit)
        {
            int   w = Chunks_GetBlock(s_player.hx, s_player.hy, s_player.hz);
            int   held = Surv_HeldId();
            float need = Surv_BreakTime(w, held);

            if (!s_mine_valid || s_mine_x != s_player.hx ||
                s_mine_y != s_player.hy || s_mine_z != s_player.hz)
            {
                s_mine_x = s_player.hx;
                s_mine_y = s_player.hy;
                s_mine_z = s_player.hz;
                s_mine_valid = 1;
                s_mine_time = 0.f;
                if (!Surv_CanHarvest(w, held))
                    Hud_Message(Surv_NeededTool(w));
            }
            s_mining = 1;
            s_mine_idle = 0.f;
            s_mine_time += dt;
            s_dig_wait -= dt;
            if (s_dig_wait <= 0.f)
            {
                s_dig_wait = DIG_SECONDS;
                Sound_Dig(w);
                Mob_Noise(s_player.x, s_player.y - FEET_BELOW, s_player.z, NOISE_DIG);
            }
            s_swing += dt * 14.f;
            if (s_mine_time >= need)
            {
                s_mine_time = 0.f;
                s_mine_valid = 0;
                BreakBlock(s_player.hx, s_player.hy, s_player.hz);
            }
        }
    }
    if (!s_mining)
    {
        s_swing = 0.f;
        s_dig_wait = 0.f;
        s_mine_idle += dt;
        if (s_mine_idle > MINE_GRACE) s_mine_valid = 0;
    }

    if (pressed & CRAFT_BTN_PLACE)
    {
        int held = Surv_HeldId();
        if (UseMob() || UseBlock()) return;
        if ((held == ITEM_BUCKET || held == ITEM_WATER_BUCKET) && UseBucket(held)) return;
        if (held == ITEM_KNUCKLE && Fertilize()) return;
        if (Surv_ArmorSlot(held) >= 0)
        {
            Surv_Equip(&g_surv.slot[g_surv.selected]);
            Hud_Message(Surv_ItemName(held));
            Sound_Play(SND_CRAFT);
            return;
        }
        if (held == LILY) { if (PlaceLily()) Surv_UseHeldOne(); return; }
        if (held == ITEM_PAGE) { ReadPage(); return; }
        if (held == ITEM_COMPASS) { Hud_Message("It points to your bed"); return; }
        if (held == ITEM_BOW) FireBow();
        else if (held == ITEM_HAMMER) Strike();
        else if (held == ITEM_BANDAGE || held == ITEM_POULTICE)
        {
            if (Surv_Heal(held == ITEM_BANDAGE ? 8 : 5)) { Surv_UseHeldOne(); Sound_Play(SND_HEAL); }
            else Hud_Message("You are not hurt");
        }
        else if ((held == ITEM_CARROT || held == ITEM_POTATO) && s_player.hit &&
            is_soil(WorldBlock(s_player.fx, s_player.fy - 1, s_player.fz)) &&
            PlaceBlock(s_player.fx, s_player.fy, s_player.fz, held))
        {
            Surv_NotePlaced(held);
            Surv_UseHeldOne();
        }
        else if (Surv_FoodValue(held))
        {
            if (Surv_Eat()) Sound_PlayAny(SND_EAT1, 2);
            else Hud_Message("Not hungry");
        }
        else if (s_player.hit && Surv_ItemIsBlock(held))
        {
            if (PlaceBlock(s_player.fx, s_player.fy, s_player.fz, held))
            {
                Surv_NotePlaced(held);
                Surv_UseHeldOne();
            }
        }
    }

    if (pressed & CRAFT_BTN_ITEM_NEXT) g_surv.selected = (g_surv.selected + 1) % INV_HOTBAR;
    if (pressed & CRAFT_BTN_ITEM_PREV) g_surv.selected = (g_surv.selected + INV_HOTBAR - 1) % INV_HOTBAR;
    if (pressed & (CRAFT_BTN_ITEM_NEXT | CRAFT_BTN_ITEM_PREV))
    {
        s_mine_time = 0.f;
        if (Surv_HeldId()) Hud_Message(Surv_ItemName(Surv_HeldId()));
    }
    if (pressed & BTN_X) OpenInventory(HUD_TAB_ITEMS);
}

/* =========================================================================
   Sky colours -- zenith (top) and horizon (bottom)
   Day:   zenith = deep blue (0x87,0xCE,0xEB)
          horizon = pale blue-white (0xC8,0xE8,0xFF)
   Night: zenith = near black (0x05,0x05,0x18)
          horizon = dark navy  (0x10,0x10,0x28)
========================================================================= */

/* 0 in the open, and 1 in a cave.  Distant parts of caves are not built (see
   FINE_RADIUS in chunks.cpp), so darkness closes in before they are due.    */
static float s_gloom = 0.0f;
#define GLOOM_SECONDS  1.5f
#define CAVE_SIGHT     30.0f

static void UpdateGloom(float dt)
{
    int x = FastRound(s_player.x), y = FastRound(s_player.y), z = FastRound(s_player.z);
    int sun, torch, deep;
    Chunks_Light(x, y, z, &sun, &torch);
    deep = sun == 0 && y + 3 < Chunks_HighestBlock(x, z);
    s_gloom += (deep ? dt : -dt) / GLOOM_SECONDS;
    if (s_gloom > 1.f) s_gloom = 1.f;
    if (s_gloom < 0.f) s_gloom = 0.f;
}

/* Morning mist near lakes.  It only moves the fog closer and pales its
   colour, so it costs no memory and next to no time.                        */
static float s_mist = 0.0f;
static int   s_mist_wet = 0, s_mist_tries = 0, s_mist_today = 1, s_mist_was_dawn = 0;
#define MIST_FROM   0.72f           /* of the day: first light              */
#define MIST_TO     0.90f

static void UpdateMist(float dt)
{
    int   dawn = s_day_time > MIST_FROM && s_day_time < MIST_TO;
    float want = 0.f, step = dt / 12.f, high;
    if (dawn && !s_mist_was_dawn) s_mist_today = GetTickCount() % 5 < 3;   /* 3 of 5 mornings */
    s_mist_was_dawn = dawn;
    if (dawn && s_mist_today && s_gloom <= 0.f && !s_eye_water)
    {
        /* One column per frame: is this a place with water?                */
        unsigned r = GetTickCount() * 2654435761u;
        int x = FastRound(s_player.x) + (int)((r >> 8) % 49) - 24;
        int z = FastRound(s_player.z) + (int)((r >> 20) % 49) - 24;
        s_mist_wet += is_water(Chunks_GetBlock(x, WATER_TOP + world_base(), z)) ? 1 : 0;
        if (++s_mist_tries >= 128) { s_mist_tries /= 2; s_mist_wet /= 2; }
        want = s_mist_tries > 16 ? (float)s_mist_wet * 5.f / (float)s_mist_tries : 0.f;
        if (want > 1.f) want = 1.f;
        /* Thin on the hills */
        high = (s_player.y - (float)(SHORE_Y + world_base()) - 4.f) / 12.f;
        if (high > 1.f) high = 1.f;
        if (high > 0.f) want *= 1.f - high;
    }
    if (s_mist < want) { s_mist += step; if (s_mist > want) s_mist = want; }
    if (s_mist > want) { s_mist -= step; if (s_mist < want) s_mist = want; }
}

static D3DCOLOR Pale(D3DCOLOR c)
{
    int r = (c >> 16) & 0xFF, g = (c >> 8) & 0xFF, b = c & 0xFF;
    int l = (r + g * 2 + b) / 4 + 12;
    float k = s_mist * 0.6f;
    if (l > 255) l = 255;
    return D3DCOLOR_XRGB((BYTE)(r + (l - r) * k), (BYTE)(g + (l - g) * k), (BYTE)(b + (l - b) * k));
}

static D3DCOLOR Gloom(D3DCOLOR c)
{
    float k = 1.f - s_gloom;
    return D3DCOLOR_XRGB((BYTE)(((c >> 16) & 0xFF) * k), (BYTE)(((c >> 8) & 0xFF) * k),
        (BYTE)((c & 0xFF) * k));
}

/* Time of day, clouds, and lightning */
static float ViewDaylight(void) { return Weather_Daylight(Daylight()); }

static D3DCOLOR SkyColor(float daylight)
{
    /* Zenith -- deeper blue */
    BYTE r = (BYTE)(0x87 * daylight + 0x05 * (1.f - daylight));
    BYTE g = (BYTE)(0xCE * daylight + 0x05 * (1.f - daylight));
    BYTE b = (BYTE)(0xEB * daylight + 0x18 * (1.f - daylight));
    return Gloom(Pale(Weather_SkyTint(D3DCOLOR_XRGB(r, g, b))));
}

static D3DCOLOR SkyHorizon(float daylight)
{
    /* Horizon -- lighter/warmer, blends to fog colour */
    BYTE r = (BYTE)(0xC8 * daylight + 0x10 * (1.f - daylight));
    BYTE g = (BYTE)(0xE8 * daylight + 0x10 * (1.f - daylight));
    BYTE b = (BYTE)(0xFF * daylight + 0x28 * (1.f - daylight));
    return Gloom(Pale(Weather_SkyTint(D3DCOLOR_XRGB(r, g, b))));
}

/* =========================================================================
   State: PLAY update
========================================================================= */

static float Daylight(void)
{
    return (cosf(s_day_time * PI * 2.f) + 1.f) * 0.5f;
}

static D3DCOLOR WaterFog(float daylight)
{
    float k = 0.25f + 0.75f * daylight;
    return D3DCOLOR_XRGB((BYTE)(24.f * k), (BYTE)(70.f * k), (BYTE)(150.f * k));
}

/* What to clear the screen to */
static D3DCOLOR Backdrop(float daylight)
{
    return s_eye_water ? WaterFog(daylight) : SkyHorizon(daylight);
}

/* Sky, fog, and terrain -- shared by every in-game screen */
static void World_Draw(float daylight, float fov)
{
    float range = (float)(g_view_distance * CHUNK_SIZE);
    float wet = Weather_Strength();
    if (s_eye_water)
        Render_SetFog(0.f, 18.f, WaterFog(daylight));
    else
    {
        float from = range * (0.5f - 0.25f * wet), to = range * (0.85f - 0.15f * wet);
        from += (6.f - from) * s_mist * 0.9f;
        to += (range * 0.5f - to) * s_mist;
        from += (8.f - from) * s_gloom;
        to += (CAVE_SIGHT - to) * s_gloom;
        Render_SetFog(from, to, SkyHorizon(daylight));
    }
    if (!s_eye_water) Sky_Draw(daylight, s_player.ry, fov);
    Chunks_Draw(s_player.x, s_player.y - EYE_OFFSET, s_player.z,
        s_player.rx, s_player.ry, fov, daylight,
        s_gloom >= 1.f ? 1 : g_view_distance);
    Mob_Draw(daylight);
    Drop_Draw(daylight);
    Fire_Draw();
    if (!s_eye_water && s_gloom < 1.f) Ambient_Draw(daylight);
    Chunks_DrawWater(daylight);
    if (!s_eye_water) Fire_DrawSmoke(daylight);
    if (!s_eye_water) Weather_Draw(daylight, s_player.rx);
}

/* Air under water, in survival */
static void Breathe(float dt)
{
    if (!s_eye_water || g_game_mode != MODE_SURVIVAL)
    {
        s_breath += dt * 4.f;
        if (s_breath > BREATH_SECONDS) s_breath = BREATH_SECONDS;
        s_drown = 0.f;
        return;
    }
    s_breath -= dt;
    if (s_breath > 0.f) return;
    s_breath = 0.f;
    s_drown += dt;
    if (s_drown < 1.f) return;
    s_drown = 0.f;
    Surv_Damage(2);
}

/* Footsteps, and now and then a bird or a cricket under the open sky        */
static void WorldSounds(int walking, float dt)
{
    int x = FastRound(s_player.x), z = FastRound(s_player.z);
    int feet = FastFloor(s_player.y - FEET_BELOW), sun, torch;

    Sound_Listener(s_player.x, s_player.y, s_player.z);
    /* ground flickers for single frames on flat floors */
    s_air = s_player.ground ? 0.f : s_air + dt;
    if (walking && s_in_water && !s_player.flying)
    {
        s_walked += WALK_SPEED * 0.5f * dt;
        if (s_walked >= STEP_BLOCKS) { s_walked = 0.f; Sound_Play(SND_SWIM); }
    }
    else if (walking && s_air < 0.12f && !s_player.flying)
    {
        s_walked += WALK_SPEED * dt;
        if (s_walked >= STEP_BLOCKS)
        {
            int w = WorldBlock(x, feet, z);
            s_walked = 0.f;
            if (w != EMPTY && !is_plant(w) && !is_water(w)) Sound_Step(w);
            Mob_Noise(s_player.x, s_player.y - FEET_BELOW, s_player.z, NOISE_STEP);
        }
    }
    else s_walked = STEP_BLOCKS * 0.6f;

    s_ambient_wait -= dt;
    if (s_ambient_wait > 0.f) return;
    s_ambient_wait = 9.f + (float)(GetTickCount() % 17);
    Chunks_Light(x, FastRound(s_player.y), z, &sun, &torch);
    if (sun == 0 && FastRound(s_player.y) + 4 < Chunks_HighestBlock(x, z))
    {
        /* Water drips somewhere in the cave */
        Sound_PlayAt(SND_DRIP1, 2, s_player.x + (float)(GetTickCount() % 13) - 6.f,
            s_player.y + 2.f, s_player.z + (float)(GetTickCount() % 11) - 5.f, 1.f);
        return;
    }
    if (sun < 13 || Weather_Strength() > 0.2f) return;
    if (Daylight() > 0.6f) Sound_PlayAny(SND_BIRD1, 2);
    else if (Daylight() < 0.3f) Sound_Play(SND_CRICKET);
}

/* One line when a third is left, and one when it is empty                    */
static int s_last_hunger = HUNGER_MAX;
static void HungerTips(void)
{
    int now = g_surv.hunger;
    if (now < s_last_hunger)
    {
        if (now == HUNGER_MAX / 3) Hud_Message("You are getting hungry");
        if (now == 0) Hud_Message("Eat something soon. You no longer heal");
    }
    s_last_hunger = now;
}

/* Walking against a single block for a moment leads up onto it            */
#define CLIMB_WAIT   0.22f          /* seconds of walking against it        */
#define CLIMB_RATE   5.5f           /* blocks per second                    */
#define CLIMB_LIMIT  0.5f           /* seconds, then it has failed          */
static float s_climb_wait = 0.f;
static float s_climb = 0.f;         /* seconds left, or 0                   */
static float s_climb_to = 0.f;      /* height of the feet at the end        */

/* dx and dz are the direction of the walk, 1 long.  Returns 1 and the height
   of the block ahead if there is room to stand on it.                      */
static int StepAhead(float dx, float dz, float* top)
{
    int y = FastFloor(s_player.y - FEET_BELOW + 0.55f);     /* at the feet  */
    int x0 = FastRound(s_player.x), z0 = FastRound(s_player.z);
    int x = FastRound(s_player.x + dx * 0.55f), z = FastRound(s_player.z + dz * 0.55f);
    int w;
    /* Around a corner, the side that is in the way counts                  */
    if (x != x0 && z != z0)
    {
        if (CubeAt(x, y, z0)) z = z0;
        else if (CubeAt(x0, y, z)) x = x0;
    }
    if (x == x0 && z == z0) return 0;
    w = WorldBlock(x, y, z);
    /* Fences and doors keep people out                                     */
    if (!CubeAt(x, y, z) || is_shape(w)) return 0;
    if (SolidAt(x, y + 1, z) || SolidAt(x, y + 2, z) || SolidAt(x0, y + 2, z0)) return 0;
    *top = (float)y + 0.5f;
    return 1;
}

static void UpdateClimb(float dt, float dx, float dz, float moved, float wanted)
{
    float top;
    if (s_climb > 0.f)
    {
        s_climb -= dt;
        if ((!dx && !dz) || s_player.y - FEET_BELOW >= s_climb_to) s_climb = 0.f;
        if (s_climb <= 0.f) s_climb = s_climb_wait = 0.f;
        return;
    }
    if ((!dx && !dz) || !s_player.ground || s_player.flying || s_in_water || s_mining ||
        moved > wanted * 0.5f || !StepAhead(dx, dz, &top))
    {
        s_climb_wait = 0.f;
        return;
    }
    s_climb_wait += dt;
    if (s_climb_wait < CLIMB_WAIT) return;
    s_climb = CLIMB_LIMIT;
    s_climb_to = top;
    if (g_game_mode == MODE_SURVIVAL) Surv_Exhaust(0.02f);
}

static void Play_Update(float dt)
{
    WORD  btns, pressed, act_btns, act_pressed;
    int   lx_raw, ly_raw, rx_raw, ry_raw;
    float lx, ly, daylight, fov, lookx, looky, look;
    float mvx, mvy, mvz, speed, ut, walk_x, walk_z, from_x, from_z;
    int   sz, sx, step, estimate, i, hits, survival;

    PumpInput();
    btns = GetButtons();
    pressed = btns & ~s_wPrevBtns;
    s_wPrevBtns = btns;

    GetSticks(lx_raw, ly_raw, rx_raw, ry_raw);
    lx = (float)lx_raw / 32767.f;
    ly = (float)ly_raw / 32767.f;

    /* Look */
    LookInput(&lookx, &looky);
    look = dt;
    if (btns & CRAFT_BTN_ZOOM) look *= ZOOM_FOV / NORMAL_FOV;
    if (s_mining) look *= LOOK_MINING;
    s_player.rx += lookx * LOOK_YAW * look;
    s_player.ry += looky * LOOK_PITCH * look;
    if (s_player.rx > PI) s_player.rx -= PI * 2.f;
    if (s_player.rx < -PI) s_player.rx += PI * 2.f;
    if (s_player.ry > PI * 0.499f) s_player.ry = PI * 0.499f;
    if (s_player.ry < -PI * 0.499f) s_player.ry = -PI * 0.499f;

    /* Fly toggle */
    if ((pressed & CRAFT_BTN_FLY) && g_game_mode == MODE_CREATIVE)
    {
        s_player.flying = !s_player.flying; s_player.vy = 0.f;
    }

    /* Convert analog stick to integer -1/0/1 matching original Craft.
       This makes strafe angle calculation identical to keyboard input.  */
    sz = (ly < -STICK_DEAD) ? 1 : (ly > STICK_DEAD) ? -1 : 0; /* fwd */
    sx = (lx > STICK_DEAD) ? 1 : (lx < -STICK_DEAD) ? -1 : 0; /* rt  */

    /* get_motion_vector -- direct port from original Craft main.c       */
    mvx = 0.f; mvy = 0.f; mvz = 0.f;
    if (sz || sx)
    {
        float strafe = atan2f((float)sz, (float)sx);
        if (s_player.flying)
        {
            float m = cosf(s_player.ry);
            float yf = sinf(s_player.ry);
            if (sx && !sz) { yf = 0.f; m = 1.f; }
            if (sz > 0) { yf = -yf; }
            mvx = cosf(s_player.rx + strafe) * m;
            mvy = yf;
            mvz = sinf(s_player.rx + strafe) * m;
        }
        else
        {
            mvx = cosf(s_player.rx + strafe);
            mvz = sinf(s_player.rx + strafe);
        }
    }

    /* Water */
    {
        int x = FastRound(s_player.x), z = FastRound(s_player.z), was = s_in_water;
        float feet = s_player.y - FEET_BELOW;
        s_in_water = is_water(WorldBlock(x, FastFloor(feet + 0.85f), z));
        s_eye_water = is_water(WorldBlock(x, FastFloor(s_player.y - EYE_OFFSET + 0.5f), z));
        if (s_in_water && !was && s_player.vy < -3.f) Sound_Play(SND_SPLASH);
    }

    /* Jump / fly vertical */
    if (!s_player.flying && s_in_water)
    {
        /* Sink slowly, or swim up while A is held.  At the surface, A also
           climbs onto the shore.                                        */
        if (btns & CRAFT_BTN_JUMP)
        {
            int fx = FastRound(s_player.x + mvx * 0.7f), fz = FastRound(s_player.z + mvz * 0.7f);
            int fy = FastFloor(s_player.y - FEET_BELOW + 0.85f);
            int ashore = !s_eye_water && (sz || sx) &&
                (SolidAt(fx, fy, fz) || SolidAt(fx, fy + 1, fz)) && !SolidAt(fx, fy + 2, fz);
            s_player.vy = ashore ? DY_SHORE : SWIM_UP;
        }
        else if (s_player.vy < -SINK_SPEED) s_player.vy = -SINK_SPEED;
    }
    else if (!s_player.flying)
    {
        if ((pressed & CRAFT_BTN_JUMP) && s_player.ground)
        {
            s_player.vy = DY_JUMP; s_player.ground = 0;
            if (g_game_mode == MODE_SURVIVAL) Surv_Exhaust(0.03f);
        }
    }
    else
    {
        s_player.vy = 0.f;
        if (btns & CRAFT_BTN_JUMP)    mvy = 1.f;
        if (btns & CRAFT_BTN_DESCEND) mvy = -1.f;
    }

    /* Sub-stepped movement -- direct port of original Craft physics.
       Minimum 8 sub-steps; more at high speeds to prevent tunnelling.
       Gravity accumulates in s_player.vy (matches original's dy var).  */
    speed = s_player.flying ? FLY_SPEED : s_in_water ? WALK_SPEED * 0.6f : WALK_SPEED;
    estimate = (int)(sqrtf(
        mvx * speed * mvx * speed +
        (mvy * speed + fabsf(s_player.vy) * 2.f) *
        (mvy * speed + fabsf(s_player.vy) * 2.f) +
        mvz * speed * mvz * speed) * dt * 8.f + 0.5f);
    step = (estimate > 8) ? estimate : 8;
    /* Hold still until the ground under the player has loaded          */
    if (!Chunks_IsLoaded(FastRound(s_player.x), FastRound(s_player.z)))
        step = 0;
    ut = step ? dt / (float)step : 0.f;
    mvx = (mvx * speed + s_push_x) * ut;
    mvy = mvy * ut * speed;
    mvz = (mvz * speed + s_push_z) * ut;
    /* A blow pushes the player for a moment                            */
    {
        float keep = 1.f - dt * 8.f;
        if (keep < 0.f) keep = 0.f;
        s_push_x *= keep;
        s_push_z *= keep;
    }

    walk_x = mvx * (float)step;
    walk_z = mvz * (float)step;
    from_x = s_player.x;
    from_z = s_player.z;
    for (i = 0; i < step; i++)
    {
        if (s_climb > 0.f && s_player.y - FEET_BELOW < s_climb_to)
        {
            s_player.vy = 0.f;
            s_player.y += CLIMB_RATE * ut;
            if (s_player.y - FEET_BELOW > s_climb_to) s_player.y = s_climb_to + FEET_BELOW;
        }
        else if (!s_player.flying)
        {
            s_player.vy -= ut * (s_in_water ? DY_GRAVITY * 0.35f : DY_GRAVITY);
            if (s_player.vy < -DY_MAX) s_player.vy = -DY_MAX;
        }
        s_player.x += mvx;
        s_player.y += mvy + s_player.vy * ut;
        s_player.z += mvz;
        hits = CollideParts(&s_player.x, &s_player.y, &s_player.z, s_player.vy, ut);
        hits |= Collide(&s_player.x, &s_player.y, &s_player.z);
        if ((hits & HIT_FLOOR) && s_player.vy <= 0.f)
        {
            if (s_player.vy < -7.f && !s_player.flying) Sound_Play(SND_LAND);
            if (g_game_mode == MODE_SURVIVAL && !s_player.flying)
            {
                int hurt = Surv_FallDamage(-s_player.vy);
                if (hurt) Surv_Damage(hurt);
            }
            s_player.vy = 0.f;
            s_player.ground = 1;
        }
        else if ((hits & HIT_CEILING) && s_player.vy > 0.f)
        {
            s_player.vy = 0.f;
        }
        else if (!hits)
        {
            s_player.ground = 0;
        }
    }

    /* Floor safety */
    if (s_player.y < (float)WORLD_Y_MIN + PLAYER_HEIGHT)
    {
        s_player.y = (float)WORLD_Y_MIN + PLAYER_HEIGHT; s_player.vy = 0.f; s_player.ground = 1;
    }

    {
        /* How far the player got, along the way that the stick points      */
        float len = sqrtf(walk_x * walk_x + walk_z * walk_z), dx = 0.f, dz = 0.f;
        if (len > 0.0001f && (sz || sx)) { dx = walk_x / len; dz = walk_z / len; }
        UpdateClimb(dt, dx, dz, (s_player.x - from_x) * dx + (s_player.z - from_z) * dz, len);
    }
    UpdateEye(dt);
    WorldSounds(sz || sx, dt);
    Breathe(dt);
    s_bow_wait -= dt;

    /* Block interaction */
    survival = (g_game_mode == MODE_SURVIVAL);
    UpdateHitTest(&s_player, survival ? SURVIVAL_REACH : REACH_DIST);
    UpdateMobTarget(survival ? SURVIVAL_REACH : REACH_DIST);
    act_btns = btns;
    act_pressed = pressed;
    if (UpdateAttack(btns, dt))
    {
        act_btns &= ~CRAFT_BTN_BREAK;
        act_pressed &= ~CRAFT_BTN_BREAK;
    }
    if (survival)
    {
        UpdateSurvivalActions(act_btns, act_pressed, dt);
        Surv_Update(dt, sz || sx);
    }
    else
    {
        UpdateCreativeActions(act_pressed);
    }
    UpdateMobs(dt, Daylight());
    if (survival)
    {
        if (g_surv.health < s_last_health)
        {
            s_flash = FLASH_SECONDS;
            Sound_Play(SND_HURT);
            Sound_PlayAny(SND_GASP1, 2);
        }
        HungerTips();
        Hazards(dt);
        Hud_Compass(atan2f(g_surv.spawn_x - s_player.x, -(g_surv.spawn_z - s_player.z)) - s_player.rx);
        /* Standing in a campfire */
        s_burn_wait -= dt;
        if (s_burn_wait <= 0.f && !Surv_CountItem(ITEM_EMBER) && is_burning(WorldBlock(FastRound(s_player.x),
            FastFloor(s_player.y - FEET_BELOW + 0.6f), FastRound(s_player.z))))
        {
            s_burn_wait = 1.f;
            Surv_Damage(1);
        }
        s_last_health = g_surv.health;
        if (g_surv.health <= 0)
        {
            s_mining = 0;
            s_flash = 0.f;
            s_eState = STATE_DEAD;
        }
    }
    UpdateGloom(dt);
    UpdateMist(dt);
    if (s_gloom < 1.f)
        Ambient_Update(dt, s_player.x, s_player.y - EYE_OFFSET, s_player.z, Daylight());
    Sonar_Update(dt);
    Hud_Update(dt);
    Map_Update(s_player.x, s_player.y - EYE_OFFSET, s_player.z, s_gloom > 0.5f);
    if (pressed & CRAFT_BTN_INFO) s_show_info = !s_show_info;

    /* Chunks */
    Weather_Update(dt, s_player.x, s_player.y - EYE_OFFSET, s_player.z, s_eye_water);
    Water_Update(dt);
    Fire_Update(dt, s_player.x, s_player.y, s_player.z);
    Grow_Update(dt, s_player.x, s_player.y, s_player.z);
    Chunks_Update(s_player.x, s_player.z, g_view_distance);

    /* Autosave: one edited chunk per frame, then the small state files  */
    s_commit_timer += dt;
    if (s_commit_timer >= (float)COMMIT_INTERVAL)
    {
        s_autosave = 1;
        s_commit_timer = 0.f;
    }
    if (s_autosave && !Chunks_FlushOne())
    {
        SaveCurrentGameState();
        s_autosave = 0;
    }
    if (ChunkCache_ServiceWrites() | Stream_TakeSaveError())
        Hud_Message("Save failed. Is the disk full?");
    if (Chunks_TakeReadError())
        Hud_Message("Some land could not be read. Changes there are not saved.");

    /* Day/night */
    if (s_day_time < MORNING && s_day_time + dt / (float)DAY_LENGTH >= MORNING) s_days++;
    s_day_time += dt / (float)DAY_LENGTH;
    s_played += dt;
    Smelt_Update(dt);
    if (s_day_time > 1.f) s_day_time -= 1.f;
    daylight = ViewDaylight();

    /* Draw */
    fov = (btns & CRAFT_BTN_ZOOM) ? ZOOM_FOV : NORMAL_FOV;
    Render_BeginFrame(Backdrop(daylight));
    World_Draw(daylight, fov);
    if (g_show_wireframe) DrawWireframe(&s_player);
    if (g_show_item)
        Hud_DrawHeld(survival ? Surv_HeldId() : items[s_player.item],
            Chunks_LightColor(FastRound(s_player.x), FastRound(s_player.y),
                FastRound(s_player.z), daylight), s_mining ? s_swing :
            s_attack_wait > ATTACK_SECONDS - ATTACK_SWING ?
            (ATTACK_SECONDS - s_attack_wait) * (PI / ATTACK_SWING) : 0.f);
    if (survival) Hud_DrawHurt(s_flash / FLASH_SECONDS);
    if (g_show_crosshairs) Hud_DrawCrosshair();
    if (survival)
    {
        if (s_mining)
        {
            int w = Chunks_GetBlock(s_mine_x, s_mine_y, s_mine_z);
            Hud_DrawProgress(s_mine_time / Surv_BreakTime(w, Surv_HeldId()),
                Surv_CanHarvest(w, Surv_HeldId()));
        }
        Hud_DrawSurvival();
        if (s_breath < BREATH_SECONDS) Hud_DrawAir(s_breath / BREATH_SECONDS);
    }
    else
    {
        Hud_DrawMessage();
    }
    Hud_DrawMap(s_player.x, s_player.z, s_player.rx, survival);
    if (s_show_info) Hud_DrawInfo();
    FadeDraw();
    Render_EndFrame();
}

/* =========================================================================
   Save / resume helpers
========================================================================= */

static void SaveCurrentGameState(void)
{
    CCSaveState ss;
    char   mb[4];
    int    left = Weather_SecondsLeft() / 4;

    ss.x = s_player.x;
    ss.y = s_player.y;
    ss.z = s_player.z;
    ss.rx = s_player.rx;
    ss.ry = s_player.ry;
    ss.day_time = s_day_time;

    ChunkCache_SaveState(&ss);

    if (g_game_mode == MODE_SURVIVAL)
        Surv_Save(s_world_seed);
    Mob_Save(s_world_seed);
    Chest_Save(s_world_seed);
    Fire_Save(s_world_seed);
    Smelt_Save(s_world_seed);
    Slot_Save(world_biome(FastRound(s_player.x), FastRound(s_player.z)), s_days, (int)s_played);

    /* Chunks are queued by now, so migrated v1.1 edits can leave craft.db */
    db_commit();

    /* Game mode, world generation, weather, and how long it lasts.  Files
       from before v1.7 have only the first byte, and v1.7 files have two. */
    mb[0] = (char)g_game_mode;
    mb[1] = (char)s_world_gen;
    mb[2] = (char)Weather_Kind();
    mb[3] = (char)(unsigned char)(left > 255 ? 255 : left);
    Stream_SaveFile(Slot_Path("mode.dat"), mb, 4);
}

/* Write everything now.  Used when leaving or saving the world.           */
static void SaveEverything(void)
{
    Trace_Phase(TRACE_MAIN, "saving");
    Trace("save: start");
    Chunks_FlushAll();
    SaveCurrentGameState();
    Stream_DrainWrites();       /* the player may turn the console off now  */
    s_autosave = 0;
    s_commit_timer = 0.f;
    Trace("save: done");
}

static void LoadGameMode(void)
{
    int  nr;
    char mb[4] = { MODE_CREATIVE, 0, 0, 0 };

    g_game_mode = MODE_CREATIVE;
    s_world_gen = WORLD_GEN_FIRST;
    s_load_weather = s_load_weather_left = 0;
    Stream_DrainWrites();
    if (Slot_ReadFile(Slot_Path("mode.dat"), mb, 4, &nr) > 0)
    {
        if (nr >= 1)
            g_game_mode = (mb[0] == MODE_SURVIVAL) ? MODE_SURVIVAL : MODE_CREATIVE;
        if (nr >= 2 && mb[1] >= WORLD_GEN_FIRST && mb[1] <= WORLD_GEN_LATEST)
            s_world_gen = mb[1];
        if (nr == 4)
        {
            s_load_weather = mb[2];
            s_load_weather_left = (int)(unsigned char)mb[3] * 4;
        }
    }
    /* The loading screen turns an older world into a new one: upgrade.h     */
    s_world_upgraded = s_world_gen < WORLD_GEN_LATEST;
}

static int LoadSavedGameState(CCSaveState* ss)
{
    float x, y, z, rx, ry;

    if (ChunkCache_LoadState(ss))
        return 1;

    if (get_db_enabled() && db_load_state(&x, &y, &z, &rx, &ry))
    {
        ss->x = x;
        ss->y = y;
        ss->z = z;
        ss->rx = rx;
        ss->ry = ry;
        ss->day_time = 0.25f;
        return 1;
    }

    return 0;
}

/* =========================================================================
   World files
========================================================================= */

static int s_open = -1;             /* slot whose files are open, or -1     */

/* Before any slot is copied, deleted, or changed.  Saving comes first, and
   is up to the caller.                                                     */
static void CloseWorld(void)
{
    if (s_open < 0) return;
    Chunks_ClearLoadedNoSave();
    Stream_DrainWrites();
    ChunkCache_Shutdown();
    db_close();
    s_open = -1;
}

/* Close the world without writing anything                                 */
static void AbandonWorld(void)
{
    Chunks_ClearLoadedNoSave();
    Stream_DrainWrites();
    ChunkCache_Shutdown();
    db_abandon();
    s_open = -1;
    s_autosave = 0;
    Mob_Clear();
    Drop_Clear();
}

/* Open the current slot with the seed that its world was made with.
   Returns 0 if its files cannot be read.                                   */
static int OpenWorld(void)
{
    if (s_open == Slot_Current()) return !Slot_ReadFailed();
    CloseWorld();
    /* A world from v1.1 may have no chunk file yet, and has this seed       */
    if (!ChunkCache_StoredSeed(&s_world_seed)) s_world_seed = WORLD_SEED;
    if (!ChunkCache_Init(s_world_seed)) return 0;
    db_enable();
    db_init(DB_PATH);
    s_open = Slot_Current();
    return !Slot_ReadFailed();
}

/* =========================================================================
   State_Enter
========================================================================= */

/* Move a new player to grass or snow, in rings around the middle of the
   first chunk                                                             */
static void FindDryLand(void);

/* Put the player on a floor near this height, for example in a room with a
   bed.  If there is none, use the surface.                                */
static void StandNear(float want_y)
{
    int x = FastRound(s_player.x), z = FastRound(s_player.z);
    int y = FastRound(want_y - FEET_BELOW + 0.5f), i;
    for (i = 0; i < 4; i++, y--)
    {
        if (!SolidAt(x, y - 1, z) || SolidAt(x, y, z) || SolidAt(x, y + 1, z)) continue;
        s_player.y = (float)y - 0.5f + FEET_BELOW + 0.05f;
        return;
    }
    i = Chunks_HighestBlock(x, z);
    if (i + 6 < world_ground(x, z))
    {
        /* The ground has opened up here since the last visit              */
        FindDryLand();
        i = Chunks_HighestBlock(FastRound(s_player.x), FastRound(s_player.z));
    }
    s_player.y = (float)(i + 2);
}

static void FindDryLand(void)
{
    int cx = FastRound(s_player.x), cz = FastRound(s_player.z);
    int r, x, z, w;
    for (r = 0; r <= 64; r += 2)
        for (x = cx - r; x <= cx + r; x += 2)
            for (z = cz - r; z <= cz + r; z += 2)
            {
                if (ABS(x - cx) != r && ABS(z - cz) != r) continue;
                if (!Chunks_IsLoaded(x, z)) continue;
                w = Chunks_GetBlock(x, Chunks_HighestBlock(x, z), z);
                if (w != GRASS && w != SNOW && w != SAND && w != CLAY &&
                    w != MUD && w != STONE && w != SLATE) continue;
                s_player.x = (float)x;
                s_player.z = (float)z;
                return;
            }
}

/* Back to the list of worlds.  The files are as they were, so the player can
   try again or use the backup.                                             */
static void LoadFailed(void)
{
    Trace("load: failed");
    AbandonWorld();
    s_loading_saved_label = 0;
    s_world_upgraded = 0;
    State_Enter(STATE_WORLDS);
    Menu_WorldsMessage(Slot_Problem());
    Sound_Play(SND_UI_ERROR);
}

static void State_Enter(GameState eNew)
{
    s_ePrevState = s_eState;
    s_eState = eNew;
    TraceN("enter state", (int)eNew);

    switch (eNew)
    {
    case STATE_TITLE:
        if (s_ePrevState == STATE_PLAY || s_ePrevState == STATE_PAUSED ||
            s_ePrevState == STATE_LOADING)
        {
            Audio_MusicStop();
            Audio_MusicPlayTitle();
        }
        else if (!Audio_MusicIsPlaying())
            Audio_MusicPlayTitle();
        break;

    case STATE_MAIN_MENU:
        if (s_ePrevState == STATE_PLAY || s_ePrevState == STATE_PAUSED ||
            s_ePrevState == STATE_LOADING)
        {
            Audio_MusicStop();
            Audio_MusicPlayTitle();
        }
        else if (!Audio_MusicIsPlaying())
            Audio_MusicPlayTitle();
        /* Reload font -- loading screen Font_Free may have invalidated it */
        Trace("menu: init");
        Hud_Init();
        Menu_Init(g_pd3dDevice, Chunks_GetAtlas());
        break;

    case STATE_WORLDS:
        if (s_ePrevState == STATE_LOADING)
        {
            /* The loading screen may have freed the fonts                  */
            Hud_Init();
            Menu_Init(g_pd3dDevice, Chunks_GetAtlas());
        }
        Menu_WorldsOpen();
        break;

    case STATE_SETTINGS:
        Menu_SettingsOpen();
        /* Music continues unchanged                                      */
        break;

    case STATE_HELP:
        /* Music continues unchanged                                      */
        break;

    case STATE_LOADING:
        TitleTex_Free();

        /* New Game keeps the generating-world progress bar.  Resume/Load Game
           gets a plain blocking message.  On cold boot the loader can start
           heavy chunk IO immediately after the fade reaches black, so draw and
           present the saved-world message before clearing/reloading chunks. */
        if (s_loading_saved_label)
            ShowSavedWorldLoadingScreen();
        else
            LoadingProgress(0, 100);

        Chunks_ClearLoadedNoSave();
        if (s_loading_resume && !OpenWorld()) { LoadFailed(); return; }

        memset(&s_player, 0, sizeof(s_player));
        s_player.item = 0;
        s_day_time = 0.80f;     /* morning                                */
        s_days = 1;
        s_played = 0.f;
        if (s_loading_resume && Slot_Info(Slot_Current()))
        {
            s_days = Slot_Info(Slot_Current())->days;
            s_played = (float)Slot_Info(Slot_Current())->seconds;
            if (s_days < 1) s_days = 1;
        }
        s_autosave = 0;
        s_mining = 0;
        s_mine_valid = 0;
        s_mine_time = 0.f;
        s_target_mob = -1;
        s_attack_wait = s_safe = s_flash = 0.f;
        s_push_x = s_push_z = 0.f;
        Mob_Clear();
        Drop_Clear();
        Hud_NewWorld();
        Water_Clear();
        Fire_Clear();
        Map_Clear();
        Grow_Clear();
        Chest_Clear();
        Smelt_Clear();
        Weather_Clear();
        s_breath = BREATH_SECONDS;
        s_in_water = s_eye_water = 0;
        s_gloom = s_mist = 0.f;
        Ambient_Clear();

        {
            CCSaveState ss;
            int loaded_saved_state = 0, lift = 0, upgraded;
            const int resumed = s_loading_resume;

            if (s_loading_resume && s_world_upgraded)
            {
                int from = s_world_gen;
                LoadingSetPhase(0, 50);
                upgraded = Upgrade_Run(s_world_seed, g_game_mode == MODE_SURVIVAL, from, LoadingProgressPhase);
                if (upgraded < 0) { LoadFailed(); return; }
                if (upgraded)
                {
                    if (WORLD_GEN_SHALLOW(from)) lift = DEEP_BASE;
                    s_world_gen = WORLD_GEN_LATEST;
                }
                else s_world_upgraded = -1;         /* it stays as it was   */
            }
            else Upgrade_LoadKept(s_world_seed);

            if (s_loading_resume)
                loaded_saved_state = LoadSavedGameState(&ss);
            if (Slot_ReadFailed()) { LoadFailed(); return; }

            if (loaded_saved_state)
            {
                s_player.x = ss.x;
                s_player.y = ss.y + (float)lift;
                s_player.z = ss.z;
                s_player.rx = ss.rx;
                s_player.ry = ss.ry;
                s_day_time = ss.day_time;
                Weather_Set(s_load_weather, s_load_weather_left);
                Fire_Load(s_world_seed);    /* before the chunks are built  */
                if (lift) Fire_Lift(lift);
            }
            else
            {
                s_loading_resume = 0;
                s_player.x = (float)(CHUNK_SIZE / 2);
                s_player.z = (float)(CHUNK_SIZE / 2);
                s_player.y = 80.f;
            }

            Chunks_SetWorld(s_world_seed, g_game_mode == MODE_SURVIVAL, s_world_gen);
            if (!loaded_saved_state)
            {
                int x = CHUNK_SIZE / 2, z = CHUNK_SIZE / 2;
                /* A world whose save.dat is gone goes on at the respawn point */
                if (resumed && g_game_mode == MODE_SURVIVAL && Surv_Load(s_world_seed))
                {
                    x = FastRound(g_surv.spawn_x);
                    z = FastRound(g_surv.spawn_z);
                }
                else
                    world_start((unsigned int)GetTickCount() * 2654435761u, &x, &z);
                s_player.x = (float)x;
                s_player.z = (float)z;
            }
            /* chunk work below updates progress via LoadingProgressPhase  */
            LoadingSetPhase(0, 100);
            Chunks_LoadAround(s_player.x, s_player.z, g_view_distance,
                LoadingProgressPhase);

            /* New caves may have opened under the player                   */
            if (loaded_saved_state && s_world_upgraded > 0 && !s_player.flying &&
                !Chunks_IsEdited(FastRound(s_player.x), FastRound(s_player.z)))
                StandNear(s_player.y);

            /* Snap Y to surface only on a new game. Saved Y is already exact. */
            if (!loaded_saved_state)
            {
                int hb;
                FindDryLand();
                hb = Chunks_HighestBlock(FastRound(s_player.x), FastRound(s_player.z));
                s_player.y = (float)(hb + 2);
            }

            if (g_game_mode == MODE_SURVIVAL &&
                (!resumed || !Surv_Load(s_world_seed)))
            {
                Surv_NewGame();
                g_surv.spawn_x = s_player.x;
                g_surv.spawn_y = s_player.y;
                g_surv.spawn_z = s_player.z;
            }
            else if (lift) g_surv.spawn_y += (float)lift;
            s_last_health = g_surv.health;
            if (resumed)
            {
                Chest_Load(s_world_seed);
                if (lift) Chest_Lift(lift);
                Smelt_Load(s_world_seed);
            }

            /* Animals of this world, or a first set for a new one.  Worlds
               from before v1.5 count as new here.                         */
            if (!resumed || !Mob_Load(s_world_seed))
            {
                MobPlayer p;
                memset(&p, 0, sizeof(p));
                p.x = s_player.x;
                p.y = s_player.y - FEET_BELOW;
                p.z = s_player.z;
                Mob_Populate(&p);
            }
            else if (s_world_upgraded > 0) { Mob_Lift((float)lift); Drop_Lift((float)lift); }
            /* Nothing of this world has been saved yet.  Leave it at that if
               part of it could not be read.                                */
            if (Slot_ReadFailed()) { LoadFailed(); return; }
            if (s_world_upgraded > 0)
            {
                SaveEverything();
                Slot_UpgradeDone();
                Hud_Message("This world now has the new lands");
            }
            if (s_world_upgraded < 0) Hud_Message(Slot_Problem()[0] ? Slot_Problem() : "This world could not be upgraded");
            {
                const char* damaged = Slot_TakeDamaged();
                if (damaged) Hud_Message(damaged);
            }
            s_world_upgraded = 0;
            if (Mobdef_Failed()) Hud_Message("Mob files are missing. Copy the mobs folder.");
        }
        s_player.vy = 0.f;

        /* The loading label is latched from the menu selection so Resume
           always displays LOADING SAVED WORLD for the whole loading pass,
           even if the save-state fallback path has to generate chunks. */
        s_loading_saved_label = 0;

        Audio_MusicStop();
        Audio_MusicPlayOverworld();

        s_last_tick = GetTickCount();
        s_commit_timer = 0.f;
        break;

    default:
        break;
    }
}

/* =========================================================================
   Title update / draw
========================================================================= */

static void Title_Update(WORD pressed)
{
    /* Title screen -- press any button to go to main menu                */
    if (pressed & (BTN_A | BTN_START))
        StartFadeOut(STATE_MAIN_MENU);
}

static void Title_Draw(void)
{
    Render_BeginFrame(0xFF000000);
    TitleTex_Draw();
    Menu_VersionDraw();
    FadeDraw();
    Render_EndFrame();
}

/* Load the world in the current slot */
static void ContinueWorld(void)
{
    if (s_open != Slot_Current() && !Slot_Check(Slot_Current()))
    {
        if (s_eState != STATE_WORLDS) State_Enter(STATE_WORLDS);
        Menu_WorldsMessage(Slot_Problem());
        Sound_Play(SND_UI_ERROR);
        return;
    }
    s_loading_resume = 1;
    s_loading_saved_label = 1;
    LoadGameMode();
    StartFadeOut(STATE_LOADING);
}

static void MainMenu_Update(WORD pressed)
{
    int action;
    Menu_MainUpdate(pressed);
    action = Menu_MainAction();
    if (action == MENU_ACTION_WORLDS)
    {
        StartFadeOut(STATE_WORLDS);
    }
    else if (action == MENU_ACTION_RESUME)
    {
        /* The world that was played last                                   */
        if (Slot_Info(Slot_Current())) ContinueWorld();
        else StartFadeOut(STATE_WORLDS);
    }
    else if (action == MENU_ACTION_SETTINGS)
    {
        StartFadeOut(STATE_SETTINGS);
    }
    else if (action == MENU_ACTION_HELP)
    {
        StartFadeOut(STATE_HELP);
    }
    else if (action == MENU_ACTION_QUIT)
    {
        s_eState = STATE_SHUTDOWN;
    }
}

static void MainMenu_Draw(void)
{
    Render_BeginFrame(0xFF000000);
    if (Menu_SettingsActive())
        Menu_SettingsDraw();
    else
        Menu_MainDraw(0.8f);
    FadeDraw();
    Render_EndFrame();
}

/* =========================================================================
   Worlds
   UI lives in menu.cpp -- this does the work that it asks for.
========================================================================= */

/* Make a new world in the current slot, which has to be free.  seed is 0 for
   a random one.                                                            */
static void StartNamedGame(const char* name, int mode, int seed)
{
    int ns = seed ? seed : (int)GetTickCount();
    CloseWorld();
    Slot_Erase(Slot_Current());
    g_game_mode = mode;
    s_world_seed = ns;
    s_world_gen = WORLD_GEN_LATEST;
    s_world_upgraded = 0;
    Slot_Begin(name, ns, mode);
    if (!ChunkCache_Init(ns))
    {
        Menu_WorldsMessage("The world could not be created");
        Sound_Play(SND_UI_ERROR);
        return;
    }
    db_enable();
    db_init(DB_PATH);
    s_open = Slot_Current();
    s_loading_resume = 0;
    s_loading_saved_label = 0;
    StartFadeOut(STATE_LOADING);
}

static void StartNewGame(int mode) { StartNamedGame("World", mode, 0); }

/* Progress of a copy.  The disk work is on this thread, so draw from here  */
static void WorldProgress(int done, int total)
{
    static DWORD s_last = 0;
    DWORD now = GetTickCount();
    if (now - s_last < 100 && done < total) return;
    s_last = now;
    Trace_Beat();
    Audio_Update();
    Render_BeginFrame(0xFF000000);
    Menu_WorldsBusyDraw((float)done / (float)(total > 0 ? total : 1));
    Render_EndFrame();
}

static void Worlds_Update(WORD pressed)
{
    int action = Menu_WorldsUpdate(pressed), slot = Menu_WorldsSlot(), ok = 1, k;
    if (action == WORLDS_NONE) return;
    if (action == WORLDS_BACK) { StartFadeOut(STATE_MAIN_MENU); return; }
    if (action == WORLDS_PLAY)
    {
        Slot_Select(slot);
        ContinueWorld();
        return;
    }
    if (action == WORLDS_CREATE)
    {
        Slot_Select(slot);
        StartNamedGame(Menu_WorldsName(), Menu_WorldsMode(), Menu_WorldsSeed());
        return;
    }
    CloseWorld();
    switch (action)
    {
    case WORLDS_RENAME:
        ok = Slot_Rename(slot, Menu_WorldsName());
        Menu_WorldsMessage(ok ? "Renamed" : "The name could not be saved");
        break;
    case WORLDS_COPY:
        for (k = 0; k < SLOT_COUNT && Slot_Info(k); k++) {}
        if (k == SLOT_COUNT) { Menu_WorldsMessage("No slot is free. Delete a world first"); break; }
        WorldProgress(0, 1);
        ok = Slot_Copy(slot, k, WorldProgress);
        Menu_WorldsMessage(ok ? "Copied" : Slot_Problem());
        break;
    case WORLDS_BACKUP:
        WorldProgress(0, 1);
        ok = Slot_Backup(slot, WorldProgress);
        Menu_WorldsMessage(ok ? "Backup saved" : Slot_Problem());
        break;
    case WORLDS_RESTORE:
        WorldProgress(0, 1);
        ok = Slot_Restore(slot, WorldProgress);
        Menu_WorldsMessage(ok ? "The backup is back in place" : Slot_Problem());
        break;
    case WORLDS_DELETE:
        Slot_Delete(slot);
        Menu_WorldsMessage("Deleted");
        break;
    }
    if (!ok) Sound_Play(SND_UI_ERROR);
}

static void Worlds_Draw(void)
{
    Render_BeginFrame(0xFF000000);
    Menu_WorldsDraw();
    FadeDraw();
    Render_EndFrame();
}


static void Paused_Draw(void)
{
    float daylight = ViewDaylight();
    Render_BeginFrame(Backdrop(daylight));
    World_Draw(daylight, NORMAL_FOV);
    if (Menu_SettingsActive())
        Menu_SettingsDraw();
    else
        Menu_PauseDraw();
    FadeDraw();
    Render_EndFrame();
}

/* =========================================================================
   Survival screens
========================================================================= */

static void Overlay_Draw(void)
{
    float daylight = ViewDaylight();
    Render_BeginFrame(Backdrop(daylight));
    World_Draw(daylight, NORMAL_FOV);
    if (s_eState == STATE_INVENTORY)
        Hud_InvDraw();
    else if (s_eState == STATE_CHEST)
        Hud_ChestDraw();
    else if (s_eState == STATE_FURNACE)
        Hud_FurnaceDraw();
    else
        Hud_DrawDeath();
    FadeDraw();
    Render_EndFrame();
}

/* Back to the spawn point with full health.  The inventory is kept.       */
static void Respawn(void)
{
    Surv_Respawn();
    Mob_ClearHostile();         /* a fair start */
    s_last_health = g_surv.health;
    s_push_x = s_push_z = 0.f;
    s_player.x = g_surv.spawn_x;
    s_player.z = g_surv.spawn_z;
    s_player.vy = 0.f;

    s_loading_saved_label = 1;
    LoadingSetPhase(0, 100);
    Chunks_LoadAround(s_player.x, s_player.z, g_view_distance,
        LoadingProgressPhase);
    s_loading_saved_label = 0;

    /* The ground may have changed since the spawn point was set            */
    StandNear(g_surv.spawn_y);
    s_last_tick = GetTickCount();
    s_eState = STATE_PLAY;
}

/* The inventory and guide make their own sounds                            */
static void MenuSounds(WORD pressed)
{
    switch (s_eState)
    {
    case STATE_MAIN_MENU: case STATE_WORLDS: case STATE_SETTINGS:
    case STATE_HELP: case STATE_PAUSED:
        break;
    case STATE_TITLE: case STATE_DEAD:
        if (pressed & (BTN_A | BTN_START)) Sound_Play(SND_UI_SELECT);
        return;
    default:
        return;
    }
    if (pressed & (BTN_A | BTN_START)) Sound_Play(SND_UI_SELECT);
    else if (pressed & BTN_B) Sound_Play(SND_UI_BACK);
    else if (pressed & (BTN_DPAD_UP | BTN_DPAD_DOWN | BTN_DPAD_LEFT | BTN_DPAD_RIGHT))
        Sound_Play(SND_UI_MOVE);
}

/* =========================================================================
   Entry point
========================================================================= */

void __cdecl main(void)
{
    DWORD tick_now;
    float dt;
    WORD  btns, pressed;

    /* --- Init (ScorchedXB order) ---------------------------------------- */
    Menu_LoadSettings();        /* the video choices apply from the start   */
    if (FAILED(Render_Init())) return;
    Trace_Init();
    if (!Stream_Init()) return;
    InitInput();
    Audio_Init();

    /* RAM detection -- gates extended settings options                    */
    {
        MEMORYSTATUS ms;
        GlobalMemoryStatus(&ms);
        g_has_128mb = (ms.dwTotalPhys >= (100 * 1024 * 1024)) ? 1 : 0;
    }

    /* The menu textures load in the background during the setup below     */
    Tex_PreloadQueue("D:\\tex\\ui.dds");
    Tex_PreloadQueue("D:\\tex\\title.dds");
    Tex_PreloadStart();

    /* Show loading screen FIRST before any heavy work                    */
    ShowLoadingScreen();
    Tex_PreloadFinish();
    Sound_Init();

    /* Worlds.  Their files open when one is loaded: see OpenWorld()       */
    Slot_Init();
    if (FAILED(Chunks_Init()))
        return;

    /* Menu init -- loads settings, creates font, Tex_Load hits the cache  */
    Menu_Init(g_pd3dDevice, Chunks_GetAtlas());
    Sound_ApplyVolume();
    Hud_Init();
    Map_Init();                 /* without it there is just no map         */

    TitleTex_Load();

    /* --- Transition to title (ScorchedXB pattern) ----------------------- */
    s_eState = STATE_TITLE;
    Audio_MusicPlayTitle();
    s_eFade = FADE_IN;
    s_dwFadeStart = GetTickCount();
    s_wPrevBtns = 0;

    /* --- Main loop ------------------------------------------------------- */
    while (s_eState != STATE_SHUTDOWN)
    {
        Trace_Beat();
        Trace_Phase(TRACE_MAIN, "main loop");
        Audio_Update();
        if (s_trace_frames > 0)
        {
            s_trace_frames--;
            TraceN("frame, state", (int)s_eState);
        }

        if (s_eState == STATE_PLAY)
        {
            tick_now = GetTickCount();
            dt = (float)(tick_now - s_last_tick) / 1000.f;
            if (dt > MAX_DT) dt = MAX_DT;
            s_last_tick = tick_now;
            FadeUpdate();
            Hud_FrameTime();
            Play_Update(dt);

            /* START opens pause -- read buttons fresh after Play_Update  */
            {
                WORD cur = GetButtons();
                if (s_eState == STATE_PLAY &&
                    (cur & BTN_START) && !(s_wPrevBtns_last & BTN_START))
                {
                    s_eState = STATE_PAUSED;
                    Menu_PauseOpen();
                }
                s_wPrevBtns_last = cur;
            }
        }
        else
        {
            Sonar_Stop();
            PumpInput();
            btns = GetButtons();
            pressed = btns & ~s_wPrevBtns;
            s_wPrevBtns = btns;
            /* A START press that closes a menu must not reopen the pause menu */
            s_wPrevBtns_last = btns;

            FadeUpdate();

            if (s_eFade == FADE_NONE)
            {
                MenuSounds(pressed);
                /* Exactly one screen handles each press.  With separate ifs,
                   a screen that handed over to another one let it act on the
                   same press: A on "< Back" in Settings reopened Settings
                   from the pause menu, forever.                           */
                switch (s_eState)
                {
                case STATE_TITLE:
                    Title_Update(pressed);
                    break;

                case STATE_MAIN_MENU:
                    MainMenu_Update(pressed);
                    break;

                case STATE_WORLDS:
                    Worlds_Update(pressed);
                    break;

                case STATE_SETTINGS:
                    if (Menu_SettingsUpdate(pressed))
                    {
                        if (s_ePrevState == STATE_PAUSED)
                            s_eState = STATE_PAUSED;
                        else
                            StartFadeOut(STATE_MAIN_MENU);
                    }
                    break;

                case STATE_HELP:
                {
                    int h = Menu_HelpUpdate(pressed);
                    if (h == 1) StartFadeOut(STATE_MAIN_MENU);
                    if (h == 2)
                    {
                        Hud_GuideOpen();
                        s_eState = STATE_GUIDE;
                    }
                    break;
                }

                case STATE_LOADING:
                    s_eState = STATE_PLAY;
                    break;

                case STATE_PAUSED:
                    switch (Menu_PauseUpdate(pressed))
                    {
                    case MENU_ACTION_RESUME:
                        s_eState = STATE_PLAY;
                        break;
                    case MENU_ACTION_SETTINGS:
                        StartFadeOut(STATE_SETTINGS);
                        break;
                    case MENU_ACTION_SAVE:
                        /* Save and return to gameplay -- stay in world     */
                        SaveEverything();
                        s_eState = STATE_PLAY;
                        break;
                    case MENU_ACTION_QUIT:
                        SaveEverything();
                        StartFadeOut(STATE_MAIN_MENU);
                        break;
                    }
                    break;

                case STATE_INVENTORY:
                {
                    DWORD now = GetTickCount();
                    float dt_ui = (float)(now - s_last_tick) / 1000.f;
                    s_last_tick = now;
                    Hud_Update(dt_ui > MAX_DT ? MAX_DT : dt_ui);
                    if (Hud_InvUpdate(btns, pressed))
                        s_eState = STATE_PLAY;
                    break;
                }

                case STATE_CHEST:
                    s_last_tick = GetTickCount();
                    if (Hud_ChestUpdate(btns, pressed)) { Surv_NoteItems(); s_eState = STATE_PLAY; }
                    break;

                case STATE_FURNACE:
                {
                    DWORD now = GetTickCount();
                    float dt_ui = (float)(now - s_last_tick) / 1000.f;
                    if (dt_ui > MAX_DT) dt_ui = MAX_DT;
                    s_last_tick = now;
                    Hud_Update(dt_ui);
                    /* The only screen that time does not stop for          */
                    Smelt_Update(dt_ui);
                    if (Hud_FurnaceUpdate(btns, pressed)) { Surv_NoteItems(); s_eState = STATE_PLAY; }
                    break;
                }

                case STATE_DEAD:
                    if (pressed & BTN_A) Respawn();
                    break;

                case STATE_GUIDE:
                    if (Hud_InvUpdate(btns, pressed)) s_eState = STATE_HELP;
                    break;

                default:
                    break;
                }
            }

            if (s_eState == STATE_TITLE)
                Title_Draw();
            else if (s_eState == STATE_MAIN_MENU)
                MainMenu_Draw();
            else if (s_eState == STATE_WORLDS)
                Worlds_Draw();
            else if (s_eState == STATE_SETTINGS)
            {
                Render_BeginFrame(0xFF000000);
                Menu_SettingsDraw();
                FadeDraw();
                Render_EndFrame();
            }
            else if (s_eState == STATE_HELP)
            {
                Render_BeginFrame(0xFF000000);
                Menu_HelpDraw();
                FadeDraw();
                Render_EndFrame();
            }
            else if (s_eState == STATE_PAUSED)
                Paused_Draw();
            else if (s_eState == STATE_INVENTORY || s_eState == STATE_CHEST ||
                s_eState == STATE_FURNACE ||
                s_eState == STATE_DEAD)
                Overlay_Draw();
            else if (s_eState == STATE_GUIDE)
            {
                Render_BeginFrame(0xFF000000);
                Hud_InvDraw();
                Render_EndFrame();
            }
        }
    }

    Trace("exit: start");
    Trace_Phase(TRACE_MAIN, "exit");

    /* --- Exit to the dashboard ------------------------------------------- */
    /* The world was saved on the way to the main menu.  Finish queued writes,
       silence the audio, and launch the dashboard.  The launch resets the
       GPU and frees all memory, so D3D objects need no teardown.  Returning
       from main() instead leaves the console hanging.                     */
    Audio_MusicStop();
    Mobdef_Shutdown();
    Chunks_Shutdown();
    db_close();
    Stream_Shutdown();
    Audio_Shutdown();
    Trace("exit: launch dashboard");
    XLaunchNewImage(NULL, NULL);
    for (;;) Sleep(100);        /* does not return                        */
}

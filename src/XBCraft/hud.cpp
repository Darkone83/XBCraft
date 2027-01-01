/*---------------------------------------------------------------------------
    XbCraft - hud.cpp
    In-game overlay and inventory screen.  See hud.h.

    Layout is in 640x480 units, multiplied by UI() so that it scales with
    the display height.
---------------------------------------------------------------------------*/

#include <xtl.h>
#include <math.h>
#include <string.h>

#include "hud.h"
#include "render.h"
#include "font.h"
#include "input.h"
#include "chunks.h"
#include "cube.h"
#include "item.h"
#include "matrix.h"
#include "survival.h"
#include "util.h"
#include "stream.h"
#include "mob.h"
#include "sound.h"
#include "game.h"

typedef struct { float x, y, z, rhw; DWORD c; }             FlatVert;
typedef struct { float x, y, z, rhw; DWORD c; float u, v; } IconVert;

#define FLAT_FVF  (D3DFVF_XYZRHW | D3DFVF_DIFFUSE)
#define ICON_FVF  (D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1)

/* File scope, not stack: the main thread stack is only 64 KB              */
#define FLAT_MAX  (128 * 4)
#define ICON_MAX  (80 * 3 * 4)
static FlatVert s_flat[FLAT_MAX];
static IconVert s_icon[ICON_MAX];
static int      s_nflat = 0;
static int      s_nicon = 0;

static Font*       s_small = NULL;
static Font*       s_med = NULL;
static const char* s_msg = NULL;
static float       s_msg_time = 0.0f;

#define MSG_FADE      0.4f          /* seconds                             */
#define GOAL_SECONDS  12.0f
#define GOAL_FADE     1.5f
int g_tips = TIPS_FADE;
static const char* s_goal = NULL;
static float       s_goal_time = 0.0f;

static float UI(void) { return (float)g_dwDisplayH / 480.0f; }

/* =========================================================================
   Batching
========================================================================= */

static void BeginOverlay(void)
{
    g_pd3dDevice->SetRenderState(D3DRS_ZENABLE, FALSE);
    g_pd3dDevice->SetRenderState(D3DRS_FOGENABLE, FALSE);
    g_pd3dDevice->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
    g_pd3dDevice->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
    g_pd3dDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
    s_nflat = 0;
    s_nicon = 0;
}

static void EndOverlay(void)
{
    g_pd3dDevice->SetTexture(0, NULL);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
    g_pd3dDevice->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
    g_pd3dDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
    g_pd3dDevice->SetRenderState(D3DRS_CULLMODE, D3DCULL_CW);
    g_pd3dDevice->SetRenderState(D3DRS_ZENABLE, TRUE);
    g_pd3dDevice->SetRenderState(D3DRS_FOGENABLE, TRUE);
}

static void SetFlatStates(void)
{
    g_pd3dDevice->SetTexture(0, NULL);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_DIFFUSE);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_DIFFUSE);
}

static void FlushFlat(void)
{
    if (!s_nflat) return;
    SetFlatStates();
    g_pd3dDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
    g_pd3dDevice->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
    g_pd3dDevice->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
    g_pd3dDevice->SetVertexShader(FLAT_FVF);
    g_pd3dDevice->DrawPrimitiveUP(D3DPT_QUADLIST, (UINT)(s_nflat / 4),
        s_flat, sizeof(FlatVert));
    g_pd3dDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
    s_nflat = 0;
}

static void FlushIconsFiltered(DWORD mag)
{
    if (!s_nicon) return;
    g_pd3dDevice->SetTexture(0, Chunks_GetAtlas());
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_MAGFILTER, mag);
    g_pd3dDevice->SetRenderState(D3DRS_ALPHATESTENABLE, TRUE);
    g_pd3dDevice->SetRenderState(D3DRS_ALPHAREF, 0x7F);
    g_pd3dDevice->SetRenderState(D3DRS_ALPHAFUNC, D3DCMP_GREATER);
    g_pd3dDevice->SetVertexShader(ICON_FVF);
    g_pd3dDevice->DrawPrimitiveUP(D3DPT_QUADLIST, (UINT)(s_nicon / 4),
        s_icon, sizeof(IconVert));
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
    g_pd3dDevice->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
    s_nicon = 0;
}

static void FlushIcons(void) { FlushIconsFiltered(D3DTEXF_POINT); }

static void Rect(float x, float y, float w, float h, DWORD c)
{
    FlatVert* v;
    int i;
    if (s_nflat + 4 > FLAT_MAX) FlushFlat();
    v = s_flat + s_nflat;
    v[0].x = x;     v[0].y = y;
    v[1].x = x + w; v[1].y = y;
    v[2].x = x + w; v[2].y = y + h;
    v[3].x = x;     v[3].y = y + h;
    for (i = 0; i < 4; i++) { v[i].z = 0.0f; v[i].rhw = 1.0f; v[i].c = c; }
    s_nflat += 4;
}

/* Hollow frame */
static void Frame(float x, float y, float w, float h, float t, DWORD c)
{
    Rect(x, y, w, t, c);
    Rect(x, y + h - t, w, t, c);
    Rect(x, y + t, t, h - 2.0f * t, c);
    Rect(x + w - t, y + t, t, h - 2.0f * t, c);
}

static void IconPoint(float x, float y, float u, float v, DWORD c)
{
    IconVert* p;
    if (s_nicon + 1 > ICON_MAX) return;
    p = s_icon + s_nicon++;
    p->x = x; p->y = y; p->z = 0.0f; p->rhw = 1.0f;
    p->c = c; p->u = u; p->v = v;
}

/* One tile, drawn upright */
static void TileIcon(float x, float y, float size, int tile, DWORD c)
{
    float u0, v0, u1, v1;
    atlas_uv(tile, &u0, &v0, &u1, &v1);
    IconPoint(x, y, u0, v1, c);
    IconPoint(x + size, y, u1, v1, c);
    IconPoint(x + size, y + size, u1, v0, c);
    IconPoint(x, y + size, u0, v0, c);
}

static int FlatTileOf(int id)
{
    return item_tile(id);
}

/* An item in a size x size box.  Blocks are drawn as small cubes. */
static void ItemIcon(float x, float y, float size, int id, DWORD tint)
{
    int   flat = FlatTileOf(id);
    float cx = x + size * 0.5f, a = size * 0.44f, b = size * 0.22f;
    float top = y + size * 0.04f, h = size * 0.48f;
    float u0, v0, u1, v1;
    DWORD left = tint & 0xFFCCCCCC, right = tint & 0xFF999999;

    if (flat >= 0)
    {
        TileIcon(x, y, size, flat, tint);
        return;
    }
    atlas_uv(blocks[id][2], &u0, &v0, &u1, &v1);
    IconPoint(cx, top, u0, v1, tint);
    IconPoint(cx + a, top + b, u1, v1, tint);
    IconPoint(cx, top + 2.0f * b, u1, v0, tint);
    IconPoint(cx - a, top + b, u0, v0, tint);

    atlas_uv(blocks[id][4], &u0, &v0, &u1, &v1);
    IconPoint(cx - a, top + b, u0, v1, left);
    IconPoint(cx, top + 2.0f * b, u1, v1, left);
    IconPoint(cx, top + 2.0f * b + h, u1, v0, left);
    IconPoint(cx - a, top + b + h, u0, v0, left);

    atlas_uv(blocks[id][1], &u0, &v0, &u1, &v1);
    IconPoint(cx, top + 2.0f * b, u0, v1, right);
    IconPoint(cx + a, top + b, u1, v1, right);
    IconPoint(cx + a, top + b + h, u1, v0, right);
    IconPoint(cx, top + 2.0f * b + h, u0, v0, right);
}

/* Font_Draw uses the current stage states, so set flat colour first.  It
   also turns the depth test back on.                                      */
static void Text(Font* f, const char* s, float x, float y, DWORD c)
{
    if (!f) return;
    SetFlatStates();
    Font_Draw(f, s, x, y, c);
    g_pd3dDevice->SetRenderState(D3DRS_ZENABLE, FALSE);
}

static void TextCentred(Font* f, const char* s, float cx, float y, DWORD c)
{
    if (f) Text(f, s, cx - Font_Width(f, s) * 0.5f, y, c);
}

/* Append a non-negative number.  Returns the new end of the string. */
static char* PutInt(char* p, int n)
{
    char t[12];
    int  i = 0;
    if (n < 0) n = 0;
    do { t[i++] = (char)('0' + n % 10); n /= 10; } while (n && i < 11);
    while (i > 0) *p++ = t[--i];
    *p = '\0';
    return p;
}

static char* PutStr(char* p, const char* s)
{
    while (*s) *p++ = *s++;
    *p = '\0';
    return p;
}

/* =========================================================================
   Init and messages
========================================================================= */

void Hud_Init(void)
{
    Hud_Shutdown();
    s_small = Font_Load(NULL, (unsigned)(9.0f * UI() + 0.5f));
    s_med = Font_Load(NULL, (unsigned)(12.0f * UI() + 0.5f));
}

void Hud_Shutdown(void)
{
    if (s_small) { Font_Free(s_small); s_small = NULL; }
    if (s_med) { Font_Free(s_med); s_med = NULL; }
}

void Hud_Message(const char* text)
{
    s_msg = text;
    s_msg_time = 2.0f;
}

/* White or a colour, with its alpha scaled by f */
static DWORD Faded(DWORD c, float f)
{
    if (f >= 1.0f) return c;
    if (f <= 0.0f) return 0;
    return ((DWORD)((float)(c >> 24) * f) << 24) | (c & 0x00FFFFFF);
}

static DWORD MessageColor(void) { return Faded(0xFFFFFF55, s_msg_time / MSG_FADE); }

void Hud_NewWorld(void)
{
    s_goal = NULL;
    s_goal_time = 0.0f;
    s_msg_time = 0.0f;
}

void Hud_Update(float dt)
{
    const char* goal = g_game_mode == MODE_SURVIVAL ? Surv_GoalText() : NULL;

    if (s_msg_time > 0.0f) s_msg_time -= dt;
    if (s_goal_time > 0.0f) s_goal_time -= dt;
    if (goal != s_goal)
    {
        /* Silent when a world has just loaded                             */
        if (s_goal) Sound_Play(SND_GOAL);
        s_goal = goal;
        s_goal_time = GOAL_SECONDS;
    }
}

/* =========================================================================
   Crosshair, held item, mining bar
========================================================================= */

void Hud_DrawCrosshair(void)
{
    float cx = (float)(g_dwDisplayW / 2), cy = (float)(g_dwDisplayH / 2);
    float len = 10.0f * UI(), t = UI() < 1.4f ? 1.0f : 2.0f;
    BeginOverlay();
    Rect(cx - len, cy, len * 2.0f, t, 0xFFFFFFFF);
    Rect(cx, cy - len, t, len * 2.0f, 0xFFFFFFFF);
    FlushFlat();
    EndOverlay();
}

/* a * b per channel */
static DWORD Tint(DWORD a, DWORD b)
{
    DWORD r = ((a >> 16) & 0xFF) * ((b >> 16) & 0xFF) / 255;
    DWORD g = ((a >> 8) & 0xFF) * ((b >> 8) & 0xFF) / 255;
    DWORD u = (a & 0xFF) * (b & 0xFF) / 255;
    return 0xFF000000 | (r << 16) | (g << 8) | u;
}

void Hud_DrawHeld(int id, DWORD light, float swing)
{
    float verts[24 * CRAFT_VERT_FLOATS];
    float mat[16];
    float sw = (float)g_dwDisplayW, sh = (float)g_dwDisplayH;
    float ox = 0.0f, oy = 0.0f;
    int   flat, i;

    if (id <= EMPTY) return;
    if (swing != 0.0f)
    {
        float s = fabsf(sinf(swing));
        ox = 26.0f * UI() * s;
        oy = -20.0f * UI() * s;
    }

    BeginOverlay();
    flat = FlatTileOf(id);
    if (flat >= 0)
    {
        float size = 88.0f * UI();
        TileIcon(28.0f * UI() + ox, sh - size - 20.0f * UI() + oy,
            size, flat, id == TORCH ? 0xFFFFFFFF : light);
    }
    else
    {
        /* Transform on the CPU and draw pre-transformed vertices          */
        make_cube(verts, FACE_ALL, 0.f, 0.f, 0.f, 0.5f, id, NULL);
        set_matrix_item(mat, (int)g_dwDisplayW, (int)g_dwDisplayH,
            1);
        mat_apply(verts, mat, 24, 0, CRAFT_VERT_FLOATS);
        for (i = 0; i < 24; i++)
        {
            float* p = verts + i * CRAFT_VERT_FLOATS;
            IconPoint((p[0] * 0.5f + 0.5f) * sw + ox,
                (0.5f - p[1] * 0.5f) * sh + oy,
                p[4], p[5], Tint(*((DWORD*)(p + 3)), light));
        }
        g_pd3dDevice->SetRenderState(D3DRS_CULLMODE, D3DCULL_CW);
    }
    FlushIconsFiltered(flat >= 0 ? D3DTEXF_POINT : ATLAS_MAGFILTER);
    EndOverlay();
}

void Hud_DrawAir(float f)
{
    float u = UI(), w = 120.0f * u, x = ((float)g_dwDisplayW - w) * 0.5f;
    float y = (float)g_dwDisplayH - 106.0f * u;
    if (f < 0.0f) f = 0.0f;
    BeginOverlay();
    Rect(x, y, w, 7.0f * u, 0xA0000000);
    Rect(x + u, y + u, (w - 2.0f * u) * f, 5.0f * u, f > 0.3f ? 0xFF70C0FF : 0xFFE04030);
    FlushFlat();
    EndOverlay();
}

void Hud_DrawHurt(float strength)
{
    DWORD a;
    if (strength <= 0.0f) return;
    a = (DWORD)(strength * 110.0f);
    BeginOverlay();
    Rect(0.0f, 0.0f, (float)g_dwDisplayW, (float)g_dwDisplayH,
        (a << 24) | 0x00C00000);
    FlushFlat();
    EndOverlay();
}

void Hud_DrawProgress(float f, int harvest)
{
    float u = UI(), w = 80.0f * u, h = 8.0f * u;
    float x = ((float)g_dwDisplayW - w) * 0.5f;
    float y = (float)g_dwDisplayH * 0.5f + 18.0f * u;
    if (f <= 0.0f) return;
    if (f > 1.0f) f = 1.0f;
    BeginOverlay();
    Rect(x, y, w, h, 0xA0000000);
    Rect(x + u, y + u, (w - 2.0f * u) * f, h - 2.0f * u,
        harvest ? 0xFFFFFFFF : 0xFFE04030);
    FlushFlat();
    EndOverlay();
}

/* =========================================================================
   Survival overlay
========================================================================= */

#define SLOT   36.0f
#define ICON   28.0f

/* Backgrounds of n slots.  Returns nothing; contents are drawn separately
   so that each layer is one batch.                                        */
static void SlotBack(float x, float y, float u, int hot, int marked)
{
    Rect(x, y, SLOT * u, SLOT * u, 0x90202020);
    Frame(x, y, SLOT * u, SLOT * u, (hot || marked ? 2.0f : 1.0f) * u,
        marked ? 0xFF55FF55 : hot ? 0xFFFFFFFF : 0xFF707070);
}

static void SlotIcon(float x, float y, float u, const ItemStack* s)
{
    float pad = (SLOT - ICON) * 0.5f * u;
    if (s->id) ItemIcon(x + pad, y + pad, ICON * u, s->id, 0xFFFFFFFF);
}

/* Wear bars go in the flat batch, and counts are text */
static void SlotWear(float x, float y, float u, const ItemStack* s)
{
    int life = Surv_ToolLife(s->id);
    float f;
    if (!life || !s->wear) return;
    f = 1.0f - (float)s->wear / (float)life;
    Rect(x + 4.0f * u, y + 30.0f * u, 28.0f * u, 2.0f * u, 0xFF000000);
    Rect(x + 4.0f * u, y + 30.0f * u, 28.0f * u * f, 2.0f * u,
        f > 0.5f ? 0xFF40D040 : f > 0.2f ? 0xFFE0C030 : 0xFFE04030);
}

static void SlotCount(float x, float y, float u, const ItemStack* s)
{
    char buf[12];
    if (s->count < 2) return;
    PutInt(buf, s->count);
    Text(s_small, buf, x + (SLOT - 3.0f) * u - Font_Width(s_small, buf),
        y + (SLOT - 13.0f) * u, 0xFFFFFFFF);
}

static void Pips(float x, float y, float u, int value, int tile)
{
    int i;
    for (i = 0; i < 10; i++)
    {
        int left = value - i * 2;
        int t = tile + (left >= 2 ? 0 : left == 1 ? 1 : 2);
        TileIcon(x + (float)i * 15.0f * u, y, 16.0f * u, t, 0xFFFFFFFF);
    }
}

void Hud_DrawSurvival(void)
{
    float u = UI();
    float w = (float)INV_HOTBAR * SLOT * u;
    float x = ((float)g_dwDisplayW - w) * 0.5f;
    float y = (float)g_dwDisplayH - (SLOT + 28.0f) * u;
    int   i;

    BeginOverlay();
    for (i = 0; i < INV_HOTBAR; i++)
        if (i != g_surv.selected)
            SlotBack(x + (float)i * SLOT * u, y, u, 0, 0);
    SlotBack(x + (float)g_surv.selected * SLOT * u, y, u, 1, 0);
    FlushFlat();

    for (i = 0; i < INV_HOTBAR; i++)
        SlotIcon(x + (float)i * SLOT * u, y, u, &g_surv.slot[i]);
    Pips(x, y - 20.0f * u, u, g_surv.health, TILE_HEART);
    Pips(x + w - 151.0f * u, y - 20.0f * u, u, g_surv.hunger, TILE_FOOD);
    FlushIcons();

    for (i = 0; i < INV_HOTBAR; i++)
        SlotWear(x + (float)i * SLOT * u, y, u, &g_surv.slot[i]);
    FlushFlat();
    for (i = 0; i < INV_HOTBAR; i++)
        SlotCount(x + (float)i * SLOT * u, y, u, &g_surv.slot[i]);

    if (s_msg && s_msg_time > 0.0f)
        TextCentred(s_med, s_msg, (float)g_dwDisplayW * 0.5f,
            y - 44.0f * u, MessageColor());

    /* Next step for new players */
    if (s_goal && g_tips != TIPS_OFF && (g_tips == TIPS_ALWAYS || s_goal_time > 0.0f))
    {
        float f = g_tips == TIPS_ALWAYS ? 1.0f : s_goal_time / GOAL_FADE;
        float gw = Font_Width(s_small, s_goal) + 20.0f * u;
        float gx = ((float)g_dwDisplayW - gw) * 0.5f, gy = 32.0f * u;
        Rect(gx, gy, gw, 22.0f * u, Faded(0x90000000, f));
        FlushFlat();
        Text(s_small, s_goal, gx + 10.0f * u, gy + 6.0f * u, Faded(0xFFFFFFFF, f));
    }
    EndOverlay();
}

void Hud_DrawMessage(void)
{
    if (!s_msg || s_msg_time <= 0.0f) return;
    BeginOverlay();
    TextCentred(s_med, s_msg, (float)g_dwDisplayW * 0.5f,
        (float)g_dwDisplayH - 72.0f * UI(), MessageColor());
    EndOverlay();
}

/* =========================================================================
   Performance overlay
========================================================================= */

static LARGE_INTEGER s_frame_last;
static int   s_frame_count = 0;
static float s_frame_sum = 0.0f;        /* ms in the current second         */
static float s_frame_max = 0.0f;
static float s_shown_avg = 0.0f;        /* values of the last full second   */
static float s_shown_max = 0.0f;

void Hud_FrameTime(void)
{
    LARGE_INTEGER now, freq;
    float ms;
    QueryPerformanceCounter(&now);
    QueryPerformanceFrequency(&freq);
    ms = (float)(now.QuadPart - s_frame_last.QuadPart) * 1000.0f /
        (float)freq.QuadPart;
    s_frame_last = now;
    if (ms > 1000.0f) return;           /* first frame, or back from a menu */
    s_frame_count++;
    s_frame_sum += ms;
    if (ms > s_frame_max) s_frame_max = ms;
    if (s_frame_sum < 1000.0f) return;
    s_shown_avg = s_frame_sum / (float)s_frame_count;
    s_shown_max = s_frame_max;
    s_frame_count = 0;
    s_frame_sum = 0.0f;
    s_frame_max = 0.0f;
}

/* value with one decimal place */
static char* PutTenths(char* p, float v)
{
    int n = (int)(v * 10.0f + 0.5f);
    p = PutInt(p, n / 10);
    p = PutStr(p, ".");
    return PutInt(p, n % 10);
}

void Hud_DrawInfo(void)
{
    const ChunkStats* st = Chunks_GetStats();
    MEMORYSTATUS ms;
    float u = UI(), x = 36.0f * u, y = 60.0f * u;
    char  line[8][48];
    char* p;
    int   i;

    GlobalMemoryStatus(&ms);
    p = PutStr(line[0], "FPS ");
    p = PutInt(p, s_shown_avg > 0.0f ? (int)(1000.0f / s_shown_avg + 0.5f) : 0);
    p = PutStr(p, "   Worst frame ");
    p = PutTenths(p, s_shown_max);
    PutStr(p, " ms");
    p = PutStr(line[1], "Free RAM ");
    p = PutTenths(p, (float)ms.dwAvailPhys / 1048576.0f);
    PutStr(p, " MB");
    p = PutStr(line[2], "Chunks ");
    p = PutInt(p, st->loaded);
    p = PutStr(p, "   Unpacked ");
    PutInt(p, st->unpacked);
    p = PutStr(line[3], "Packed ");
    p = PutInt(p, st->packed_bytes / 1024);
    p = PutStr(p, " KB   Mesh ");
    p = PutTenths(p, (float)st->quads * 96.0f / 1048576.0f);
    PutStr(p, " MB");
    p = PutStr(line[4], "Streaming ");
    p = PutTenths(p, st->stream_ms);
    p = PutStr(p, " ms   Disk queue ");
    PutInt(p, Stream_QueueLength());
    p = PutStr(line[5], "Drawn ");
    p = PutInt(p, st->drawn_chunks);
    p = PutStr(p, "   Lost quads ");
    PutInt(p, st->dropped_quads);
    p = PutStr(line[6], "Mobs ");
    p = PutInt(p, Mob_Count());
    p = PutStr(p, "   ");
    p = PutTenths(p, Mob_Milliseconds());
    PutStr(p, " ms");
    p = PutStr(line[7], "Video ");
    p = PutStr(p, Render_ModeName());
    PutStr(p, Render_Samples() > 1 ? ", 2x anti-aliasing" : ", no anti-aliasing");

    BeginOverlay();
    Rect(x - 6.0f * u, y - 6.0f * u, 340.0f * u, 8.0f * 15.0f * u + 8.0f * u, 0x90000000);
    FlushFlat();
    for (i = 0; i < 8; i++)
        Text(s_small, line[i], x, y + (float)i * 15.0f * u, 0xFFFFFFFF);
    EndOverlay();
}

void Hud_DrawDeath(void)
{
    float u = UI(), cx = (float)g_dwDisplayW * 0.5f;
    float cy = (float)g_dwDisplayH * 0.5f;
    BeginOverlay();
    Rect(0.0f, 0.0f, (float)g_dwDisplayW, (float)g_dwDisplayH, 0x90600000);
    FlushFlat();
    TextCentred(s_med, "You died", cx, cy - 24.0f * u, 0xFFFFFFFF);
    TextCentred(s_med, "Press A to respawn", cx, cy + 8.0f * u, 0xFFFFFF55);
    EndOverlay();
}

/* =========================================================================
   Inventory and crafting screen
========================================================================= */

#define TAB_ITEMS   HUD_TAB_ITEMS
#define TAB_CRAFT   HUD_TAB_CRAFT
#define TAB_GUIDE   HUD_TAB_GUIDE
#define TAB_COUNT   3
#define CRAFT_ROWS  7
#define GUIDE_ROWS  8
#define MAX_RECIPES 96

static int   s_tab = TAB_ITEMS;
static int   s_cursor = 0;          /* 0-26 storage rows, 27-35 hotbar row  */
static int   s_mark = -1;           /* cell picked up for a move, or -1     */
static int   s_recipe = 0;          /* recipe under the cursor              */
static int   s_group = GROUP_BASICS;
static int   s_row[MAX_RECIPES];    /* recipes of the group                 */
static int   s_rows = 0;
static int   s_pick = 0;            /* index in s_row                       */
static int   s_scroll = 0;
static int   s_guide = 0;
static int   s_guide_scroll = 0;
static int   s_guide_only = 0;
static int   s_stations = 0;
static WORD  s_rep_btn = 0;
static DWORD s_rep_time = 0;

static void ShowGroup(int group)
{
    int i;
    s_group = group;
    s_rows = 0;
    for (i = 0; i < Surv_RecipeCount() && s_rows < MAX_RECIPES; i++)
        if (Surv_RecipeGroup(i) == group) s_row[s_rows++] = i;
    s_pick = s_scroll = 0;
    s_recipe = s_row[0];
}

/* The hotbar is the bottom row on screen but slots 0-8 in the inventory   */
static int CellToSlot(int cell)
{
    return cell >= 27 ? cell - 27 : cell + INV_HOTBAR;
}

void Hud_InvOpen(int tab, int stations)
{
    s_tab = tab;
    s_guide_only = 0;
    s_cursor = 27 + g_surv.selected;
    s_mark = -1;
    s_stations = stations;
    s_rep_btn = 0;
    if (!s_rows) ShowGroup(GROUP_BASICS);
}

void Hud_GuideOpen(void)
{
    Hud_InvOpen(TAB_GUIDE, 0);
    s_guide_only = 1;
}

/* Move a list selection and keep it on screen */
static void ListMove(WORD dir, int n, int rows, int* sel, int* scroll)
{
    if (dir & BTN_DPAD_UP)   *sel = (*sel + n - 1) % n;
    if (dir & BTN_DPAD_DOWN) *sel = (*sel + 1) % n;
    if (*sel < *scroll) *scroll = *sel;
    if (*sel >= *scroll + rows) *scroll = *sel - rows + 1;
}

/* Open the guide on the first ingredient that the player is short of */
static void ShowMissing(void)
{
    const Recipe* r = Surv_GetRecipe(s_recipe);
    int id = r->in[0].id, k, g;
    for (k = 0; k < RECIPE_INPUTS && r->in[k].id; k++)
        if (Surv_CountItem(r->in[k].id) < r->in[k].count)
        {
            id = r->in[k].id;
            break;
        }
    g = Surv_FindGuide(id);
    if (g < 0) return;
    s_guide = g;
    ListMove(0, Surv_GuideCount(), GUIDE_ROWS, &s_guide, &s_guide_scroll);
    s_tab = TAB_GUIDE;
}

/* D-pad with auto-repeat */
static WORD RepeatRaw(WORD held, WORD pressed)
{
    WORD  mask = BTN_DPAD_UP | BTN_DPAD_DOWN | BTN_DPAD_LEFT | BTN_DPAD_RIGHT;
    DWORD now = GetTickCount();
    if (pressed & mask)
    {
        s_rep_btn = (WORD)(pressed & mask);
        s_rep_time = now + 350;
        return s_rep_btn;
    }
    if (!(held & s_rep_btn)) s_rep_btn = 0;
    if (s_rep_btn && (int)(now - s_rep_time) >= 0)
    {
        s_rep_time = now + 110;
        return s_rep_btn;
    }
    return 0;
}

static WORD RepeatDpad(WORD held, WORD pressed)
{
    WORD dir = RepeatRaw(held, pressed);
    if (dir) Sound_Play(SND_UI_MOVE);
    return dir;
}

static void UpdateItems(WORD dir, WORD pressed)
{
    int col = s_cursor % 9, row = s_cursor / 9;
    int slot;
    if (dir & BTN_DPAD_LEFT)  col = (col + 8) % 9;
    if (dir & BTN_DPAD_RIGHT) col = (col + 1) % 9;
    if (dir & BTN_DPAD_UP)    row = (row + 3) % 4;
    if (dir & BTN_DPAD_DOWN)  row = (row + 1) % 4;
    s_cursor = row * 9 + col;
    slot = CellToSlot(s_cursor);

    if (pressed & BTN_A)
    {
        Sound_Play(SND_UI_SELECT);
        if (s_mark < 0) { if (g_surv.slot[slot].id) s_mark = s_cursor; }
        else { Surv_MoveStack(CellToSlot(s_mark), slot); s_mark = -1; }
    }
    if (pressed & BTN_Y)
    {
        s_mark = -1;
        if (g_surv.slot[slot].count > 1 && !Surv_SplitStack(slot))
            Hud_Message("No empty slot");
    }
    if (pressed & BTN_BLACK)
    {
        s_mark = -1;
        memset(&g_surv.slot[slot], 0, sizeof(ItemStack));
    }
}

static void UpdateCraft(WORD dir, WORD pressed)
{
    if (dir & BTN_DPAD_LEFT)  { ShowGroup((s_group + GROUP_COUNT - 1) % GROUP_COUNT); return; }
    if (dir & BTN_DPAD_RIGHT) { ShowGroup((s_group + 1) % GROUP_COUNT); return; }
    ListMove(dir, s_rows, CRAFT_ROWS, &s_pick, &s_scroll);
    s_recipe = s_row[s_pick];
    if (pressed & BTN_Y) { ShowMissing(); return; }

    if (pressed & BTN_A)
    {
        switch (Surv_Craft(s_recipe, s_stations))
        {
        case CRAFT_OK:      Hud_Message("Crafted"); Sound_Play(SND_CRAFT); return;
        case CRAFT_MISSING: Hud_Message("Not enough items"); break;
        case CRAFT_FULL:    Hud_Message("Inventory full"); break;
        case CRAFT_STATION:
            Hud_Message(Surv_GetRecipe(s_recipe)->station == STATION_FURNACE ?
                "Needs a furnace nearby" : "Needs a workbench nearby");
            break;
        }
        Sound_Play(SND_UI_ERROR);
    }
}

int Hud_InvUpdate(WORD held, WORD pressed)
{
    WORD dir = RepeatDpad(held, pressed);

    if ((pressed & BTN_B) && s_mark >= 0) { s_mark = -1; return 0; }
    if (pressed & (BTN_B | BTN_X | BTN_START)) { Sound_Play(SND_UI_BACK); return 1; }
    if (!s_guide_only && (pressed & (BTN_LTRIG | BTN_RTRIG)))
    {
        s_tab = (s_tab + ((pressed & BTN_RTRIG) ? 1 : TAB_COUNT - 1)) % TAB_COUNT;
        s_mark = -1;
        Sound_Play(SND_UI_SELECT);
        return 0;
    }

    if (s_tab == TAB_ITEMS)      UpdateItems(dir, pressed);
    else if (s_tab == TAB_CRAFT) UpdateCraft(dir, pressed);
    else
    {
        /* Left and right turn the page */
        if (dir & BTN_DPAD_LEFT)
            s_guide = s_guide >= GUIDE_ROWS ? s_guide - GUIDE_ROWS : 0;
        if (dir & BTN_DPAD_RIGHT)
        {
            s_guide += GUIDE_ROWS;
            if (s_guide >= Surv_GuideCount()) s_guide = Surv_GuideCount() - 1;
        }
        ListMove(dir, Surv_GuideCount(), GUIDE_ROWS, &s_guide, &s_guide_scroll);
    }
    return 0;
}

static void DrawItems(float x, float y, float u)
{
    float gx = x + (560.0f - 9.0f * SLOT) * 0.5f * u, gy = y + 70.0f * u;
    int   i, slot;

    for (i = 0; i < INV_SLOTS; i++)
        SlotBack(gx + (float)(i % 9) * SLOT * u,
            gy + ((float)(i / 9) * SLOT + (i >= 27 ? 12.0f : 0.0f)) * u, u,
            0, 0);
    /* Highlights last, so neighbouring frames do not cover them           */
    if (s_mark >= 0)
        SlotBack(gx + (float)(s_mark % 9) * SLOT * u,
            gy + ((float)(s_mark / 9) * SLOT + (s_mark >= 27 ? 12.0f : 0.0f)) * u,
            u, 0, 1);
    if (s_cursor != s_mark)
        SlotBack(gx + (float)(s_cursor % 9) * SLOT * u,
            gy + ((float)(s_cursor / 9) * SLOT + (s_cursor >= 27 ? 12.0f : 0.0f)) * u,
            u, 1, 0);
    FlushFlat();

#define CELL_X(i) (gx + (float)((i) % 9) * SLOT * u)
#define CELL_Y(i) (gy + ((float)((i) / 9) * SLOT + ((i) >= 27 ? 12.0f : 0.0f)) * u)
    for (i = 0; i < INV_SLOTS; i++)
        SlotIcon(CELL_X(i), CELL_Y(i), u, &g_surv.slot[CellToSlot(i)]);
    FlushIcons();
    for (i = 0; i < INV_SLOTS; i++)
        SlotWear(CELL_X(i), CELL_Y(i), u, &g_surv.slot[CellToSlot(i)]);
    FlushFlat();
    for (i = 0; i < INV_SLOTS; i++)
        SlotCount(CELL_X(i), CELL_Y(i), u, &g_surv.slot[CellToSlot(i)]);
#undef CELL_X
#undef CELL_Y

    slot = CellToSlot(s_cursor);
    if (g_surv.slot[slot].id)
        TextCentred(s_med, Surv_ItemName(g_surv.slot[slot].id),
            x + 280.0f * u, y + 246.0f * u, 0xFFFFFFFF);
    /* The goal stays available here after its tip has faded               */
    if (Surv_GoalText() && !(s_msg && s_msg_time > 0.0f))
        TextCentred(s_small, Surv_GoalText(), x + 280.0f * u, y + 280.0f * u,
            0xFFC8C860);
    TextCentred(s_small, s_mark >= 0 ? "A  Place      B  Cancel" :
        "A  Move      Y  Split      Black  Discard", x + 280.0f * u, y + 318.0f * u,
        0xFFBBBBBB);
}

static void DrawCraft(float x, float y, float u)
{
    const Recipe* r;
    float top = y + 58.0f * u, ly = y + 89.0f * u, row = 31.0f * u;
    float dx = x + 300.0f * u;
    int   n = s_rows;
    int   i, k;
    char  buf[48];
    char* p;

    /* Group bar, list, and detail backgrounds */
    Rect(x + 16.0f * u, top, 268.0f * u, row - 4.0f * u, 0xC0304028);
    for (i = 0; i < CRAFT_ROWS && s_scroll + i < n; i++)
        Rect(x + 16.0f * u, ly + (float)i * row, 268.0f * u, row - 3.0f * u,
            (s_scroll + i == s_pick) ? 0xC0606060 : 0x90202020);
    Rect(dx, top, 244.0f * u, (float)(CRAFT_ROWS + 1) * row - 3.0f * u, 0x90202020);
    /* Scroll bar */
    if (n > CRAFT_ROWS)
        Rect(x + 287.0f * u, ly + (float)CRAFT_ROWS * row * (float)s_scroll / (float)n,
            3.0f * u, (float)CRAFT_ROWS * row * (float)CRAFT_ROWS / (float)n, 0xFF909090);
    FlushFlat();

    r = Surv_GetRecipe(s_recipe);
    for (i = 0; i < CRAFT_ROWS && s_scroll + i < n; i++)
    {
        int ok = Surv_CheckRecipe(s_row[s_scroll + i], s_stations) == CRAFT_OK;
        ItemIcon(x + 20.0f * u, ly + (float)i * row + 2.0f * u, 24.0f * u,
            Surv_GetRecipe(s_row[s_scroll + i])->out, ok ? 0xFFFFFFFF : 0xFF666666);
    }
    ItemIcon(dx + 98.0f * u, top + 8.0f * u, 48.0f * u, r->out, 0xFFFFFFFF);
    for (k = 0; k < RECIPE_INPUTS && r->in[k].id; k++)
        ItemIcon(dx + 12.0f * u, top + (100.0f + (float)k * 32.0f) * u,
            24.0f * u, r->in[k].id, 0xFFFFFFFF);
    FlushIcons();

    for (i = 0; i < CRAFT_ROWS && s_scroll + i < n; i++)
    {
        const Recipe* q = Surv_GetRecipe(s_row[s_scroll + i]);
        int ok = Surv_CheckRecipe(s_row[s_scroll + i], s_stations) == CRAFT_OK;
        p = PutStr(buf, Surv_ItemName(q->out));
        if (q->out_count > 1) { p = PutStr(p, " x"); PutInt(p, q->out_count); }
        Text(s_med, buf, x + 54.0f * u, ly + (float)i * row + 7.0f * u,
            ok ? 0xFFFFFFFF : 0xFF888888);
    }

    TextCentred(s_med, Surv_GroupName(s_group), x + 150.0f * u, top + 7.0f * u, 0xFFFFFF55);
    Text(s_med, "<", x + 24.0f * u, top + 7.0f * u, 0xFFFFFFFF);
    Text(s_med, ">", x + 264.0f * u, top + 7.0f * u, 0xFFFFFFFF);

    p = PutStr(buf, Surv_ItemName(r->out));
    if (r->out_count > 1) { p = PutStr(p, " x"); PutInt(p, r->out_count); }
    TextCentred(s_med, buf, dx + 122.0f * u, top + 66.0f * u, 0xFFFFFFFF);
    for (k = 0; k < RECIPE_INPUTS && r->in[k].id; k++)
    {
        int have = Surv_CountItem(r->in[k].id);
        float ty = top + (107.0f + (float)k * 32.0f) * u;
        DWORD c = have >= r->in[k].count ? 0xFF66FF66 : 0xFFFF6666;
        Text(s_small, Surv_ItemName(r->in[k].id), dx + 44.0f * u, ty, 0xFFFFFFFF);
        p = PutInt(buf, have);
        p = PutStr(p, "/");
        PutInt(p, r->in[k].count);
        Text(s_small, buf, dx + 234.0f * u - Font_Width(s_small, buf), ty, c);
    }
    if (r->station)
        TextCentred(s_small, r->station == STATION_FURNACE ?
            "Needs furnace nearby" : "Needs workbench nearby",
            dx + 122.0f * u, top + 212.0f * u,
            (s_stations & r->station) ? 0xFF66FF66 : 0xFFFF6666);
    if (!(s_msg && s_msg_time > 0.0f))
        TextCentred(s_small, "A  Craft      Y  How to get items", x + 280.0f * u, y + 324.0f * u, 0xFFBBBBBB);
}

/* Every item, how to gather or build it, and what it is good for */
static void DrawGuide(float x, float y, float u)
{
    GuideEntry e, q;
    const Recipe* r;
    float ly = y + 58.0f * u, row = 31.0f * u, dx = x + 300.0f * u;
    float cx = dx + 122.0f * u, ty;
    int   n = Surv_GuideCount();
    int   i, k, uses = 0, used[8];
    char  buf[48];
    char* p;

    Surv_GetGuide(s_guide, &e);
    r = e.recipe >= 0 ? Surv_GetRecipe(e.recipe) : NULL;
    for (i = 0; i < Surv_RecipeCount() && uses < 6; i++)
        for (k = 0; k < RECIPE_INPUTS; k++)
            if (Surv_GetRecipe(i)->in[k].id == e.id)
            {
                used[uses++] = Surv_GetRecipe(i)->out;
                break;
            }

    for (i = 0; i < GUIDE_ROWS && s_guide_scroll + i < n; i++)
        Rect(x + 16.0f * u, ly + (float)i * row, 268.0f * u, row - 3.0f * u,
            (s_guide_scroll + i == s_guide) ? 0xC0606060 : 0x90202020);
    Rect(dx, ly, 244.0f * u, (float)GUIDE_ROWS * row - 3.0f * u, 0x90202020);
    Rect(x + 287.0f * u,
        ly + (float)GUIDE_ROWS * row * (float)s_guide_scroll / (float)n,
        3.0f * u, (float)GUIDE_ROWS * row * (float)GUIDE_ROWS / (float)n, 0xFF909090);
    FlushFlat();

    for (i = 0; i < GUIDE_ROWS && s_guide_scroll + i < n; i++)
    {
        Surv_GetGuide(s_guide_scroll + i, &q);
        ItemIcon(x + 20.0f * u, ly + (float)i * row + 2.0f * u, 24.0f * u,
            q.id, 0xFFFFFFFF);
    }
    ItemIcon(dx + 102.0f * u, ly + 6.0f * u, 40.0f * u, e.id, 0xFFFFFFFF);
    if (r)
        for (k = 0; k < RECIPE_INPUTS && r->in[k].id; k++)
            ItemIcon(dx + 12.0f * u, ly + (88.0f + (float)k * 28.0f) * u,
                24.0f * u, r->in[k].id, 0xFFFFFFFF);
    for (i = 0; i < uses; i++)
        ItemIcon(cx + ((float)i - (float)uses * 0.5f) * 34.0f * u,
            ly + 210.0f * u, 28.0f * u, used[i], 0xFFFFFFFF);
    FlushIcons();

    for (i = 0; i < GUIDE_ROWS && s_guide_scroll + i < n; i++)
    {
        Surv_GetGuide(s_guide_scroll + i, &q);
        Text(s_med, Surv_ItemName(q.id), x + 54.0f * u,
            ly + (float)i * row + 7.0f * u, 0xFFFFFFFF);
    }

    p = PutStr(buf, Surv_ItemName(e.id));
    if (r && r->out_count > 1) { p = PutStr(p, " x"); PutInt(p, r->out_count); }
    TextCentred(s_med, buf, cx, ly + 50.0f * u, 0xFFFFFFFF);
    TextCentred(s_small, r ? "Craft from" : "Gather", cx, ly + 72.0f * u, 0xFFFFFF55);
    if (r)
    {
        for (k = 0; k < RECIPE_INPUTS && r->in[k].id; k++)
        {
            p = PutInt(buf, r->in[k].count);
            p = PutStr(p, " ");
            PutStr(p, Surv_ItemName(r->in[k].id));
            Text(s_small, buf, dx + 44.0f * u,
                ly + (95.0f + (float)k * 28.0f) * u, 0xFFFFFFFF);
        }
        TextCentred(s_small, r->station == STATION_FURNACE ? "Stand near a furnace" :
            r->station == STATION_WORKBENCH ? "Stand near a workbench" :
            "Craft anywhere", cx, ly + 162.0f * u, 0xFFBBBBBB);
    }
    else
    {
        ty = ly + 98.0f * u;
        TextCentred(s_small, e.line1, cx, ty, 0xFFFFFFFF);
        TextCentred(s_small, e.line2, cx, ty + 20.0f * u, 0xFFBBBBBB);
    }
    if (Surv_FoodValue(e.id))
        TextCentred(s_small, "Hold it and press RT to eat", cx, ly + 180.0f * u, 0xFF66FF66);
    if (uses)
        TextCentred(s_small, "Used for", cx, ly + 194.0f * u, 0xFFFFFF55);
}

void Hud_InvDraw(void)
{
    float u = UI();
    float x = ((float)g_dwDisplayW - 560.0f * u) * 0.5f;
    float y = ((float)g_dwDisplayH - 370.0f * u) * 0.5f;

    BeginOverlay();
    Rect(x, y, 560.0f * u, 370.0f * u, 0xD0101010);
    Frame(x, y, 560.0f * u, 370.0f * u, 2.0f * u, 0xFF808080);
    Rect(x + (s_guide_only ? 210.0f : 40.0f + 170.0f * (float)s_tab) * u,
        y + 38.0f * u, 140.0f * u, 3.0f * u, 0xFFFFFF55);
    FlushFlat();

    if (s_guide_only)
    {
        TextCentred(s_med, "Recipe guide", x + 280.0f * u, y + 18.0f * u, 0xFFFFFF55);
    }
    else
    {
        static const char* const names[TAB_COUNT] = { "Inventory", "Crafting", "Guide" };
        int i;
        for (i = 0; i < TAB_COUNT; i++)
            TextCentred(s_med, names[i], x + (110.0f + 170.0f * (float)i) * u,
                y + 18.0f * u, i == s_tab ? 0xFFFFFF55 : 0xFF999999);
    }

    if (s_tab == TAB_ITEMS)      DrawItems(x, y, u);
    else if (s_tab == TAB_CRAFT) DrawCraft(x, y, u);
    else                         DrawGuide(x, y, u);

    if (s_tab != TAB_GUIDE && s_msg && s_msg_time > 0.0f)
        TextCentred(s_med, s_msg, x + 280.0f * u,
            y + (s_tab == TAB_ITEMS ? 274.0f : 320.0f) * u, 0xFFFFFF55);
    TextCentred(s_small, s_guide_only ? "B  Back" : "LT/RT  Switch tab      B  Close", x + 280.0f * u,
        y + 350.0f * u, 0xFFBBBBBB);
    EndOverlay();
}

/* =========================================================================
   Chest
========================================================================= */

#define CHEST_CELLS  27
#define ALL_CELLS    (CHEST_CELLS + INV_SLOTS)

static ItemStack* s_chest = NULL;
static int        s_cell = 0;       /* 0-26 chest, then the inventory       */
static int        s_held = -1;      /* cell picked up for a move            */

static ItemStack* CellStack(int cell)
{
    if (cell < CHEST_CELLS) return &s_chest[cell];
    return &g_surv.slot[CellToSlot(cell - CHEST_CELLS)];
}

void Hud_ChestOpen(ItemStack* slots)
{
    s_chest = slots;
    s_cell = CHEST_CELLS + 27;
    s_held = -1;
    s_rep_btn = 0;
}

int Hud_ChestUpdate(WORD held, WORD pressed)
{
    WORD dir = RepeatDpad(held, pressed);
    int  col = s_cell % 9, row = s_cell / 9;

    if ((pressed & BTN_B) && s_held >= 0) { s_held = -1; return 0; }
    if (pressed & (BTN_B | BTN_X | BTN_START)) { Sound_Play(SND_UI_BACK); return 1; }
    if (dir & BTN_DPAD_LEFT)  col = (col + 8) % 9;
    if (dir & BTN_DPAD_RIGHT) col = (col + 1) % 9;
    if (dir & BTN_DPAD_UP)    row = (row + 6) % 7;
    if (dir & BTN_DPAD_DOWN)  row = (row + 1) % 7;
    s_cell = row * 9 + col;

    if (pressed & BTN_A)
    {
        Sound_Play(SND_UI_SELECT);
        if (s_held < 0) { if (CellStack(s_cell)->id) s_held = s_cell; }
        else { Surv_MergeStacks(CellStack(s_held), CellStack(s_cell)); s_held = -1; }
    }
    if ((pressed & BTN_Y) && CellStack(s_cell)->id)
    {
        int ok = s_cell < CHEST_CELLS ?
            Surv_SendStack(CellStack(s_cell), g_surv.slot, INV_SLOTS) :
            Surv_SendStack(CellStack(s_cell), s_chest, CHEST_CELLS);
        Sound_Play(ok ? SND_UI_SELECT : SND_UI_ERROR);
        s_held = -1;
    }
    return 0;
}

void Hud_ChestDraw(void)
{
    float u = UI();
    float x = ((float)g_dwDisplayW - 380.0f * u) * 0.5f;
    float y = ((float)g_dwDisplayH - 400.0f * u) * 0.5f;
    float gx = x + 28.0f * u;
    int   i, pass;

/* Gaps above the inventory and above the hotbar */
#define CELL_X(i) (gx + (float)((i) % 9) * SLOT * u)
#define CELL_Y(i) (y + (34.0f + (float)((i) / 9) * SLOT + ((i) >= 27 ? 24.0f : 0.0f) + \
    ((i) >= 54 ? 8.0f : 0.0f)) * u)

    BeginOverlay();
    Rect(x, y, 380.0f * u, 400.0f * u, 0xD0101010);
    Frame(x, y, 380.0f * u, 400.0f * u, 2.0f * u, 0xFF808080);
    for (i = 0; i < ALL_CELLS; i++) SlotBack(CELL_X(i), CELL_Y(i), u, 0, 0);
    if (s_held >= 0) SlotBack(CELL_X(s_held), CELL_Y(s_held), u, 0, 1);
    if (s_cell != s_held) SlotBack(CELL_X(s_cell), CELL_Y(s_cell), u, 1, 0);
    FlushFlat();
    /* Two batches: the icon buffer does not hold 63 cubes                  */
    for (pass = 0; pass < 2; pass++)
    {
        for (i = pass * 32; i < ALL_CELLS && i < (pass + 1) * 32; i++)
            SlotIcon(CELL_X(i), CELL_Y(i), u, CellStack(i));
        FlushIcons();
    }
    for (i = 0; i < ALL_CELLS; i++) SlotWear(CELL_X(i), CELL_Y(i), u, CellStack(i));
    FlushFlat();
    for (i = 0; i < ALL_CELLS; i++) SlotCount(CELL_X(i), CELL_Y(i), u, CellStack(i));

    TextCentred(s_med, "Chest", x + 190.0f * u, y + 12.0f * u, 0xFFFFFF55);
    TextCentred(s_small, CellStack(s_cell)->id ? Surv_ItemName(CellStack(s_cell)->id) :
        "Inventory", x + 190.0f * u, y + 149.0f * u, 0xFFFFFFFF);
    TextCentred(s_small, s_held >= 0 ? "A  Place      B  Cancel" :
        "A  Move      Y  Send across      B  Close", x + 190.0f * u, y + 334.0f * u,
        0xFFBBBBBB);
#undef CELL_X
#undef CELL_Y
    EndOverlay();
}

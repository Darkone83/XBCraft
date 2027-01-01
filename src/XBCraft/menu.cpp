/*---------------------------------------------------------------------------
    CraftXB - menu.cpp
    Follows ScorchedXB pattern exactly:
      - _Init() loads all resources (called from SetState, outside BeginScene)
      - _Draw() only renders, never allocates
      - _Shutdown() frees resources

    Font_Load / D3DXCreateTexture NEVER called inside BeginScene.
---------------------------------------------------------------------------*/

#include <xtl.h>
#include <d3dx8.h>
#include <string.h>
#include <stdlib.h>

#include "menu.h"
#include "font.h"
#include "mob.h"
#include "hud.h"
#include "sound.h"
#include "weather.h"
#include "config.h"
#include "render.h"
#include "input.h"
#include "chunks.h"
#include "tex.h"

/* =========================================================================
   Settings.dat  D:\settings.dat  64 bytes
========================================================================= */
#define SDAT_MAGIC_0  'C'
#define SDAT_MAGIC_1  'X'
#define SDAT_MAGIC_2  'B'
#define SDAT_MAGIC_3  'C'
#define SDAT_VERSION  1
#define SDAT_SIZE     64

/* =========================================================================
   Extern globals defined in main.cpp
========================================================================= */
extern int g_show_plants;
extern int g_show_trees;
extern int g_show_clouds;
extern int g_has_128mb;
extern int g_view_distance;

/* =========================================================================
   Module state -- ALL resources loaded in _Init, freed in _Shutdown
========================================================================= */
static IDirect3DDevice8* s_pDev = NULL;
static IDirect3DTexture8* s_pUI = NULL;
static IDirect3DTexture8* s_pAtlas = NULL;
static Font* s_pFont = NULL;
static Font* s_pHelpFont = NULL;   /* two columns have to fit in 640 pixels  */

/* Menu item indices */
#define MAIN_ITEM_NEW      0
#define MAIN_ITEM_LOAD     1
#define MAIN_ITEM_SETTINGS 2
#define MAIN_ITEM_HELP     3
#define MAIN_ITEM_QUIT     4
#define MAIN_ITEM_COUNT    5

#define PAUSE_ITEM_RESUME    0
#define PAUSE_ITEM_SAVE      1
#define PAUSE_ITEM_SETTINGS  2
#define PAUSE_ITEM_NEW_GAME  3
#define PAUSE_ITEM_QUIT      4
#define PAUSE_ITEM_COUNT     5

#define SET_PLANTS     0
#define SET_TREES      1
#define SET_CLOUDS     2
#define SET_WEATHER    3
#define SET_VDIST      4
#define SET_MOBS       5
#define SET_TIPS       6
#define SET_MUSIC      7
#define SET_SOUND      8
#define SET_VIDEO      9
#define SET_AA         10
#define SET_BACK       11
#define SET_COUNT      12

static int s_main_sel = 0;
static int s_main_action = 0;
static int s_pause_sel = 0;
static int s_set_sel = 0;

/* File-scope label arrays -- no static locals (MSVC2003 static init guard) */
static const char* s_main_labels[MAIN_ITEM_COUNT] =
{ "New game", "Load game", "Settings", "Help", "Quit" };
static const char* s_pause_labels[PAUSE_ITEM_COUNT] =
{ "Resume", "Save", "Settings", "New game", "Quit" };
static const char* s_set_labels[SET_COUNT] =
{ "Plants", "Trees", "Clouds", "Weather", "View distance", "Mobs", "Tips", "Music",
  "Sound effects", "Resolution", "Anti-aliasing", "Back" };

/* Layouts are written for 480 lines and scaled to the screen */
static float UI(void) { return (float)g_dwDisplayH / 480.0f; }

/* =========================================================================
   Init / Shutdown
========================================================================= */

void Menu_Init(IDirect3DDevice8* pDev, IDirect3DTexture8* pAtlas)
{
    s_pDev = pDev;
    s_pAtlas = pAtlas;

    if (s_pFont) Font_Free(s_pFont);
    if (s_pHelpFont) Font_Free(s_pHelpFont);
    s_pFont = Font_Load(NULL, (unsigned)(13.0f * UI() + 0.5f));
    s_pHelpFont = Font_Load(NULL, (unsigned)(9.0f * UI() + 0.5f));

    /* Stays loaded.  It is 512 KB, and reloading it on every menu is not
       worth the risk of a stall while the screen is black.                */
    if (!s_pUI) s_pUI = Tex_Load("D:\\tex\\ui.dds");

    Menu_LoadSettings();
    Menu_SaveSettings();
}

void Menu_Shutdown(void)
{
    if (s_pFont) { Font_Free(s_pFont); s_pFont = NULL; }
    if (s_pHelpFont) { Font_Free(s_pHelpFont); s_pHelpFont = NULL; }
    if (s_pUI) { Tex_Free(s_pUI); s_pUI = NULL; }
}

/* =========================================================================
   Settings persistence
========================================================================= */

static int ViewDistMax(void)
{
    return g_has_128mb ? VIEW_DIST_MAX_128MB : VIEW_DIST_MAX_64MB;
}

/* Newer settings are stored plus one, so that 0 in an old file means "not
   set" and keeps the default.                                             */
static void LoadStep(const char* p, int count, int* value)
{
    int v;
    memcpy(&v, p, 4);
    if (v >= 1 && v <= count) *value = v - 1;
}

static void SaveStep(char* p, int value)
{
    value++;
    memcpy(p, &value, 4);
}

void Menu_LoadSettings(void)
{
    HANDLE hf;
    DWORD  nRead;
    int    mobs;
    char   buf[SDAT_SIZE];

    hf = CreateFileA("D:\\settings.dat", GENERIC_READ, FILE_SHARE_READ,
        NULL, OPEN_EXISTING, 0, NULL);
    if (hf == INVALID_HANDLE_VALUE) return;
    if (!ReadFile(hf, buf, SDAT_SIZE, &nRead, NULL) || nRead < SDAT_SIZE)
    {
        CloseHandle(hf); return;
    }
    CloseHandle(hf);

    if (buf[0] != SDAT_MAGIC_0 || buf[1] != SDAT_MAGIC_1 ||
        buf[2] != SDAT_MAGIC_2 || buf[3] != SDAT_MAGIC_3 ||
        buf[4] != SDAT_VERSION) return;

    memcpy(&g_show_plants, buf + 8, 4);
    memcpy(&g_show_trees, buf + 12, 4);
    memcpy(&g_show_clouds, buf + 16, 4);
    memcpy(&g_view_distance, buf + 20, 4);
    if (g_view_distance < VIEW_DIST_MIN) g_view_distance = VIEW_DIST_MIN;
    if (g_view_distance > ViewDistMax()) g_view_distance = ViewDistMax();
    /* Files from before v1.5 have 0 here, which means the default         */
    memcpy(&mobs, buf + 24, 4);
    if (mobs >= 1 && mobs <= 3) g_mobs = mobs - 1;
    LoadStep(buf + 28, 3, &g_tips);
    LoadStep(buf + 32, VOLUME_MAX + 1, &g_music_volume);
    LoadStep(buf + 36, VOLUME_MAX + 1, &g_sound_volume);
    LoadStep(buf + 40, 2, &g_video_res);
    LoadStep(buf + 44, 2, &g_video_aa);
    LoadStep(buf + 48, 2, &g_weather);
}

void Menu_SaveSettings(void)
{
    HANDLE hf;
    DWORD  nWritten;
    char   buf[SDAT_SIZE];
    int    mobs = g_mobs + 1;

    memset(buf, 0, SDAT_SIZE);
    buf[0] = SDAT_MAGIC_0; buf[1] = SDAT_MAGIC_1;
    buf[2] = SDAT_MAGIC_2; buf[3] = SDAT_MAGIC_3;
    buf[4] = SDAT_VERSION;

    memcpy(buf + 8, &g_show_plants, 4);
    memcpy(buf + 12, &g_show_trees, 4);
    memcpy(buf + 16, &g_show_clouds, 4);
    memcpy(buf + 20, &g_view_distance, 4);
    memcpy(buf + 24, &mobs, 4);
    SaveStep(buf + 28, g_tips);
    SaveStep(buf + 32, g_music_volume);
    SaveStep(buf + 36, g_sound_volume);
    SaveStep(buf + 40, g_video_res);
    SaveStep(buf + 44, g_video_aa);
    SaveStep(buf + 48, g_weather);

    hf = CreateFileA("D:\\settings.dat", GENERIC_WRITE, 0,
        NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hf == INVALID_HANDLE_VALUE) return;
    WriteFile(hf, buf, SDAT_SIZE, &nWritten, NULL);
    CloseHandle(hf);
}

/* =========================================================================
   Render state helpers
========================================================================= */

static void SetMenuRS(void)
{
    s_pDev->SetRenderState(D3DRS_ZENABLE, FALSE);
    s_pDev->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
    s_pDev->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
    s_pDev->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
    s_pDev->SetRenderState(D3DRS_FOGENABLE, FALSE);
}

static void RestoreRS(void)
{
    s_pDev->SetRenderState(D3DRS_ZENABLE, TRUE);
    s_pDev->SetRenderState(D3DRS_ZWRITEENABLE, TRUE);
    s_pDev->SetRenderState(D3DRS_ALPHATESTENABLE, TRUE);
    s_pDev->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
    s_pDev->SetRenderState(D3DRS_FOGENABLE, TRUE);
    s_pDev->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
    s_pDev->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    s_pDev->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
    s_pDev->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
    s_pDev->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
    s_pDev->SetTexture(0, NULL);
}

static void DrawRect(float x, float y, float w, float h, DWORD col)
{
    typedef struct { float x, y, z, rhw; DWORD c; } FV;
    FV v[4] = {
        {x,   y,   1.f, 1.f, col},
        {x + w, y,   1.f, 1.f, col},
        {x,   y + h, 1.f, 1.f, col},
        {x + w, y + h, 1.f, 1.f, col}
    };
    /* Font_Draw leaves the depth test on, and the world is behind us       */
    s_pDev->SetRenderState(D3DRS_ZENABLE, FALSE);
    s_pDev->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
    s_pDev->SetTexture(0, NULL);
    s_pDev->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
    s_pDev->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_DIFFUSE);
    s_pDev->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
    s_pDev->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_DIFFUSE);
    s_pDev->SetVertexShader(D3DFVF_XYZRHW | D3DFVF_DIFFUSE);
    s_pDev->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, v, sizeof(FV));
}

static void DrawBackground(void)
{
    float sw = (float)g_dwDisplayW;
    float sh = (float)g_dwDisplayH;

    DrawRect(0.f, 0.f, sw, sh, 0xFF000000);

    if (s_pUI)
    {
        typedef struct { float x, y, z, rhw; DWORD c; float u, v; } FT;
        FT v[4] = {
            {0.f, 0.f, 1.f, 1.f, 0xFFFFFFFF, 0.f, 0.f},
            {sw,  0.f, 1.f, 1.f, 0xFFFFFFFF, 1.f, 0.f},
            {0.f, sh,  1.f, 1.f, 0xFFFFFFFF, 0.f, 1.f},
            {sw,  sh,  1.f, 1.f, 0xFFFFFFFF, 1.f, 1.f}
        };
        s_pDev->SetTexture(0, s_pUI);
        s_pDev->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
        s_pDev->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
        s_pDev->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
        s_pDev->SetVertexShader(D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1);
        s_pDev->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, v, sizeof(FT));
        s_pDev->SetTexture(0, NULL);
    }
}

/* Translucent box */
static void Panel(float x, float y, float w, float h, DWORD col)
{
    s_pDev->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
    s_pDev->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
    s_pDev->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
    DrawRect(x, y, w, h, col);
    s_pDev->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
}

static void Centred(Font* f, const char* t, float cx, float y, DWORD col)
{
    if (f) Font_Draw(f, t, cx - Font_Width(f, t) * 0.5f, y, col);
}

/* One menu row.  With a value, the label goes left and the value right.    */
static void Row(float x, float y, float w, float h, int sel,
    const char* label, const char* value)
{
    float u = UI(), ty = y + (h - Font_Height(s_pFont)) * 0.5f;
    DWORD col = sel ? 0xFFFFFF60 : 0xFFE0E0E0;

    Panel(x, y, w, h, sel ? 0xD0405030 : 0xA0101418);
    if (sel) DrawRect(x, y, 3.0f * u, h, 0xFF90D040);
    if (!s_pFont) return;
    if (!value)
    {
        Centred(s_pFont, label, x + w * 0.5f, ty, col);
        return;
    }
    Font_Draw(s_pFont, label, x + 14.0f * u, ty, col);
    Font_Draw(s_pFont, value, x + w - 14.0f * u - Font_Width(s_pFont, value), ty,
        sel ? 0xFFFFFFFF : 0xFFA8D878);
}

static const char* Number(int n)
{
    static char t[4];
    int i = 0;
    if (n >= 10) t[i++] = (char)('0' + n / 10);
    t[i++] = (char)('0' + n % 10);
    t[i] = '\0';
    return t;
}

static const char* SettingValue(int i)
{
    switch (i)
    {
    case SET_PLANTS: return g_show_plants ? "On" : "Off";
    case SET_TREES:  return g_show_trees ? "On" : "Off";
    case SET_CLOUDS: return g_show_clouds ? "On" : "Off";
    case SET_WEATHER: return g_weather ? "On" : "Off";
    case SET_VDIST:  return Number(g_view_distance);
    case SET_MOBS:   return g_mobs == MOBS_ALL ? "All" :
        g_mobs == MOBS_FRIENDLY ? "Friendly" : "Off";
    case SET_TIPS:   return g_tips == TIPS_FADE ? "Fade out" :
        g_tips == TIPS_ALWAYS ? "Always" : "Off";
    case SET_MUSIC:  return g_music_volume ? Number(g_music_volume) : "Off";
    case SET_SOUND:  return g_sound_volume ? Number(g_sound_volume) : "Off";
    case SET_VIDEO:  return g_video_res == VIDEO_480 ? "480" : "Auto";
    case SET_AA:     return g_video_aa ? "2x" : "Off";
    }
    return NULL;
}

static const char* s_help_left[6][2] = {
    { "Left stick",  "Move" },
    { "Right stick", "Look" },
    { "A",           "Jump, or fly up" },
    { "B",           "Fly (creative)" },
    { "LT",          "Break or attack" },
    { "RT",          "Place, use, or eat" }
};
static const char* s_help_right[6][2] = {
    { "D-pad",       "Change item" },
    { "X",           "Inventory" },
    { "L3",          "Fly down" },
    { "R3",          "Zoom" },
    { "Start",       "Pause" },
    { "Back",        "Performance" }
};
static const int s_help_count = 6;

/* =========================================================================
   Public draw functions -- rendering only, no allocation
========================================================================= */

void Menu_MainDraw(float daylight)
{
    float u = UI(), w = 220.0f * u, h = 34.0f * u, step = 41.0f * u;
    float x = ((float)g_dwDisplayW - w) * 0.5f, y = 200.0f * u;
    int   i;
    (void)daylight;

    SetMenuRS();
    DrawBackground();
    for (i = 0; i < MAIN_ITEM_COUNT; i++)
        Row(x, y + (float)i * step, w, h, i == s_main_sel, s_main_labels[i], NULL);
    RestoreRS();
}

void Menu_SettingsDraw(void)
{
    float u = UI(), w = 330.0f * u, h = 19.5f * u, step = 21.6f * u;
    float x = ((float)g_dwDisplayW - w) * 0.5f, y = 176.0f * u;
    float cx = (float)g_dwDisplayW * 0.5f;
    const char* note;
    int   i;

    SetMenuRS();
    DrawBackground();
    for (i = 0; i < SET_COUNT; i++)
        Row(x, y + (float)i * step, w, h, i == s_set_sel, s_set_labels[i],
            i == SET_BACK ? NULL : SettingValue(i));

    note = Render_NeedsRestart() ?
        "Quit and start XbCraft again to apply the video settings" :
        "Left and right change a setting";
    Panel(0.0f, y + (float)SET_COUNT * step + 1.0f * u, (float)g_dwDisplayW,
        17.0f * u, 0xA0000000);
    Centred(s_pHelpFont, note, cx, y + (float)SET_COUNT * step + 5.0f * u,
        Render_NeedsRestart() ? 0xFFFFFF60 : 0xFFC0C0C0);
    RestoreRS();
}

void Menu_HelpDraw(void)
{
    float u = UI(), line = 27.0f * u, y = 232.0f * u;
    float left = ((float)g_dwDisplayW - 560.0f * u) * 0.5f;
    int   i;

    SetMenuRS();
    DrawBackground();
    Panel(left, 188.0f * u, 560.0f * u, 236.0f * u, 0xC0101418);
    Centred(s_pFont, "Controls", (float)g_dwDisplayW * 0.5f, 202.0f * u, 0xFFFFFF60);
    for (i = 0; s_pHelpFont && i < s_help_count; i++)
    {
        float ty = y + (float)i * line;
        Font_Draw(s_pHelpFont, s_help_left[i][0], left + 20.0f * u, ty, 0xFFA8D878);
        Font_Draw(s_pHelpFont, s_help_left[i][1], left + 112.0f * u, ty, 0xFFFFFFFF);
        Font_Draw(s_pHelpFont, s_help_right[i][0], left + 318.0f * u, ty, 0xFFA8D878);
        Font_Draw(s_pHelpFont, s_help_right[i][1], left + 388.0f * u, ty, 0xFFFFFFFF);
    }
    Centred(s_pFont, "A  Recipes          B  Back", (float)g_dwDisplayW * 0.5f,
        400.0f * u, 0xFFFFFF60);
    RestoreRS();
}

void Menu_PauseDraw(void)
{
    float u = UI(), w = 230.0f * u, h = 30.0f * u, step = 35.0f * u;
    float x = ((float)g_dwDisplayW - w) * 0.5f, y = 150.0f * u;
    int   i;

    SetMenuRS();
    Panel(0.0f, 0.0f, (float)g_dwDisplayW, (float)g_dwDisplayH, 0x60000000);
    Centred(s_pFont, "Paused", (float)g_dwDisplayW * 0.5f, 120.0f * u, 0xFFFFFFFF);
    for (i = 0; i < PAUSE_ITEM_COUNT; i++)
        Row(x, y + (float)i * step, w, h, i == s_pause_sel, s_pause_labels[i], NULL);
    RestoreRS();
}

/* =========================================================================
   Public update functions
========================================================================= */

int Menu_MainAction(void) { return s_main_action; }

void Menu_MainUpdate(WORD pressed)
{
    s_main_action = 0;
    if (pressed & BTN_DPAD_UP) { s_main_sel--; if (s_main_sel < 0) s_main_sel = MAIN_ITEM_COUNT - 1; }
    if (pressed & BTN_DPAD_DOWN) { s_main_sel++; if (s_main_sel >= MAIN_ITEM_COUNT) s_main_sel = 0; }
    if (pressed & (BTN_A | BTN_START))
    {
        switch (s_main_sel)
        {
        case MAIN_ITEM_NEW:      s_main_action = MENU_ACTION_NEW_GAME; break;
        case MAIN_ITEM_LOAD:     s_main_action = MENU_ACTION_RESUME;   break;
        case MAIN_ITEM_SETTINGS: s_main_action = MENU_ACTION_SETTINGS; break;
        case MAIN_ITEM_HELP:     s_main_action = MENU_ACTION_HELP;     break;
        case MAIN_ITEM_QUIT:     s_main_action = MENU_ACTION_QUIT;     break;
        }
    }
}


int Menu_HelpUpdate(WORD pressed)
{
    if (pressed & (BTN_B | BTN_START)) return 1;
    if (pressed & BTN_A) return 2;
    return 0;
}

/* =========================================================================
   Mode Select  (New Game -> CREATIVE / SURVIVAL)
========================================================================= */

static int s_mode_sel = 0;   /* 0 = Creative, 1 = Survival */

static const char* s_mode_labels[2] = { "Creative", "Survival" };
static const char* s_mode_descs[2] = {
    "Every block, free flight, and no danger",
    "Gather, craft, and live through the night"
};

void Menu_ModeSelectOpen(void)
{
    s_mode_sel = 0;
}

void Menu_ModeSelectDraw(void)
{
    float u = UI(), w = 220.0f * u, h = 34.0f * u, step = 41.0f * u;
    float x = ((float)g_dwDisplayW - w) * 0.5f, y = 240.0f * u;
    float cx = (float)g_dwDisplayW * 0.5f;
    int   i;

    SetMenuRS();
    DrawBackground();
    Centred(s_pFont, "Choose a mode", cx, 210.0f * u, 0xFFFFFFFF);
    for (i = 0; i < 2; i++)
        Row(x, y + (float)i * step, w, h, i == s_mode_sel, s_mode_labels[i], NULL);
    Panel(cx - 170.0f * u, y + 2.0f * step + 4.0f * u, 340.0f * u, 22.0f * u, 0xA0000000);
    Centred(s_pHelpFont, s_mode_descs[s_mode_sel], cx,
        y + 2.0f * step + 10.0f * u, 0xFFE0E0E0);
    RestoreRS();
}

int Menu_ModeSelectUpdate(WORD pressed)
{
    if (pressed & (BTN_DPAD_UP | BTN_DPAD_DOWN))
        s_mode_sel ^= 1;
    if (pressed & BTN_B)
        return MODESEL_BACK;
    if (pressed & (BTN_A | BTN_START))
        return (s_mode_sel == 0) ? MODESEL_CREATIVE : MODESEL_SURVIVAL;
    return MODESEL_NONE;
}

/* =========================================================================
   Version string -- lower-right corner of the title screen
========================================================================= */

void Menu_VersionDraw(void)
{
    float sw = (float)g_dwDisplayW;
    float sh = (float)g_dwDisplayH;
    float tw;

    if (!s_pFont) return;

    s_pDev->SetRenderState(D3DRS_ZENABLE, FALSE);
    s_pDev->SetRenderState(D3DRS_FOGENABLE, FALSE);
    s_pDev->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);

    tw = Font_Width(s_pFont, XBCRAFT_VERSION);
    Font_Draw(s_pFont, XBCRAFT_VERSION, sw - tw - 24.0f * UI(), sh - 32.0f * UI(), 0xFFFFFFFF);
}

int Menu_PauseUpdate(WORD pressed)
{
    int action = MENU_ACTION_NONE;
    if (pressed & BTN_B) return MENU_ACTION_RESUME;
    if (pressed & BTN_DPAD_UP) { s_pause_sel--; if (s_pause_sel < 0) s_pause_sel = PAUSE_ITEM_COUNT - 1; }
    if (pressed & BTN_DPAD_DOWN) { s_pause_sel++; if (s_pause_sel >= PAUSE_ITEM_COUNT) s_pause_sel = 0; }
    if (pressed & (BTN_A | BTN_START))
    {
        switch (s_pause_sel)
        {
        case PAUSE_ITEM_RESUME:    action = MENU_ACTION_RESUME;    break;
        case PAUSE_ITEM_SAVE:      action = MENU_ACTION_SAVE;      break;
        case PAUSE_ITEM_SETTINGS:  action = MENU_ACTION_SETTINGS;  break;
        case PAUSE_ITEM_NEW_GAME:  action = MENU_ACTION_NEW_GAME;  break;
        case PAUSE_ITEM_QUIT:      action = MENU_ACTION_QUIT;      break;
        }
    }
    return action;
}

/* Change a setting by one step, and wrap around unless it is a volume      */
static void ChangeSetting(int i, int dir)
{
    int top = ViewDistMax(), rebuild = 0;
    switch (i)
    {
    case SET_PLANTS: g_show_plants = !g_show_plants; rebuild = 1; break;
    case SET_TREES:  g_show_trees = !g_show_trees;   rebuild = 1; break;
    case SET_CLOUDS: g_show_clouds = !g_show_clouds; rebuild = 1; break;
    case SET_WEATHER: g_weather = !g_weather; break;
    case SET_VDIST:
        g_view_distance += dir;
        if (g_view_distance > top) g_view_distance = VIEW_DIST_MIN;
        if (g_view_distance < VIEW_DIST_MIN) g_view_distance = top;
        break;
    case SET_MOBS: g_mobs = (g_mobs + 3 - dir) % 3; break;
    case SET_TIPS: g_tips = (g_tips + 3 + dir) % 3; break;
    case SET_MUSIC:
        g_music_volume += dir;
        if (g_music_volume > VOLUME_MAX) g_music_volume = VOLUME_MAX;
        if (g_music_volume < 0) g_music_volume = 0;
        Sound_ApplyVolume();
        break;
    case SET_SOUND:
        g_sound_volume += dir;
        if (g_sound_volume > VOLUME_MAX) g_sound_volume = VOLUME_MAX;
        if (g_sound_volume < 0) g_sound_volume = 0;
        break;
    case SET_VIDEO: g_video_res = !g_video_res; break;
    case SET_AA:    g_video_aa = !g_video_aa; break;
    }
    if (rebuild) { Chunks_MarkAllDirty(); Chunks_RebuildAll(); }
}

int Menu_SettingsUpdate(WORD pressed)
{
    int dir = 0;
    if (pressed & BTN_DPAD_UP)   s_set_sel = (s_set_sel + SET_COUNT - 1) % SET_COUNT;
    if (pressed & BTN_DPAD_DOWN) s_set_sel = (s_set_sel + 1) % SET_COUNT;
    if (pressed & (BTN_B | BTN_BACK)) { Menu_SaveSettings(); return 1; }
    if (pressed & (BTN_A | BTN_START))
    {
        if (s_set_sel == SET_BACK) { Menu_SaveSettings(); return 1; }
        dir = 1;
    }
    else if (pressed & BTN_DPAD_RIGHT) dir = 1;
    else if (pressed & BTN_DPAD_LEFT)  dir = -1;
    if (dir && s_set_sel != SET_BACK)
    {
        ChangeSetting(s_set_sel, dir);
        Menu_SaveSettings();
    }
    return 0;
}

void Menu_SettingsOpen(void)
{
    s_set_sel = 0;
}

void Menu_PauseOpen(void)
{
    s_pause_sel = 0;
}

int Menu_SettingsActive(void) { return 0; }
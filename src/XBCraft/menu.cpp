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
#include "map.h"
#include "slot.h"
#include "game.h"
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
static IDirect3DTexture8* s_pWorlds = NULL;    /* pictures of lands, and icons */
static Font* s_pFont = NULL;
static Font* s_pHelpFont = NULL;   /* two columns have to fit in 640 pixels  */

/* Menu item indices */
#define MAIN_ITEM_CONTINUE 0
#define MAIN_ITEM_WORLDS   1
#define MAIN_ITEM_SETTINGS 2
#define MAIN_ITEM_HELP     3
#define MAIN_ITEM_QUIT     4
#define MAIN_ITEM_COUNT    5

#define PAUSE_ITEM_RESUME    0
#define PAUSE_ITEM_SAVE      1
#define PAUSE_ITEM_SETTINGS  2
#define PAUSE_ITEM_QUIT      3
#define PAUSE_ITEM_COUNT     4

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
#define SET_MAP        11
#define SET_BACK       12
#define SET_COUNT      13

static int s_main_sel = 0;
static int s_main_action = 0;
static int s_pause_sel = 0;
static int s_set_sel = 0;

/* File-scope label arrays -- no static locals (MSVC2003 static init guard) */
static const char* s_main_labels[MAIN_ITEM_COUNT] =
{ "Continue", "Worlds", "Settings", "Help", "Quit" };
static const char* s_pause_labels[PAUSE_ITEM_COUNT] =
{ "Resume", "Save", "Settings", "Save and quit" };
static const char* s_set_labels[SET_COUNT] =
{ "Plants", "Trees", "Clouds", "Weather", "View distance", "Mobs", "Tips", "Music",
  "Sound effects", "Resolution", "Anti-aliasing", "Mini map", "Back" };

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
    if (!s_pWorlds) s_pWorlds = Tex_Load("D:\\tex\\worlds.png");

    Menu_LoadSettings();
    Menu_SaveSettings();
}

void Menu_Shutdown(void)
{
    if (s_pFont) { Font_Free(s_pFont); s_pFont = NULL; }
    if (s_pHelpFont) { Font_Free(s_pHelpFont); s_pHelpFont = NULL; }
    if (s_pUI) { Tex_Free(s_pUI); s_pUI = NULL; }
    if (s_pWorlds) { Tex_Free(s_pWorlds); s_pWorlds = NULL; }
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
    /* Anti-aliasing was on by default until v1.10 and used bytes 44 to 47.
       The new place makes old files start with it off.                    */
    LoadStep(buf + 52, 2, &g_video_aa);
    LoadStep(buf + 48, 2, &g_weather);
    LoadStep(buf + 56, 3, &g_map);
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
    SaveStep(buf + 52, g_video_aa);
    SaveStep(buf + 48, g_weather);
    SaveStep(buf + 56, g_map);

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
    case SET_MAP:    return g_map == MAP_OFF ? "Off" : g_map == MAP_NEAR ? "Near" : "Far";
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
        Row(x, y + (float)i * step, w, h, i == s_main_sel,
            i == MAIN_ITEM_CONTINUE && !Slot_Info(Slot_Current()) ? "New world" : s_main_labels[i], NULL);
    /* Which world that is */
    if (s_main_sel == MAIN_ITEM_CONTINUE && Slot_Info(Slot_Current()))
    {
        Panel(x - 30.0f * u, y - 24.0f * u, w + 60.0f * u, 20.0f * u, 0xA0000000);
        Centred(s_pHelpFont, Slot_Info(Slot_Current())->name, (float)g_dwDisplayW * 0.5f,
            y - 19.0f * u, 0xFFA8D878);
    }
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
        case MAIN_ITEM_CONTINUE: s_main_action = MENU_ACTION_RESUME;   break;
        case MAIN_ITEM_WORLDS:   s_main_action = MENU_ACTION_WORLDS;   break;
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
   Worlds
   A list of the save slots, what to do with one, and the setup of a new one.
   The screen asks main.cpp for the work: see Menu_WorldsUpdate().
========================================================================= */

/* Screens */
#define WS_LIST     0
#define WS_ACTIONS  1
#define WS_CONFIRM  2
#define WS_NEW      3
#define WS_KEYS     4

/* Pictures in worlds.png, which is 256x64: five lands of 32x32, then icons of
   16x16.  tools/atlas/worlds.py makes it.                                  */
#define PIC_LANDS    0
#define PIC_SURVIVAL 5
#define PIC_CREATIVE 6
#define PIC_EMPTY    7
#define PIC_COPY     8
#define PIC_DELETE   9
#define PIC_RESTORE  10
#define PIC_TIME     11

#define ACT_PLAY     0
#define ACT_RENAME   1
#define ACT_COPY     2
#define ACT_BACKUP   3
#define ACT_RESTORE  4
#define ACT_DELETE   5
#define ACT_COUNT    6
static const char* const s_act_labels[ACT_COUNT] = {
    "Play", "Rename", "Copy to a free slot", "Save a backup", "Restore the backup", "Delete"
};
static const signed char s_act_code[ACT_COUNT] = {
    WORLDS_PLAY, WORLDS_RENAME, WORLDS_COPY, WORLDS_BACKUP, WORLDS_RESTORE, WORLDS_DELETE
};

#define NEW_NAME     0
#define NEW_MODE     1
#define NEW_SEED     2
#define NEW_CREATE   3
#define NEW_COUNT    4

#define SEED_MAX     12
#define KEY_COLS     10
#define KEY_ROWS     4
static const char* const s_keys[KEY_ROWS] = {
    "1234567890", "QWERTYUIOP", "ASDFGHJKL-", "ZXCVBNM'.!"
};

static int  s_ws = WS_LIST;
static int  s_slot_sel = 0, s_act_sel = 0, s_new_sel = 0;
static int  s_confirm = 0;              /* the WORLDS_* code to confirm     */
static char s_name[SLOT_NAME_MAX + 1];
static char s_seed[SEED_MAX + 1];
static int  s_new_mode = MODE_SURVIVAL;
static char* s_edit = s_name;           /* what the keyboard types into     */
static int  s_edit_max = SLOT_NAME_MAX;
static int  s_key_x = 0, s_key_y = 1;
static int  s_renaming = 0;
static int  s_has_backup = 0;
static const char* s_ws_note = NULL;

void Menu_WorldsOpen(void)
{
    s_ws = WS_LIST;
    s_slot_sel = Slot_Current();
    s_ws_note = NULL;
}

void Menu_WorldsMessage(const char* text)
{
    s_ws = WS_LIST;
    s_ws_note = text;
}

int         Menu_WorldsSlot(void) { return s_slot_sel; }
const char* Menu_WorldsName(void) { return s_name; }
int         Menu_WorldsMode(void) { return s_new_mode; }

/* A number is used as it is, and a word is turned into one                 */
int Menu_WorldsSeed(void)
{
    unsigned int n = 0, h = 2166136261u;
    int i, digits = 1, from = s_seed[0] == '-' ? 1 : 0;
    if (!s_seed[0]) return 0;
    for (i = 0; s_seed[i]; i++) h = (h ^ (unsigned char)s_seed[i]) * 16777619u;
    for (i = from; s_seed[i]; i++)
    {
        if (s_seed[i] < '0' || s_seed[i] > '9') { digits = 0; break; }
        n = n * 10u + (unsigned int)(s_seed[i] - '0');
    }
    if (digits && i > from && n) return from ? -(int)n : (int)n;
    return h ? (int)h : 1;
}

static char* AddText(char* p, const char* s)
{
    while (*s) *p++ = *s++;
    *p = '\0';
    return p;
}

static char* AddInt(char* p, int n)
{
    char t[12];
    int  i = 0;
    unsigned int u = n < 0 ? 0u - (unsigned int)n : (unsigned int)n;
    if (n < 0) *p++ = '-';
    do { t[i++] = (char)('0' + u % 10u); u /= 10u; } while (u);
    while (i > 0) *p++ = t[--i];
    *p = '\0';
    return p;
}

static void Picture(int pic, float x, float y, float size)
{
    typedef struct { float x, y, z, rhw; DWORD c; float u, v; } FT;
    FT    v[4];
    float s = pic < 5 ? 32.0f : 16.0f;
    float px = pic < 5 ? (float)pic * 32.0f : 160.0f + (float)((pic - 5) % 6) * 16.0f;
    float py = pic < 5 ? 0.0f : (float)((pic - 5) / 6) * 16.0f;
    int   i;
    if (!s_pWorlds) return;
    for (i = 0; i < 4; i++)
    {
        v[i].x = x + ((i & 1) ? size : 0.0f);
        v[i].y = y + ((i & 2) ? size : 0.0f);
        v[i].z = v[i].rhw = 1.0f;
        v[i].c = 0xFFFFFFFF;
        v[i].u = (px + ((i & 1) ? s : 0.0f)) / 256.0f;
        v[i].v = (py + ((i & 2) ? s : 0.0f)) / 64.0f;
    }
    s_pDev->SetRenderState(D3DRS_ZENABLE, FALSE);
    s_pDev->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
    s_pDev->SetRenderState(D3DRS_ALPHATESTENABLE, TRUE);
    s_pDev->SetRenderState(D3DRS_ALPHAREF, 0x7F);
    s_pDev->SetRenderState(D3DRS_ALPHAFUNC, D3DCMP_GREATER);
    s_pDev->SetTexture(0, s_pWorlds);
    s_pDev->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
    s_pDev->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    s_pDev->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
    s_pDev->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
    s_pDev->SetTextureStageState(0, D3DTSS_MAGFILTER, D3DTEXF_POINT);
    s_pDev->SetTextureStageState(0, D3DTSS_MINFILTER, D3DTEXF_POINT);
    s_pDev->SetVertexShader(D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1);
    s_pDev->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, v, sizeof(FT));
    s_pDev->SetTextureStageState(0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
    s_pDev->SetTextureStageState(0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
    s_pDev->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
    s_pDev->SetTexture(0, NULL);
}

static void TextAt(Font* f, const char* s, float x, float y, DWORD c)
{
    if (f) Font_Draw(f, s, x, y, c);
}

/* One slot: picture, name, mode, day, and time played                      */
static void Card(int slot, float x, float y, float w, float h, int sel)
{
    const SlotInfo* info = Slot_Info(slot);
    float u = UI(), tx = x + h + 8.0f * u;
    char  buf[48];
    char* p;

    Panel(x, y, w, h, sel ? 0xD0405030 : 0xB0101418);
    if (sel) DrawRect(x, y, 3.0f * u, h, 0xFF90D040);
    if (!info)
    {
        Picture(PIC_EMPTY, x + 14.0f * u, y + 10.0f * u, h - 20.0f * u);
        TextAt(s_pFont, "New world", tx, y + (h - 14.0f * u) * 0.5f, sel ? 0xFFFFFF60 : 0xFFA0A0A0);
        return;
    }
    Picture(PIC_LANDS + info->picture, x + 7.0f * u, y + 4.0f * u, h - 8.0f * u);
    TextAt(s_pFont, info->name, tx, y + 8.0f * u, sel ? 0xFFFFFF60 : 0xFFFFFFFF);
    Picture(info->mode == MODE_SURVIVAL ? PIC_SURVIVAL : PIC_CREATIVE, tx, y + 28.0f * u, 18.0f * u);
    p = AddText(buf, info->mode == MODE_SURVIVAL ? "Survival   Day " : "Creative   Day ");
    AddInt(p, info->days);
    TextAt(s_pHelpFont, buf, tx + 24.0f * u, y + 32.0f * u, 0xFFC8D8B8);
    Picture(PIC_TIME, x + w - 104.0f * u, y + 28.0f * u, 18.0f * u);
    p = AddInt(buf, info->seconds / 3600);
    p = AddText(p, " h ");
    p = AddInt(p, info->seconds / 60 % 60);
    AddText(p, " min");
    TextAt(s_pHelpFont, buf, x + w - 82.0f * u, y + 32.0f * u, 0xFFC8D8B8);
}

/* Text being typed, with a cursor */
static void Field(float x, float y, float w, const char* label, const char* text, int max)
{
    float u = UI(), tx = x + 90.0f * u;
    int   n = (int)strlen(text);
    Panel(x, y, w, 30.0f * u, 0xD0101418);
    TextAt(s_pHelpFont, label, x + 12.0f * u, y + 11.0f * u, 0xFFA8D878);
    TextAt(s_pFont, text, tx, y + 8.0f * u, 0xFFFFFFFF);
    if (n < max && s_pFont && (GetTickCount() / 400) % 2)
        DrawRect(tx + Font_Width(s_pFont, text) + 2.0f * u, y + 6.0f * u, 2.0f * u, 18.0f * u, 0xFFFFFF60);
}

static void DrawKeys(float cx, float y)
{
    float u = UI(), cell = 36.0f * u, x = cx - cell * KEY_COLS * 0.5f;
    char  key[2];
    int   i, k;
    Field(cx - 180.0f * u, y, 360.0f * u, s_edit == s_seed ? "Seed" : "Name", s_edit, s_edit_max);
    y += 40.0f * u;
    key[1] = '\0';
    for (i = 0; i < KEY_ROWS; i++)
        for (k = 0; k < KEY_COLS; k++)
        {
            int   sel = i == s_key_y && k == s_key_x;
            float kx = x + (float)k * cell, ky = y + (float)i * 32.0f * u;
            Panel(kx + u, ky + u, cell - 2.0f * u, 30.0f * u, sel ? 0xE0506838 : 0xB0101418);
            key[0] = s_keys[i][k];
            Centred(s_pFont, key, kx + cell * 0.5f, ky + 8.0f * u, sel ? 0xFFFFFF60 : 0xFFE0E0E0);
        }
}

static const char* ConfirmText(int line)
{
    if (s_confirm == WORLDS_DELETE)
        return line ? "The world and its backup are gone for good." : "Delete this world?";
    return line ? "Everything since the backup is lost." : "Restore the backup?";
}

void Menu_WorldsDraw(void)
{
    float u = UI(), cx = (float)g_dwDisplayW * 0.5f, w = 440.0f * u, x = cx - w * 0.5f;
    float y = 176.0f * u;
    const SlotInfo* info = Slot_Info(s_slot_sel);
    const char* hint = "";
    char  buf[32];
    int   i;

    SetMenuRS();
    DrawBackground();
    switch (s_ws)
    {
    case WS_LIST:
        for (i = 0; i < SLOT_COUNT; i++)
            Card(i, x, y + (float)i * 68.0f * u, w, 62.0f * u, i == s_slot_sel);
        hint = info ? "A  Play      X  Rename, copy, back up, or delete      B  Back" :
            "A  New world      B  Back";
        break;
    case WS_ACTIONS:
        Card(s_slot_sel, x, y, w, 62.0f * u, 0);
        for (i = 0; i < ACT_COUNT; i++)
        {
            static const signed char icon[ACT_COUNT] = { -1, -1, PIC_COPY, PIC_COPY, PIC_RESTORE, PIC_DELETE };
            float ry = y + (70.0f + (float)i * 26.0f) * u;
            Row(cx - 130.0f * u, ry, 260.0f * u, 24.0f * u, i == s_act_sel,
                i == ACT_RESTORE && !s_has_backup ? "No backup yet" : s_act_labels[i], "");
            if (icon[i] >= 0) Picture(icon[i], cx - 156.0f * u, ry + 2.0f * u, 20.0f * u);
        }
        hint = "A  Choose      B  Back";
        break;
    case WS_CONFIRM:
        Card(s_slot_sel, x, y, w, 62.0f * u, 0);
        Panel(x, y + 76.0f * u, w, 74.0f * u, 0xD0301010);
        Centred(s_pFont, ConfirmText(0), cx, y + 90.0f * u, 0xFFFFFFFF);
        Centred(s_pHelpFont, ConfirmText(1), cx, y + 120.0f * u, 0xFFFFC0A0);
        hint = "X  Yes      B  No";
        break;
    case WS_NEW:
        Row(x, y, w, 34.0f * u, s_new_sel == NEW_NAME, "Name", s_name);
        Row(x, y + 40.0f * u, w, 34.0f * u, s_new_sel == NEW_MODE, "Mode",
            s_new_mode == MODE_SURVIVAL ? "Survival" : "Creative");
        Row(x, y + 80.0f * u, w, 34.0f * u, s_new_sel == NEW_SEED, "Seed", s_seed[0] ? s_seed : "Random");
        Row(x, y + 120.0f * u, w, 34.0f * u, s_new_sel == NEW_CREATE, "Create the world", NULL);
        Panel(x, y + 162.0f * u, w, 22.0f * u, 0xA0000000);
        Centred(s_pHelpFont, s_new_sel == NEW_SEED ? "The same seed makes the same land. You still start at a random place" :
            s_new_mode == MODE_SURVIVAL ? "Gather, craft, and live through the night" :
            "Every block, free flight, and no danger", cx, y + 168.0f * u, 0xFFE0E0E0);
        hint = "A  Choose      B  Back";
        break;
    case WS_KEYS:
        DrawKeys(cx, y);
        hint = "A  Type    X  Delete    Y  Space    Start  Done    B  Cancel";
        break;
    }
    /* The seed, for those who want to share their world                    */
    if (s_ws == WS_ACTIONS && info)
    {
        AddInt(AddText(buf, "Seed "), info->seed);
        TextAt(s_pHelpFont, buf, x + w - 12.0f * u - (s_pHelpFont ? Font_Width(s_pHelpFont, buf) : 0.0f),
            y + 10.0f * u, 0xFFA0A0A0);
    }
    if (s_ws == WS_LIST && s_ws_note)
        Centred(s_pHelpFont, s_ws_note, cx, y + 210.0f * u, 0xFFFFFF60);
    Panel(0.0f, 426.0f * u, (float)g_dwDisplayW, 20.0f * u, 0xA0000000);
    Centred(s_pHelpFont, hint, cx, 431.0f * u, 0xFFC0C0C0);
    RestoreRS();
}

void Menu_WorldsBusyDraw(float done)
{
    float u = UI(), cx = (float)g_dwDisplayW * 0.5f;
    if (done > 1.0f) done = 1.0f;
    SetMenuRS();
    DrawBackground();
    Panel(cx - 160.0f * u, 220.0f * u, 320.0f * u, 74.0f * u, 0xD0101418);
    Centred(s_pFont, "Copying the world", cx, 234.0f * u, 0xFFFFFFFF);
    Centred(s_pHelpFont, "Do not turn off the console", cx, 256.0f * u, 0xFFC0C0C0);
    DrawRect(cx - 140.0f * u, 276.0f * u, 280.0f * u, 8.0f * u, 0xFF000000);
    DrawRect(cx - 139.0f * u, 277.0f * u, 278.0f * u * done, 6.0f * u, 0xFF90D040);
    RestoreRS();
}

static void OpenKeys(char* text, int max)
{
    s_edit = text;
    s_edit_max = max;
    s_key_x = 0;
    s_key_y = text == s_seed ? 0 : 1;
    s_ws = WS_KEYS;
}

static void StartSetup(void)
{
    AddInt(AddText(s_name, "World "), s_slot_sel + 1);
    s_seed[0] = '\0';
    s_new_sel = NEW_CREATE;
    s_new_mode = MODE_SURVIVAL;
    s_ws = WS_NEW;
}

static int UpdateKeys(WORD pressed)
{
    int n = (int)strlen(s_edit);
    if (pressed & BTN_DPAD_LEFT)  s_key_x = (s_key_x + KEY_COLS - 1) % KEY_COLS;
    if (pressed & BTN_DPAD_RIGHT) s_key_x = (s_key_x + 1) % KEY_COLS;
    if (pressed & BTN_DPAD_UP)    s_key_y = (s_key_y + KEY_ROWS - 1) % KEY_ROWS;
    if (pressed & BTN_DPAD_DOWN)  s_key_y = (s_key_y + 1) % KEY_ROWS;
    if ((pressed & BTN_A) && n < s_edit_max)
    {
        char c = s_keys[s_key_y][s_key_x];
        /* A capital at the start of each word of a name                    */
        if (c >= 'A' && c <= 'Z' && n && s_edit[n - 1] != ' ') c = (char)(c + 32);
        s_edit[n] = c;
        s_edit[n + 1] = '\0';
    }
    if ((pressed & BTN_Y) && n && n < s_edit_max && s_edit[n - 1] != ' ')
    {
        s_edit[n] = ' ';
        s_edit[n + 1] = '\0';
    }
    if ((pressed & BTN_X) && n) s_edit[n - 1] = '\0';
    if (pressed & BTN_B)
    {
        if (s_edit == s_seed) s_seed[0] = '\0';
        s_ws = s_renaming ? WS_ACTIONS : WS_NEW;
        if (!s_renaming && !s_name[0]) AddInt(AddText(s_name, "World "), s_slot_sel + 1);
    }
    if (pressed & BTN_START)
    {
        while ((n = (int)strlen(s_edit)) > 0 && s_edit[n - 1] == ' ') s_edit[n - 1] = '\0';
        if (s_edit == s_name && !s_name[0]) AddInt(AddText(s_name, "World "), s_slot_sel + 1);
        if (s_renaming) return WORLDS_RENAME;
        s_new_sel = NEW_CREATE;
        s_ws = WS_NEW;
    }
    return WORLDS_NONE;
}

int Menu_WorldsUpdate(WORD pressed)
{
    int up = (pressed & BTN_DPAD_UP) != 0, down = (pressed & BTN_DPAD_DOWN) != 0;
    int go = (pressed & (BTN_A | BTN_START)) != 0;

    switch (s_ws)
    {
    case WS_LIST:
        if (pressed) s_ws_note = NULL;
        s_slot_sel = (s_slot_sel + SLOT_COUNT + down - up) % SLOT_COUNT;
        if (pressed & BTN_B) return WORLDS_BACK;
        if (go)
        {
            if (Slot_Info(s_slot_sel)) return WORLDS_PLAY;
            StartSetup();
        }
        else if ((pressed & BTN_X) && Slot_Info(s_slot_sel)) 
        {
            s_act_sel = 0;
            s_has_backup = Slot_HasBackup(s_slot_sel);      /* not every frame  */
            s_ws = WS_ACTIONS;
        }
        break;
    case WS_ACTIONS:
        s_act_sel = (s_act_sel + ACT_COUNT + down - up) % ACT_COUNT;
        if (pressed & BTN_B) { s_ws = WS_LIST; break; }
        if (!go) break;
        if (s_act_sel == ACT_RENAME)
        {
            strcpy(s_name, Slot_Info(s_slot_sel)->name);
            s_renaming = 1;
            OpenKeys(s_name, SLOT_NAME_MAX);
            break;
        }
        if (s_act_sel == ACT_RESTORE && !s_has_backup) break;
        if (s_act_sel == ACT_RESTORE || s_act_sel == ACT_DELETE)
        {
            s_confirm = s_act_code[s_act_sel];
            s_ws = WS_CONFIRM;
            break;
        }
        return s_act_code[s_act_sel];
    case WS_CONFIRM:
        /* X and not A, so that two quick presses of A delete nothing       */
        if (pressed & BTN_X) return s_confirm;
        if (pressed & BTN_B) s_ws = WS_ACTIONS;
        break;
    case WS_NEW:
        s_new_sel = (s_new_sel + NEW_COUNT + down - up) % NEW_COUNT;
        if (pressed & BTN_B) { s_ws = WS_LIST; break; }
        if (s_new_sel == NEW_MODE && (go || (pressed & (BTN_DPAD_LEFT | BTN_DPAD_RIGHT))))
            s_new_mode = s_new_mode == MODE_SURVIVAL ? MODE_CREATIVE : MODE_SURVIVAL;
        else if (go && s_new_sel == NEW_CREATE) return WORLDS_CREATE;
        else if (go)
        {
            s_renaming = 0;
            OpenKeys(s_new_sel == NEW_NAME ? s_name : s_seed, s_new_sel == NEW_NAME ? SLOT_NAME_MAX : SEED_MAX);
        }
        break;
    case WS_KEYS:
        return UpdateKeys(pressed);
    }
    return WORLDS_NONE;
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
    case SET_MAP:   g_map = (g_map + 3 + dir) % 3; break;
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
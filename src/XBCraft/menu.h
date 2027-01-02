#ifndef _menu_h_
#define _menu_h_

#include <xtl.h>

/* Build version -- shown on title screen */
#define XBCRAFT_VERSION  "v2.0.2.2"

/* Action codes returned by update functions */
#define MENU_ACTION_NONE      0
#define MENU_ACTION_RESUME    1
#define MENU_ACTION_SAVE_QUIT 2
#define MENU_ACTION_WORLDS    3
#define MENU_ACTION_SETTINGS  4
#define MENU_ACTION_QUIT      5
#define MENU_ACTION_HELP      6
#define MENU_ACTION_SAVE      7

/* What the worlds screen asks for */
#define WORLDS_NONE       0
#define WORLDS_BACK       1
#define WORLDS_PLAY       2
#define WORLDS_CREATE     3         /* name, mode, and seed are set        */
#define WORLDS_RENAME     4         /* name is set                         */
#define WORLDS_COPY       5
#define WORLDS_BACKUP     6
#define WORLDS_RESTORE    7
#define WORLDS_DELETE     8

/* Init -- call from SetState, OUTSIDE BeginScene. Loads font + textures. */
void Menu_Init(IDirect3DDevice8* pDev, IDirect3DTexture8* pAtlas);
void Menu_Shutdown(void);

/* Settings persistence */
void Menu_LoadSettings(void);
void Menu_SaveSettings(void);

/* Draw -- call between BeginFrame / EndFrame. No allocation. */
void Menu_MainDraw(float daylight);
void Menu_SettingsDraw(void);
void Menu_HelpDraw(void);
void Menu_PauseDraw(void);
void Menu_WorldsDraw(void);
void Menu_WorldsBusyDraw(float done);    /* 0 to 1, during a copy        */
void Menu_VersionDraw(void);   /* version string, lower-right */

/* Update -- call before BeginFrame */
void Menu_MainUpdate(WORD pressed);
int  Menu_PauseUpdate(WORD pressed);
int  Menu_SettingsUpdate(WORD pressed);  /* returns 1 when done/back */
int  Menu_HelpUpdate(WORD pressed);      /* 1 = back, 2 = recipe guide */
int  Menu_WorldsUpdate(WORD pressed);    /* returns a WORLDS_* code      */
int  Menu_WorldsSlot(void);
const char* Menu_WorldsName(void);
int  Menu_WorldsMode(void);              /* MODE_*                       */
int  Menu_WorldsSeed(void);              /* 0 for a random one           */
/* Back to the list, with a message below it.  The text must stay valid.   */
void Menu_WorldsMessage(const char* text);
int  Menu_MainAction(void);

/* Pause open -- resets selection */
void Menu_PauseOpen(void);
void Menu_SettingsOpen(void);
void Menu_WorldsOpen(void);
int  Menu_SettingsActive(void);

/* Extern toggles defined in main.cpp */
extern int g_show_plants;
extern int g_show_trees;
extern int g_show_clouds;
extern int g_has_128mb;
extern int g_view_distance;

#endif /* _menu_h_ */
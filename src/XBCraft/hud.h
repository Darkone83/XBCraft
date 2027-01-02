#ifndef _hud_h_
#define _hud_h_

/*---------------------------------------------------------------------------
    XbCraft - hud.h
    In-game overlay: held item, crosshair, hotbar, health and hunger, mining
    progress, messages, and the inventory and crafting screen.

    Call the draw functions between Render_BeginFrame and Render_EndFrame.
---------------------------------------------------------------------------*/

#include <xtl.h>
#include "survival.h"
#include "smelt.h"

void Hud_Init(void);            /* outside BeginScene                      */
void Hud_Shutdown(void);

void Hud_DrawCrosshair(void);
/* Coloured brackets around the crosshair that fade out                     */
void Hud_Pulse(DWORD color);
/* swing: 0 at rest, otherwise a running phase in radians                  */
void Hud_DrawHeld(int id, DWORD light, float swing);
/* Mining bar, 0..1.  Red if the block will not drop anything.             */
void Hud_DrawProgress(float f, int harvest);
void Hud_DrawAir(float f);              /* breath left under water, 0 to 1  */
void Hud_DrawHurt(float strength);      /* red flash, 0 to 1           */
void Hud_DrawSurvival(void);            /* hotbar, hearts, food, message   */
void Hud_DrawDeath(void);
/* The next goal, at the top of the screen in survival mode */
#define TIPS_OFF     0
#define TIPS_FADE    1      /* fades after a while, back for each new goal   */
#define TIPS_ALWAYS  2
extern int g_tips;
void Hud_NewWorld(void);    /* show the goal again after loading           */

void Hud_DrawMessage(void);     /* message only, for creative mode         */

/* Performance overlay.  Call Hud_FrameTime once per frame.                */
void Hud_FrameTime(void);
void Hud_DrawInfo(void);

void Hud_Message(const char* text);     /* must stay valid while shown     */
void Hud_Update(float dt);

#define HUD_TAB_ITEMS  0
#define HUD_TAB_CRAFT  1
#define HUD_TAB_GUIDE  2

/* Inventory, crafting, and guide screen.  stations: STATION_* bits in reach.
   Update returns 1 when the player closes it.                             */
void Hud_InvOpen(int tab, int stations);
/* A chest next to the inventory.  Update returns 1 when it is closed.      */
void Hud_ChestOpen(ItemStack* slots);
int  Hud_ChestUpdate(WORD held, WORD pressed);
void Hud_ChestDraw(void);

/* A furnace next to the inventory                                          */
void Hud_FurnaceOpen(Furnace* f);
int  Hud_FurnaceUpdate(WORD held, WORD pressed);
void Hud_FurnaceDraw(void);
/* The workbench: craft, repair, and take apart.  Hud_InvUpdate() and
   Hud_InvDraw() run it.                                                    */
void Hud_BenchOpen(void);

void Hud_GuideOpen(void);       /* guide only, for menus and creative mode */
int  Hud_InvUpdate(WORD held, WORD pressed);
void Hud_InvDraw(void);

/* The mini map in the corner.  rx is the direction of the view.            */
void Hud_DrawMap(float x, float z, float rx, int survival);
/* Direction of home from straight ahead, for the needle of the compass      */
void Hud_Compass(float angle);

#endif /* _hud_h_ */

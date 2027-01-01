#ifndef _survival_h_
#define _survival_h_

/*---------------------------------------------------------------------------
    XbCraft - survival.h
    Survival rules: health, hunger, inventory, mining, drops, and crafting.

    This module holds rules and data only.  It has no D3D or input code.
    hud.cpp draws it, and main.cpp connects it to the player and the world.
---------------------------------------------------------------------------*/

#define INV_HOTBAR      9
#define INV_SLOTS       36          /* slots 0-8 are the hotbar            */
#define STACK_MAX       64
#define HEALTH_MAX      20          /* half hearts                         */
#define HUNGER_MAX      20

typedef struct {
    unsigned char  id;              /* block or ITEM_* id, 0 = empty       */
    unsigned char  count;
    unsigned short wear;            /* uses so far (tools only)            */
} ItemStack;

typedef struct {
    ItemStack slot[INV_SLOTS];
    int       selected;             /* hotbar index                        */
    int       health;
    int       hunger;
    float     spawn_x, spawn_y, spawn_z;
    /* Timers                                                              */
    float     exhaustion;           /* hunger drops one point at 1.0       */
    float     regen_timer;
    float     starve_timer;
    /* Added after the first survival build.  New fields go at the end, so
       that Surv_Load can read shorter files.                              */
    unsigned char seen[16];         /* one bit per id ever obtained        */
} SurvivalState;

extern SurvivalState g_surv;

/* Crafting stations, as bits                                              */
#define STATION_NONE       0
#define STATION_WORKBENCH  1
#define STATION_FURNACE    2

#define RECIPE_INPUTS      3
typedef struct {
    unsigned char out, out_count;
    unsigned char station;          /* STATION_* needed nearby             */
    struct { unsigned char id, count; } in[RECIPE_INPUTS];
} Recipe;

/* Result codes for Surv_Craft                                             */
#define CRAFT_OK        0
#define CRAFT_MISSING   1           /* not enough ingredients              */
#define CRAFT_STATION   2           /* station not nearby                  */
#define CRAFT_FULL      3           /* no room for the result              */

/* --- lifecycle ---------------------------------------------------------- */
void Surv_NewGame(void);
void Surv_Respawn(void);            /* full health and hunger, keeps items */
int  Surv_Save(int seed);           /* D:\survival.dat                     */
int  Surv_Load(int seed);           /* 0 if missing or from another world  */
void Surv_DeleteSave(void);

/* --- items -------------------------------------------------------------- */
const char* Surv_ItemName(int id);
int  Surv_ItemIsTool(int id);
int  Surv_ItemIsSword(int id);
int  Surv_AttackDamage(int id);     /* half hearts per hit                 */
int  Surv_ItemIsBlock(int id);      /* 1 if it can be placed               */
int  Surv_FoodValue(int id);        /* 0 if not edible                     */
int  Surv_ToolLife(int id);         /* uses before a tool breaks           */

/* --- inventory ---------------------------------------------------------- */
int  Surv_HeldId(void);
int  Surv_AddItem(int id, int count);       /* returns what did not fit    */
int  Surv_CountItem(int id);
int  Surv_HasFreeSlot(void);

/* Items of the last Surv_BlockBroken() that did not fit.  Returns 0 when there
   are no more.                                                            */
int  Surv_TakeSpill(int* id, int* count);
void Surv_RemoveItem(int id, int count);
void Surv_UseHeldOne(void);                 /* remove one from the held stack */
void Surv_MoveStack(int from, int to);      /* merge or swap               */
int  Surv_SplitStack(int from);             /* half to an empty slot       */
void Surv_MergeStacks(ItemStack* from, ItemStack* to);  /* merge or swap    */
/* Move a whole stack into any of n slots.  Returns 1 if all of it fit.     */
int  Surv_SendStack(ItemStack* from, ItemStack* to, int n);

/* --- mining ------------------------------------------------------------- */
float Surv_BreakTime(int block, int held);  /* seconds                     */
int   Surv_CanHarvest(int block, int held); /* 1 if the block will drop    */
const char* Surv_NeededTool(int block);     /* "NEEDS A ..." message       */
int   Surv_BlockBroken(int block);  /* adds drops, returns what was lost   */
int   Surv_WearHeld(void);          /* returns 1 if the tool broke         */

/* --- crafting ----------------------------------------------------------- */
int  Surv_RecipeCount(void);
const Recipe* Surv_GetRecipe(int i);

/* The crafting screen shows one group at a time */
#define GROUP_BASICS   0
#define GROUP_TOOLS    1
#define GROUP_BUILD    2
#define GROUP_COLORS   3
#define GROUP_COUNT    4
const char* Surv_GroupName(int group);
int  Surv_RecipeGroup(int i);
int  Surv_CheckRecipe(int i, int stations); /* CRAFT_* without crafting    */
int  Surv_Craft(int i, int stations);       /* CRAFT_*                     */

/* --- guide and goals ---------------------------------------------------- */
typedef struct {
    unsigned char id;
    signed char   recipe;           /* recipe index, or -1 if gathered     */
    const char*   line1;            /* how to gather it, or NULL           */
    const char*   line2;
} GuideEntry;

int  Surv_GuideCount(void);
void Surv_GetGuide(int i, GuideEntry* e);
int  Surv_FindGuide(int id);        /* entry index, or -1                  */

void Surv_NotePlaced(int block);    /* counts towards goals                */
const char* Surv_GoalText(void);    /* next step, or NULL when all done    */

/* --- body --------------------------------------------------------------- */
void Surv_Update(float dt, int moving);
void Surv_Exhaust(float amount);
void Surv_Damage(int half_hearts);
int  Surv_FallDamage(float speed);  /* half hearts for a landing speed     */
int  Surv_Heal(int n);              /* 0 if health is full                 */
int  Surv_Eat(void);                /* returns 1 if the held item was eaten */

#endif /* _survival_h_ */

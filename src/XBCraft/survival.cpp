/*---------------------------------------------------------------------------
    XbCraft - survival.cpp
    Survival rules.  See survival.h.
---------------------------------------------------------------------------*/

#include <xtl.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include "survival.h"
#include "item.h"
#include "stream.h"
#include "grow.h"

SurvivalState g_surv;

/* =========================================================================
   Tuning
========================================================================= */

#define IDLE_EXHAUSTION     (1.0f / 45.0f)  /* hunger points per second    */
#define MOVE_EXHAUSTION     (1.0f / 60.0f)  /* extra while moving          */
#define REGEN_HUNGER        15              /* minimum hunger to heal      */
#define REGEN_SECONDS       4.0f
#define STARVE_SECONDS      4.0f
#define STARVE_FLOOR        1               /* hunger alone does not kill  */
#define SAFE_FALL_BLOCKS    3.0f
#define GRAVITY             25.0f           /* must match DY_GRAVITY       */

/* =========================================================================
   Blocks
========================================================================= */

typedef enum { TOOL_NONE = 0, TOOL_PICK, TOOL_AXE, TOOL_SHOVEL } ToolKind;

typedef struct {
    float         hardness;     /* seconds by hand, when the hand is enough */
    unsigned char kind;         /* tool that speeds it up                  */
    unsigned char tier;         /* tool tier needed for a drop, 0 = hand   */
} BlockRule;

static BlockRule GetRule(int w)
{
    BlockRule r;
    r.hardness = 0.6f; r.kind = TOOL_SHOVEL; r.tier = 0;
    if (is_plant(w))
    {
        r.hardness = 0.05f; r.kind = TOOL_NONE;
        return r;
    }
    if (w >= COLOR_00 && w <= COLOR_31)
    {
        r.hardness = 1.2f; r.kind = TOOL_PICK;
        return r;
    }
    if (is_door(w) || is_gate(w) || w == FENCE)
    {
        r.hardness = 1.2f; r.kind = TOOL_AXE;
        return r;
    }
    switch (w)
    {
    case GRASS: case DIRT: case SAND: case SNOW:
        break;
    case BEDROLL:
        r.hardness = 0.4f; r.kind = TOOL_NONE; break;
    case WOOD:
        r.hardness = 1.6f; r.kind = TOOL_AXE; break;
    case PLANK: case CHEST: case WORKBENCH:
        r.hardness = 1.4f; r.kind = TOOL_AXE; break;
    case LEAVES: case LEAVES_PLACED:
        r.hardness = 0.25f; r.kind = TOOL_NONE; break;
    case GLASS:
        r.hardness = 0.5f; r.kind = TOOL_NONE; break;
    case STONE: case COBBLE: case BRICK: case CEMENT:
    case LIGHT_STONE: case DARK_STONE: case FURNACE:
        r.hardness = 2.4f; r.kind = TOOL_PICK; r.tier = 1; break;
    case COAL_ORE:
        r.hardness = 3.4f; r.kind = TOOL_PICK; r.tier = 1; break;
    case IRON_ORE:
        r.hardness = 3.8f; r.kind = TOOL_PICK; r.tier = 2; break;
    }
    return r;
}

/* =========================================================================
   Items
========================================================================= */

/* Tool ids run ITEM_WOOD_PICK + (tier - 1) * 3 + (kind - 1)               */
static int ToolKindOf(int id)
{
    if (!Surv_ItemIsTool(id)) return TOOL_NONE;
    return TOOL_PICK + (id - ITEM_WOOD_PICK) % 3;
}

static int ToolTierOf(int id)
{
    if (!Surv_ItemIsTool(id)) return 0;
    return 1 + (id - ITEM_WOOD_PICK) / 3;
}

int Surv_ItemIsTool(int id)
{
    return id >= ITEM_WOOD_PICK && id <= ITEM_IRON_SHOVEL;
}

int Surv_ItemIsSword(int id)
{
    return id >= ITEM_WOOD_SWORD && id <= ITEM_IRON_SWORD;
}

int Surv_AttackDamage(int id)
{
    if (Surv_ItemIsSword(id)) return 5 + 2 * (id - ITEM_WOOD_SWORD);
    if (ToolKindOf(id) == TOOL_AXE) return 3 + ToolTierOf(id);
    if (Surv_ItemIsTool(id)) return 3;
    return 2;
}

int Surv_ItemIsBlock(int id)
{
    return item_places(id) != EMPTY;
}

int Surv_FoodValue(int id)
{
    if (id == ITEM_APPLE) return 4;
    if (id == ITEM_BREAD) return 7;
    if (id == ITEM_RAW_MEAT) return 3;
    if (id == ITEM_COOKED_MEAT) return 9;
    return 0;
}

int Surv_ToolLife(int id)
{
    static const int life[3] = { 60, 140, 320 };
    int tier = ToolTierOf(id);
    if (Surv_ItemIsSword(id)) tier = 1 + id - ITEM_WOOD_SWORD;
    if (id == ITEM_BOW) return 200;
    return tier ? life[tier - 1] : 0;
}

const char* Surv_ItemName(int id)
{
    static const char* const block_names[29] = {
        "", "Grass", "Sand", "Stone", "Brick", "Wood", "Cement", "Dirt",
        "Plank", "Snow", "Glass", "Cobble", "Light stone", "Dark stone",
        "Chest", "Leaves", "Cloud", "Tall grass", "Yellow flower",
        "Red flower", "Purple flower", "Sunflower", "White flower",
        "Blue flower", "Coal ore", "Iron ore", "Workbench", "Furnace",
        "Torch"
    };
    static const char* const item_names[ITEM_LIMIT - ITEM_FIRST] = {
        "Stick", "Coal", "Iron ingot", "Apple", "Grain", "Bread",
        "Wood pick", "Wood axe", "Wood shovel",
        "Stone pick", "Stone axe", "Stone shovel",
        "Iron pick", "Iron axe", "Iron shovel",
        "Wood sword", "Stone sword", "Iron sword", "Raw meat", "Cooked meat",
        "Wool", "Feather", "Cloth", "Silk", "Door", "Fence", "Fence gate",
        "Bedroll", "Seeds", "Sapling", "Bucket", "Water bucket", "Bow",
        "Arrow", "Bandage"
    };
    static const char* const color_names[32] = {
        "Yellow", "Lime", "Green", "Teal", "Moss", "Dark brown", "Charcoal",
        "Slate", "Gray", "Taupe", "Violet", "Red", "Coral", "Pink", "Olive",
        "Ochre", "Black", "Navy", "Plum", "Maroon", "Brown", "Orange", "Tan",
        "Peach", "Steel blue", "Blue", "Light blue", "Aqua", "Ice blue",
        "White", "Silver", "Lavender gray"
    };
    if (id >= 0 && id < 29) return block_names[id];
    if (id >= ITEM_FIRST && id < ITEM_LIMIT) return item_names[id - ITEM_FIRST];
    if (id >= COLOR_00 && id <= COLOR_31) return color_names[id - COLOR_00];
    return "";
}

/* =========================================================================
   Inventory
========================================================================= */

static int StackLimit(int id)
{
    return Surv_ToolLife(id) || id == ITEM_WATER_BUCKET ? 1 : STACK_MAX;
}

int Surv_HeldId(void)
{
    return g_surv.slot[g_surv.selected].id;
}

static void SetSeen(int bit)
{
    g_surv.seen[bit >> 3] |= (unsigned char)(1 << (bit & 7));
}

static int IsSeen(int bit)
{
    return (g_surv.seen[bit >> 3] >> (bit & 7)) & 1;
}

int Surv_AddItem(int id, int count)
{
    int limit = StackLimit(id);
    int pass, i, n;

    SetSeen(id);
    /* Any sword meets the goal of having one                              */
    if (Surv_ItemIsSword(id)) SetSeen(ITEM_WOOD_SWORD);

    /* Top up existing stacks first, then use empty slots                  */
    for (pass = 0; pass < 2; pass++)
    {
        for (i = 0; i < INV_SLOTS && count > 0; i++)
        {
            ItemStack* s = &g_surv.slot[i];
            if (pass == 0 && (s->id != id || s->count >= limit)) continue;
            if (pass == 1 && s->id != 0) continue;
            n = limit - s->count;
            if (n > count) n = count;
            if (s->id == 0) s->wear = 0;
            s->id = (unsigned char)id;
            s->count = (unsigned char)(s->count + n);
            count -= n;
        }
    }
    return count;
}

int Surv_HasFreeSlot(void)
{
    int i;
    for (i = 0; i < INV_SLOTS; i++)
        if (!g_surv.slot[i].id) return 1;
    return 0;
}

int Surv_CountItem(int id)
{
    int i, n = 0;
    for (i = 0; i < INV_SLOTS; i++)
        if (g_surv.slot[i].id == id) n += g_surv.slot[i].count;
    return n;
}

static void TakeFromSlot(ItemStack* s, int n)
{
    s->count = (unsigned char)(s->count - n);
    if (s->count == 0) memset(s, 0, sizeof(*s));
}

void Surv_RemoveItem(int id, int count)
{
    int i, n;
    /* Storage before hotbar, so held stacks last longest                  */
    for (i = INV_SLOTS - 1; i >= 0 && count > 0; i--)
    {
        ItemStack* s = &g_surv.slot[i];
        if (s->id != id) continue;
        n = s->count < count ? s->count : count;
        TakeFromSlot(s, n);
        count -= n;
    }
}

void Surv_UseHeldOne(void)
{
    ItemStack* s = &g_surv.slot[g_surv.selected];
    if (s->id) TakeFromSlot(s, 1);
}

void Surv_MergeStacks(ItemStack* a, ItemStack* b)
{
    ItemStack t;
    int       n;

    if (a == b || !a->id) return;
    if (a->id == b->id && StackLimit(a->id) > 1)
    {
        n = STACK_MAX - b->count;
        if (n > a->count) n = a->count;
        b->count = (unsigned char)(b->count + n);
        if (n > 0) { TakeFromSlot(a, n); return; }
    }
    t = *a; *a = *b; *b = t;
}

void Surv_MoveStack(int from, int to)
{
    Surv_MergeStacks(&g_surv.slot[from], &g_surv.slot[to]);
}

int Surv_SendStack(ItemStack* from, ItemStack* to, int n)
{
    int i, k;
    for (i = 0; i < n && from->id; i++)
        if (to[i].id == from->id && StackLimit(from->id) > 1 &&
            to[i].count < STACK_MAX)
        {
            k = STACK_MAX - to[i].count;
            if (k > from->count) k = from->count;
            to[i].count = (unsigned char)(to[i].count + k);
            TakeFromSlot(from, k);
        }
    for (i = 0; i < n && from->id; i++)
        if (!to[i].id)
        {
            to[i] = *from;
            memset(from, 0, sizeof(*from));
        }
    return from->id == 0;
}

int Surv_SplitStack(int from)
{
    ItemStack* s = &g_surv.slot[from];
    int i, n = s->count / 2;
    if (n < 1) return 0;
    for (i = 0; i < INV_SLOTS; i++)
    {
        if (g_surv.slot[i].id) continue;
        g_surv.slot[i] = *s;
        g_surv.slot[i].count = (unsigned char)n;
        TakeFromSlot(s, n);
        return 1;
    }
    return 0;
}

/* =========================================================================
   Mining
========================================================================= */

float Surv_BreakTime(int block, int held)
{
    BlockRule r = GetRule(block);
    int   tier = ToolTierOf(held);
    int   match = r.kind != TOOL_NONE && ToolKindOf(held) == r.kind;
    float t = r.hardness;

    if (match) t /= 1.0f + 1.5f * (float)tier;  /* 2.5x, 4x, 5.5x          */
    if (r.tier > 0 && (!match || tier < r.tier)) t *= 2.5f;
    return t;
}

int Surv_CanHarvest(int block, int held)
{
    BlockRule r = GetRule(block);
    return r.tier == 0 ||
        (ToolKindOf(held) == r.kind && ToolTierOf(held) >= r.tier);
}

const char* Surv_NeededTool(int block)
{
    return GetRule(block).tier >= 2 ? "Needs a stone pick" : "Needs a wood pick";
}

#define SPILL_MAX 4
static ItemStack s_spill[SPILL_MAX];
static int       s_spills = 0;

/* Add to the inventory, and remember what did not fit */
static int Gain(int id, int count)
{
    int left = Surv_AddItem(id, count);
    if (left && s_spills < SPILL_MAX)
    {
        s_spill[s_spills].id = (unsigned char)id;
        s_spill[s_spills].count = (unsigned char)left;
        s_spills++;
    }
    return left;
}

int Surv_TakeSpill(int* id, int* count)
{
    if (!s_spills) return 0;
    s_spills--;
    *id = s_spill[s_spills].id;
    *count = s_spill[s_spills].count;
    return 1;
}

int Surv_BlockBroken(int block)
{
    int out = block, n = 1;

    s_spills = 0;
    if (!Surv_CanHarvest(block, Surv_HeldId()))
        return 0;                           /* broken, but nothing drops   */

    if (is_door(block)) return Gain(ITEM_DOOR, 1);
    if (is_gate(block)) return Gain(ITEM_GATE, 1);
    switch (block)
    {
    case GRASS:      out = DIRT; break;
    case STONE:      out = COBBLE; break;
    case COAL_ORE:   out = ITEM_COAL; break;
    case GLASS:      return 0;
    case FENCE:      out = ITEM_FENCE; break;
    case BEDROLL:    out = ITEM_BEDROLL; break;
    case SAPLING:    out = ITEM_SAPLING; break;
    case LEAVES_PLACED: out = LEAVES; break;
    case CROP: case CROP + 1: case CROP + 2:
        out = ITEM_SEEDS;
        break;
    case CROP_RIPE:
        /* Always enough seeds to plant again                              */
        return Gain(ITEM_GRAIN, 1 + rand() % 3) +
            Gain(ITEM_SEEDS, 1 + rand() % 2);
    case TALL_GRASS:
        n = rand() % 20;
        if (n < 6) out = ITEM_SEEDS;
        else if (n < 8) out = ITEM_GRAIN;
        else if (n >= 12) return 0;
        n = 1;
        break;
    case LEAVES:
        if (rand() % LEAF_SAPLING == 0) out = ITEM_SAPLING;
        else if (rand() % LEAF_APPLE == 0) out = ITEM_APPLE;
        else if (rand() % LEAF_STICK == 0) out = ITEM_STICK;
        else if (rand() % 3) return 0;
        break;
    }
    return Gain(out, n);
}

int Surv_WearHeld(void)
{
    ItemStack* s = &g_surv.slot[g_surv.selected];
    if (!Surv_ToolLife(s->id)) return 0;
    s->wear++;
    if ((int)s->wear < Surv_ToolLife(s->id)) return 0;
    memset(s, 0, sizeof(*s));
    return 1;
}

/* =========================================================================
   Crafting
========================================================================= */

#define WB STATION_WORKBENCH
#define FU STATION_FURNACE

static const Recipe s_recipes[] =
{
    { PLANK, 4, 0,              {{WOOD, 1}} },
    { ITEM_STICK, 4, 0,         {{PLANK, 2}} },
    { WORKBENCH, 1, 0,          {{PLANK, 4}} },
    { ITEM_BREAD, 1, 0,         {{ITEM_GRAIN, 3}} },
    { ITEM_WOOD_PICK, 1, WB,    {{PLANK, 3}, {ITEM_STICK, 2}} },
    { ITEM_WOOD_AXE, 1, WB,     {{PLANK, 3}, {ITEM_STICK, 2}} },
    { ITEM_WOOD_SHOVEL, 1, WB,  {{PLANK, 1}, {ITEM_STICK, 2}} },
    { ITEM_DOOR, 1, WB,         {{PLANK, 4}} },
    { ITEM_FENCE, 4, WB,        {{PLANK, 2}, {ITEM_STICK, 2}} },
    { ITEM_GATE, 1, WB,         {{PLANK, 2}, {ITEM_STICK, 4}} },
    { CHEST, 1, WB,             {{PLANK, 6}} },
    { ITEM_WOOD_SWORD, 1, WB,   {{PLANK, 2}, {ITEM_STICK, 1}} },
    { ITEM_STONE_PICK, 1, WB,   {{COBBLE, 3}, {ITEM_STICK, 2}} },
    { ITEM_STONE_AXE, 1, WB,    {{COBBLE, 3}, {ITEM_STICK, 2}} },
    { ITEM_STONE_SHOVEL, 1, WB, {{COBBLE, 1}, {ITEM_STICK, 2}} },
    { ITEM_STONE_SWORD, 1, WB,  {{COBBLE, 2}, {ITEM_STICK, 1}} },
    { TORCH, 4, 0,              {{ITEM_COAL, 1}, {ITEM_STICK, 1}} },
    { FURNACE, 1, WB,           {{COBBLE, 8}} },
    { ITEM_COOKED_MEAT, 2, FU,  {{ITEM_RAW_MEAT, 2}, {PLANK, 1}} },
    { ITEM_IRON_INGOT, 1, FU,   {{IRON_ORE, 1}, {ITEM_COAL, 1}} },
    { ITEM_IRON_PICK, 1, WB,    {{ITEM_IRON_INGOT, 3}, {ITEM_STICK, 2}} },
    { ITEM_IRON_AXE, 1, WB,     {{ITEM_IRON_INGOT, 3}, {ITEM_STICK, 2}} },
    { ITEM_IRON_SHOVEL, 1, WB,  {{ITEM_IRON_INGOT, 1}, {ITEM_STICK, 2}} },
    { ITEM_IRON_SWORD, 1, WB,   {{ITEM_IRON_INGOT, 2}, {ITEM_STICK, 1}} },
    { GLASS, 4, FU,             {{SAND, 4}, {ITEM_COAL, 1}} },
    { STONE, 4, FU,             {{COBBLE, 4}, {ITEM_COAL, 1}} },
    { BRICK, 4, FU,             {{DIRT, 4}, {ITEM_COAL, 1}} },
    { CEMENT, 4, WB,            {{SAND, 2}, {COBBLE, 2}} },
    { LIGHT_STONE, 4, WB,       {{STONE, 2}, {SAND, 2}} },
    { DARK_STONE, 4, WB,        {{STONE, 4}, {ITEM_COAL, 1}} },
    { ITEM_BEDROLL, 1, WB,      {{ITEM_WOOL, 3}, {PLANK, 2}} },
    { ITEM_BUCKET, 1, WB,       {{ITEM_IRON_INGOT, 3}} },
    { ITEM_BOW, 1, WB,          {{ITEM_SILK, 3}, {ITEM_STICK, 3}} },
    { ITEM_ARROW, 4, WB,        {{ITEM_FEATHER, 1}, {ITEM_STICK, 1}, {COBBLE, 1}} },
    { ITEM_BANDAGE, 2, 0,       {{ITEM_CLOTH, 2}} },
    { GRASS, 1, 0,              {{DIRT, 1}, {ITEM_SEEDS, 1}} },
    { LEAVES, 4, 0,             {{ITEM_SAPLING, 1}} },
    /* Colors come last.  The guide does not list them one by one.          */
#define DYE1(out, a)     { COLOR_00 + (out), 4, WB, {{ITEM_WOOL, 1}, {a, 1}} }
#define DYE2(out, a, b)  { COLOR_00 + (out), 4, WB, {{ITEM_WOOL, 1}, {a, 1}, {b, 1}} }
    DYE1(0, YELLOW_FLOWER),
    DYE2(1, YELLOW_FLOWER, LEAVES),
    DYE1(2, LEAVES),
    DYE2(3, LEAVES, BLUE_FLOWER),
    DYE2(4, LEAVES, ITEM_COAL),
    DYE2(5, DIRT, ITEM_COAL),
    DYE2(6, ITEM_COAL, PURPLE_FLOWER),
    DYE2(7, ITEM_COAL, COBBLE),
    DYE1(8, COBBLE),
    DYE2(9, COBBLE, DIRT),
    DYE1(10, PURPLE_FLOWER),
    DYE1(11, RED_FLOWER),
    DYE2(12, RED_FLOWER, WHITE_FLOWER),
    DYE2(13, PURPLE_FLOWER, WHITE_FLOWER),
    DYE2(14, YELLOW_FLOWER, ITEM_COAL),
    DYE2(15, YELLOW_FLOWER, DIRT),
    DYE1(16, ITEM_COAL),
    DYE2(17, BLUE_FLOWER, ITEM_COAL),
    DYE2(18, PURPLE_FLOWER, RED_FLOWER),
    DYE2(19, RED_FLOWER, ITEM_COAL),
    DYE1(20, DIRT),
    DYE1(21, SUN_FLOWER),
    DYE2(22, SUN_FLOWER, DIRT),
    DYE2(23, SUN_FLOWER, WHITE_FLOWER),
    DYE2(24, BLUE_FLOWER, COBBLE),
    DYE1(25, BLUE_FLOWER),
    DYE2(26, BLUE_FLOWER, WHITE_FLOWER),
    DYE2(27, BLUE_FLOWER, YELLOW_FLOWER),
    DYE2(28, WHITE_FLOWER, GLASS),
    DYE1(29, WHITE_FLOWER),
    DYE2(30, WHITE_FLOWER, COBBLE),
    DYE2(31, PURPLE_FLOWER, COBBLE)
};

#undef WB
#undef FU

int Surv_RecipeCount(void)
{
    return (int)(sizeof(s_recipes) / sizeof(s_recipes[0]));
}

const char* Surv_GroupName(int group)
{
    static const char* const names[GROUP_COUNT] = {
        "Basics", "Tools and weapons", "Building", "Colored blocks"
    };
    return names[group];
}

int Surv_RecipeGroup(int i)
{
    int id = s_recipes[i].out;
    if (id >= COLOR_00 && id <= COLOR_31) return GROUP_COLORS;
    if (Surv_ToolLife(id) || id == ITEM_ARROW || id == ITEM_BUCKET) return GROUP_TOOLS;
    switch (id)
    {
    case PLANK: case ITEM_STICK: case WORKBENCH: case FURNACE: case TORCH:
    case ITEM_BREAD: case ITEM_COOKED_MEAT: case ITEM_IRON_INGOT:
    case ITEM_BANDAGE: case ITEM_BEDROLL: case CHEST:
        return GROUP_BASICS;
    }
    return GROUP_BUILD;
}

const Recipe* Surv_GetRecipe(int i)
{
    return &s_recipes[i];
}

int Surv_CheckRecipe(int i, int stations)
{
    const Recipe* r = &s_recipes[i];
    int k;
    for (k = 0; k < RECIPE_INPUTS && r->in[k].id; k++)
        if (Surv_CountItem(r->in[k].id) < r->in[k].count) return CRAFT_MISSING;
    if ((r->station & stations) != r->station) return CRAFT_STATION;
    return CRAFT_OK;
}

int Surv_Craft(int i, int stations)
{
    const Recipe* r = &s_recipes[i];
    ItemStack     before[INV_SLOTS];
    int           k, result = Surv_CheckRecipe(i, stations);

    if (result != CRAFT_OK) return result;
    memcpy(before, g_surv.slot, sizeof(before));
    for (k = 0; k < RECIPE_INPUTS && r->in[k].id; k++)
        Surv_RemoveItem(r->in[k].id, r->in[k].count);
    if (Surv_AddItem(r->out, r->out_count) > 0)
    {
        memcpy(g_surv.slot, before, sizeof(before));
        return CRAFT_FULL;
    }
    return CRAFT_OK;
}

/* =========================================================================
   Guide: how to get everything, in the order that a new player needs it
========================================================================= */

typedef struct { unsigned char id; const char* line1; const char* line2; } Gather;

/* Lines are at most 27 characters, to fit the panel */
static const Gather s_gather[] =
{
    { WOOD,           "Mine tree trunks",       "By hand, faster with axe" },
    { DIRT,           "Mine grass or dirt",     "By hand or shovel" },
    { SAND,           "Mine sand, low ground",  "By hand or shovel" },
    { COBBLE,         "Mine stone",             "Needs a wood pick" },
    { ITEM_COAL,      "Mine coal ore in stone", "Needs a wood pick" },
    { IRON_ORE,       "Mine iron ore, deep",    "Needs a stone pick" },
    { ITEM_APPLE,     "Break leaves",           "Drops about 1 in 20" },
    { ITEM_SAPLING,   "Break leaves, or cut",   "down a tree. Plant it!" },
    { ITEM_SEEDS,     "Break tall grass.",      "Plant them on dirt" },
    { ITEM_GRAIN,     "Grow seeds, faster",     "within 4 blocks of water" },
    { LEAVES,         "Break leaves",           "or craft from saplings" },
    { ITEM_RAW_MEAT,  "Hunt pigs, sheep,",    "or chickens" },
    { ITEM_WOOL,      "Hunt sheep",             "1 to 3 each" },
    { ITEM_FEATHER,   "Hunt chickens",          "Up to 2 each" },
    { ITEM_CLOTH,     "Fight ghouls",           "They come out at night" },
    { ITEM_SILK,      "Fight crawlers",         "They like the dark" },
    { ITEM_WATER_BUCKET, "Press RT on a lake",  "with an empty bucket" },
    { SNOW,           "Mine snow",              "In cold regions" },
    { YELLOW_FLOWER,  "Pick it in the grass",   "Dyes colored blocks" },
    { RED_FLOWER,     "Pick it in the grass",   "Dyes colored blocks" },
    { PURPLE_FLOWER,  "Pick it in the grass",   "Dyes colored blocks" },
    { SUN_FLOWER,     "Pick it in the grass",   "Dyes colored blocks" },
    { WHITE_FLOWER,   "Pick it in the grass",   "Dyes colored blocks" },
    { BLUE_FLOWER,    "Pick it in the grass",   "Dyes colored blocks" },
    { TALL_GRASS,     "Break tall grass",       "For decoration" }
};
#define GATHER_COUNT ((int)(sizeof(s_gather) / sizeof(s_gather[0])))

#define COLOR_RECIPES  32           /* at the end of the recipe list       */

int Surv_GuideCount(void)
{
    return GATHER_COUNT + Surv_RecipeCount() - COLOR_RECIPES;
}

void Surv_GetGuide(int i, GuideEntry* e)
{
    if (i < GATHER_COUNT)
    {
        e->id = s_gather[i].id;
        e->recipe = -1;
        e->line1 = s_gather[i].line1;
        e->line2 = s_gather[i].line2;
    }
    else
    {
        e->id = s_recipes[i - GATHER_COUNT].out;
        e->recipe = (signed char)(i - GATHER_COUNT);
        e->line1 = NULL;
        e->line2 = NULL;
    }
}

int Surv_FindGuide(int id)
{
    GuideEntry e;
    int i;
    for (i = 0; i < Surv_GuideCount(); i++)
    {
        Surv_GetGuide(i, &e);
        if (e.id == id) return i;
    }
    return -1;
}

/* =========================================================================
   Goals: a short path from empty hands to an iron pick
========================================================================= */

/* Bits above the item ids */
#define SEEN_PLACED_WORKBENCH  120
#define SEEN_PLACED_FURNACE    121
#define SEEN_PLANTED           122

typedef struct { unsigned char seen; const char* text; } Goal;

static const Goal s_goals[] =
{
    { WOOD,             "Hold LT on a tree trunk to get wood" },
    { PLANK,            "Press X, then RT, and craft planks" },
    { ITEM_STICK,       "Craft sticks from planks" },
    { WORKBENCH,        "Craft a workbench from 4 planks" },
    { SEEN_PLACED_WORKBENCH, "Select the workbench and press RT to place it" },
    { ITEM_WOOD_PICK,   "Press RT on the workbench and craft a wood pick" },
    { ITEM_WOOD_SWORD,  "Craft a sword before night falls" },
    { COBBLE,           "Dig down and mine stone with the pick" },
    { ITEM_STONE_PICK,  "Craft a stone pick at the workbench" },
    { ITEM_COAL,        "Find coal ore in the stone" },
    { TORCH,            "Craft torches from coal and a stick" },
    { FURNACE,          "Craft a furnace from 8 cobble" },
    { SEEN_PLACED_FURNACE, "Place the furnace" },
    { IRON_ORE,         "Dig deeper for iron ore" },
    { ITEM_IRON_INGOT,  "Smelt iron ore and coal at the furnace" },
    { ITEM_IRON_PICK,   "Craft an iron pick from 3 ingots" },
    { ITEM_COOKED_MEAT, "Hunt for meat and cook it at the furnace" },
    { ITEM_SEEDS,       "Break tall grass to find seeds" },
    { SEEN_PLANTED,     "Plant seeds on dirt or grass, near water if you can" },
    { ITEM_BEDROLL,     "Craft a bedroll from wool to sleep through the night" }
};

const char* Surv_GoalText(void)
{
    int i;
    for (i = 0; i < (int)(sizeof(s_goals) / sizeof(s_goals[0])); i++)
        if (!IsSeen(s_goals[i].seen)) return s_goals[i].text;
    return NULL;
}

void Surv_NotePlaced(int block)
{
    if (block == WORKBENCH) SetSeen(SEEN_PLACED_WORKBENCH);
    if (block == FURNACE)   SetSeen(SEEN_PLACED_FURNACE);
    if (block == ITEM_SEEDS) SetSeen(SEEN_PLANTED);
}

/* A save from before goals existed: credit everything up to the furthest
   item that the player carries.                                           */
static void SeedSeen(void)
{
    int i, last = -1;
    for (i = 0; i < INV_SLOTS; i++)
        if (g_surv.slot[i].id) SetSeen(g_surv.slot[i].id);
    for (i = 0; i < (int)(sizeof(s_goals) / sizeof(s_goals[0])); i++)
        if (IsSeen(s_goals[i].seen)) last = i;
    for (i = 0; i < last; i++) SetSeen(s_goals[i].seen);
}

/* =========================================================================
   Body
========================================================================= */

void Surv_Exhaust(float amount)
{
    g_surv.exhaustion += amount;
    while (g_surv.exhaustion >= 1.0f)
    {
        g_surv.exhaustion -= 1.0f;
        if (g_surv.hunger > 0) g_surv.hunger--;
    }
}

void Surv_Damage(int n)
{
    g_surv.health -= n;
    if (g_surv.health < 0) g_surv.health = 0;
    g_surv.regen_timer = 0.0f;
}

void Surv_Update(float dt, int moving)
{
    if (g_surv.health <= 0) return;
    Surv_Exhaust(dt * (IDLE_EXHAUSTION + (moving ? MOVE_EXHAUSTION : 0.0f)));

    if (g_surv.hunger >= REGEN_HUNGER && g_surv.health < HEALTH_MAX)
    {
        g_surv.regen_timer += dt;
        if (g_surv.regen_timer >= REGEN_SECONDS)
        {
            g_surv.regen_timer = 0.0f;
            g_surv.health++;
            Surv_Exhaust(0.25f);
        }
    }

    if (g_surv.hunger == 0)
    {
        g_surv.starve_timer += dt;
        if (g_surv.starve_timer >= STARVE_SECONDS)
        {
            g_surv.starve_timer = 0.0f;
            if (g_surv.health > STARVE_FLOOR) Surv_Damage(1);
        }
    }
    else
    {
        g_surv.starve_timer = 0.0f;
    }
}

int Surv_FallDamage(float speed)
{
    float over;
    if (speed <= 0.0f) return 0;
    over = speed * speed / (2.0f * GRAVITY) - SAFE_FALL_BLOCKS;
    return over >= 0.5f ? (int)(over + 0.5f) : 0;
}

int Surv_Heal(int n)
{
    if (g_surv.health >= HEALTH_MAX) return 0;
    g_surv.health += n;
    if (g_surv.health > HEALTH_MAX) g_surv.health = HEALTH_MAX;
    return 1;
}

int Surv_Eat(void)
{
    int food = Surv_FoodValue(Surv_HeldId());
    if (!food || g_surv.hunger >= HUNGER_MAX) return 0;
    g_surv.hunger += food;
    if (g_surv.hunger > HUNGER_MAX) g_surv.hunger = HUNGER_MAX;
    Surv_UseHeldOne();
    return 1;
}

/* =========================================================================
   Lifecycle and saves
========================================================================= */

void Surv_NewGame(void)
{
    memset(&g_surv, 0, sizeof(g_surv));
    g_surv.health = HEALTH_MAX;
    g_surv.hunger = HUNGER_MAX;
}

void Surv_Respawn(void)
{
    g_surv.health = HEALTH_MAX;
    g_surv.hunger = HUNGER_MAX;
    g_surv.exhaustion = 0.0f;
    g_surv.regen_timer = 0.0f;
    g_surv.starve_timer = 0.0f;
}

#define SURV_PATH     "D:\\survival.dat"
#define SURV_VERSION  1

typedef struct {
    char          magic[4];
    int           version;
    int           seed;
    int           size;         /* sizeof(SurvivalState), guards layout    */
    SurvivalState state;
} SurvivalFile;

#define SURV_HEADER     ((DWORD)offsetof(SurvivalFile, state))
#define SURV_MIN_STATE  ((DWORD)offsetof(SurvivalState, seen))

int Surv_Save(int seed)
{
    SurvivalFile f;

    memset(&f, 0, sizeof(f));
    f.magic[0] = 'C'; f.magic[1] = 'X'; f.magic[2] = 'B'; f.magic[3] = 'V';
    f.version = SURV_VERSION;
    f.seed = seed;
    f.size = (int)sizeof(SurvivalState);
    f.state = g_surv;

    Stream_SaveFile(SURV_PATH, &f, (int)sizeof(f));
    return 1;
}

int Surv_Load(int seed)
{
    SurvivalFile f;
    HANDLE hf;
    DWORD  n = 0;
    int    i;

    Stream_DrainWrites();
    hf = CreateFileA(SURV_PATH, GENERIC_READ, FILE_SHARE_READ, NULL,
        OPEN_EXISTING, 0, NULL);
    if (hf == INVALID_HANDLE_VALUE) return 0;
    memset(&f, 0, sizeof(f));
    if (!ReadFile(hf, &f, sizeof(f), &n, NULL)) n = 0;
    CloseHandle(hf);

    if (n < SURV_HEADER + SURV_MIN_STATE || f.magic[0] != 'C' || f.magic[1] != 'X' ||
        f.magic[2] != 'B' || f.magic[3] != 'V' ||
        f.version != SURV_VERSION || f.seed != seed ||
        f.size < (int)SURV_MIN_STATE || f.size > (int)sizeof(SurvivalState) ||
        n != SURV_HEADER + (DWORD)f.size)
        return 0;

    g_surv = f.state;
    if (f.size == (int)SURV_MIN_STATE) SeedSeen();
    if (g_surv.selected < 0 || g_surv.selected >= INV_HOTBAR) g_surv.selected = 0;
    if (g_surv.health > HEALTH_MAX) g_surv.health = HEALTH_MAX;
    if (g_surv.hunger < 0 || g_surv.hunger > HUNGER_MAX) g_surv.hunger = HUNGER_MAX;
    for (i = 0; i < INV_SLOTS; i++)
        if (g_surv.slot[i].id >= ITEM_LIMIT || g_surv.slot[i].count == 0)
            memset(&g_surv.slot[i], 0, sizeof(ItemStack));
    if (g_surv.health <= 0) Surv_Respawn();
    return 1;
}

void Surv_DeleteSave(void)
{
    Stream_DrainWrites();
    DeleteFileA(SURV_PATH);
}

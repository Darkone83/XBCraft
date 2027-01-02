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
#include "slot.h"
#include "grow.h"

SurvivalState g_surv;

/* =========================================================================
   Tuning
========================================================================= */

#define IDLE_EXHAUSTION     (1.0f / 90.0f)  /* hunger points per second    */
#define MOVE_EXHAUSTION     (1.0f / 120.0f) /* extra while moving          */
#define REGEN_HUNGER        15              /* minimum hunger to heal      */
#define REGEN_SECONDS       4.0f
/* An empty bar stops healing at once.  Only after a while does it hurt, and
   slowly, so that a player who lost track of time is not punished for it.   */
#define STARVE_GRACE        120.0f
#define STARVE_SECONDS      10.0f
#define STARVE_FLOOR        6               /* hunger alone does not kill  */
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
    w = block_kind(w);
    if (w == STATUE) { r.hardness = 14.0f; r.kind = TOOL_PICK; r.tier = 3; return r; }
    if (w == SANDSTONE || w == CARVED_SANDSTONE || w == SLATE) w = COBBLE;
    if (w == CLAY || w == MUD) w = DIRT;
    if (w == CACTUS) w = BEDROLL;
    if (is_lily(w)) w = LEAVES;
    if (is_slab(w) || is_stairs(w)) w = material_block(block_material(w));
    if (w == SEALED_DOOR || w == WOKEN_DOOR)
    {
        r.hardness = 20.0f; r.kind = TOOL_PICK; r.tier = 3;
        return r;
    }
    if (w == BRONZE_PLATE || w == BRONZE_LATTICE || w == IRON_PLATE || w == IRON_GRATE ||
        (w >= STONE_FACE && w < WOKEN_FACE + 4)) w = IRON_ORE;
    if (w >= PINE_PLANK && w <= TIMBER_FRAME) w = PLANK;
    if (w == CRYSTAL) w = GLASS;
    if (w == REED_MAT || (w >= COBWEB && w < COBWEB + 4)) w = BEDROLL;
    if (w >= PLASTER && w <= INLAID_FLOOR) w = COBBLE;
    if (is_log(w)) w = WOOD;
    if (is_leaves(w)) w = LEAVES;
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
    if ((w >= TABLE && w < RUG) || w == BOOKSHELF || w == PANEL) w = PLANK;
    if ((w >= RUG && w < RUG + 4) || is_campfire(w) ||
        w == HAY || w == THATCH) w = BEDROLL;
    switch (w)
    {
    case GRASS: case DIRT: case SAND: case SNOW: case COMPOST:
        break;
    case LANTERN: case LANTERN_HANGING:
        r.hardness = 0.3f; r.kind = TOOL_NONE; break;
    case LUMINITE_ORE:
        r.hardness = 4.6f; r.kind = TOOL_PICK; r.tier = 3; break;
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
    case LUMINITE_BRICK: case MOSSY_STONE: case MOSSY_COBBLE:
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

int Surv_StoneDamage(int id)
{
    if (ToolKindOf(id) == TOOL_PICK) return 3 + 2 * ToolTierOf(id);
    return (Surv_AttackDamage(id) + 1) / 2;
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
    if (id == ITEM_BERRIES) return 2;
    if (id == ITEM_STEW) return 10;
    if (id == ITEM_EGG || id == ITEM_POTATO) return 2;
    if (id == ITEM_CARROT) return 3;
    if (id == ITEM_BAKED_POTATO || id == ITEM_MILK) return 6;
    if (id == ITEM_VEG_STEW) return 13;
    return 0;
}

int Surv_ToolLife(int id)
{
    static const int life[3] = { 60, 140, 320 };
    int tier = ToolTierOf(id);
    if (Surv_ItemIsSword(id)) tier = 1 + id - ITEM_WOOD_SWORD;
    if (id == ITEM_BOW) return 200;
    if (id == ITEM_HAMMER) return 150;
    if (id == ITEM_SHEARS) return 90;
    if (id >= ITEM_HELMET && id <= ITEM_BOOTS)
    {
        static const short armor[ARMOR_SLOTS] = { 170, 240, 220, 190 };
        return armor[id - ITEM_HELMET];
    }
    return tier ? life[tier - 1] : 0;
}

const char* Surv_ItemName(int id)
{
    static const char* const block_names[32] = {
        "", "Grass", "Sand", "Stone", "Brick", "Wood", "Cement", "Dirt",
        "Plank", "Snow", "Glass", "Cobble", "Light stone", "Dark stone",
        "Chest", "Leaves", "Cloud", "Tall grass", "Yellow flower",
        "Red flower", "Purple flower", "Sunflower", "White flower",
        "Blue flower", "Coal ore", "Iron ore", "Workbench", "Furnace",
        "Torch", "Luminite ore", "Luminite brick", "Lantern"
    };
    static const char* const item_names[ITEM_LIMIT - ITEM_FIRST] = {
        "Stick", "Coal", "Iron ingot", "Apple", "Grain", "Bread",
        "Wood pick", "Wood axe", "Wood shovel",
        "Stone pick", "Stone axe", "Stone shovel",
        "Iron pick", "Iron axe", "Iron shovel",
        "Wood sword", "Stone sword", "Iron sword", "Raw meat", "Cooked meat",
        "Wool", "Feather", "Cloth", "Silk", "Door", "Fence", "Fence gate",
        "Bedroll", "Seeds", "Sapling", "Bucket", "Water bucket", "Bow",
        "Arrow", "Bandage", "Raw luminite", "Luminite", "Sounding hammer",
        "Knocker bone", "Pine log", "Birch log", "Mossy stone", "Mossy cobble",
        "Pine sapling", "Birch sapling", "Berries", "Mushroom", "Glowcap",
        "Reeds", "Moss", "Moss poultice", "Mushroom stew", "Fern",
        "Charcoal"
    };
    static const char* const color_names[32] = {
        "Yellow", "Lime", "Green", "Teal", "Moss", "Dark brown", "Charcoal",
        "Slate", "Gray", "Taupe", "Violet", "Red", "Coral", "Pink", "Olive",
        "Ochre", "Black", "Navy", "Plum", "Maroon", "Brown", "Orange", "Tan",
        "Peach", "Steel blue", "Blue", "Light blue", "Aqua", "Ice blue",
        "White", "Silver", "Lavender gray"
    };
    static const char* const slab_names[MATERIALS] = {
        "Wood slab", "Cobble slab", "Stone slab", "Brick slab", "Thatch slab"
    };
    static const char* const stairs_names[MATERIALS] = {
        "Wood stairs", "Cobble stairs", "Stone stairs", "Brick stairs", "Thatch stairs"
    };
    static const char* const rug_names[4] = {
        "Red rug", "Blue rug", "Green rug", "White rug"
    };
    static const char* const wide_names[ITEM_TOP - ITEM_WIDE] = {
        "Iron helmet", "Iron chestplate", "Iron leggings", "Iron boots",
        "Compass", "Journal page", "Feather charm", "Ember stone", "Deep bell"
    };
    static const char* const more_names[COBWEB + 1 - BLOCK_WIDE] = {
        "Pine planks", "Birch planks", "Bog oak planks", "Timber frame",
        "Plaster", "Clay roof tiles", "Slate roof tiles", "Mud brick",
        "Slate brick", "Sandstone brick", "Polished stone", "Cobble path",
        "Reed mat", "Iron plate", "Iron grate", "Checkered floor",
        "Black brick", "Cracked black brick", "Mossy black brick",
        "Black stone", "Black pillar", "Carved black stone", "Glowing runes",
        "Bronze plate", "Bronze lattice", "Sealed door", "Awakened door",
        "Crystal", "Inlaid floor", "", "", "",
        "Stone face", "", "", "", "Awakened face", "", "", "",
        "Tulips", "Daisies", "Tall sunflower", "Frond", "Clover", "Thistle",
        "Bluebells", "Bamboo", "Flowerpot", "Potted sprout", "Potted flower",
        "Vase", "Candles", "Bones", "Chain", "Cobweb"
    };
    static const char* const more_slabs[MATERIAL_COUNT - MATERIALS] = {
        "Pine slab", "Birch slab", "Bog oak slab", "Clay tile slab",
        "Slate tile slab", "Mud brick slab", "Slate brick slab",
        "Sandstone brick slab", "Polished slab", "Black brick slab"
    };
    static const char* const more_stairs[MATERIAL_COUNT - MATERIALS] = {
        "Pine stairs", "Birch stairs", "Bog oak stairs", "Clay tile stairs",
        "Slate tile stairs", "Mud brick stairs", "Slate brick stairs",
        "Sandstone brick stairs", "Polished stairs", "Black brick stairs"
    };
    if (id >= BLOCK_WIDE)
    {
        id = item_base(id);
        if (is_slab(id)) return more_slabs[id - SLAB_WIDE];
        if (is_stairs(id)) return more_stairs[(id - STAIRS_WIDE) / 4];
        return id <= COBWEB ? more_names[id - BLOCK_WIDE] : "";
    }
    if (id >= ITEM_WIDE) return id < ITEM_TOP ? wide_names[id - ITEM_WIDE] : "";
    if (id >= HOME_FIRST)
    {
        id = item_base(id);
        if (is_slab(id)) return slab_names[id - SLAB];
        if (is_stairs(id)) return stairs_names[(id - STAIRS) / 4];
        if (id >= RUG && id < RUG + 4) return rug_names[id - RUG];
        switch (id)
        {
        case TABLE:     return "Table";
        case CHAIR:     return "Chair";
        case SHUTTER:   return "Shutters";
        case BOOKSHELF: return "Bookshelf";
        case PANEL:     return "Carved panel";
        case HAY:       return "Hay bale";
        case THATCH:    return "Thatch";
        case CAMPFIRE:  return "Campfire";
        case COMPOST:   return "Compost";
        case SANDSTONE:        return "Sandstone";
        case CARVED_SANDSTONE: return "Carved sandstone";
        case CLAY:      return "Clay";
        case CACTUS:    return "Cactus";
        case MUD:       return "Mud";
        case SLATE:     return "Slate";
        case DEAD_BUSH: return "Dead bush";
        case HEATHER:   return "Heather";
        case CATTAIL:   return "Cattail";
        case DRY_GRASS: return "Dry grass";
        case LILY:      return "Lily pad";
        case VINES:     return "Vines";
        case MARSH_MUSHROOM: return "Marsh mushroom";
        case ITEM_SHEARS: return "Shears";
        case ITEM_EGG:    return "Egg";
        case ITEM_MILK:   return "Bucket of milk";
        case ITEM_CARROT: return "Carrot";
        case ITEM_POTATO: return "Potato";
        case ITEM_BAKED_POTATO: return "Baked potato";
        case ITEM_VEG_STEW:     return "Vegetable stew";
        }
        return "";
    }
    if (id >= 0 && id < 32) return block_names[id];
    if (id >= ITEM_FIRST && id < ITEM_LIMIT) return item_names[id - ITEM_FIRST];
    if (id >= COLOR_00 && id <= COLOR_31) return color_names[id - COLOR_00];
    return "";
}

/* =========================================================================
   Inventory
========================================================================= */

static int StackLimit(int id)
{
    return Surv_ToolLife(id) || (id >= ITEM_COMPASS && id < BLOCK_WIDE) || id == ITEM_WATER_BUCKET || id == ITEM_MILK ? 1 : STACK_MAX;
}

int Surv_HeldId(void)
{
    return g_surv.slot[g_surv.selected].id;
}

/* Blocks from 512 on have their bits in the gap after the other items, so
   that seen[] keeps its size                                              */
static int SeenBit(int id) { return id >= BLOCK_WIDE ? id - BLOCK_WIDE + 384 : id; }

static void SetSeen(int bit)
{
    bit = SeenBit(bit);
    g_surv.seen[bit >> 3] |= (unsigned char)(1 << (bit & 7));
}

static int IsSeen(int bit)
{
    bit = SeenBit(bit);
    return (g_surv.seen[bit >> 3] >> (bit & 7)) & 1;
}

int Surv_Had(int id) { return IsSeen(id); }

int Surv_AddItem(int id, int count)
{
    int limit = StackLimit(id);
    int pass, i, n;

    SetSeen(id);
    /* Any log counts as wood                                              */
    if (id == ITEM_PINE_LOG || id == ITEM_BIRCH_LOG) SetSeen(WOOD);
    /* Any sword meets the goal of having one                              */
    if (Surv_ItemIsSword(id)) SetSeen(ITEM_WOOD_SWORD);
    if (id == ITEM_CHARCOAL) SetSeen(ITEM_COAL);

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
            s->id = (unsigned short)id;
            s->count = (unsigned short)(s->count + n);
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

int Surv_Supply(int id)
{
    int n = Surv_CountItem(id);
    if (id == ITEM_COAL) n += Surv_CountItem(ITEM_CHARCOAL) / CHARCOAL_PER_COAL;
    return n;
}

static void TakeFromSlot(ItemStack* s, int n)
{
    s->count = (unsigned short)(s->count - n);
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
        b->count = (unsigned short)(b->count + n);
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
            to[i].count = (unsigned short)(to[i].count + k);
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
        g_surv.slot[i].count = (unsigned short)n;
        TakeFromSlot(s, n);
        return 1;
    }
    return 0;
}

/* =========================================================================
   Armor
========================================================================= */

static const unsigned char s_armor_points[ARMOR_SLOTS] = { 3, 6, 4, 2 };

int Surv_ArmorSlot(int id)
{
    return id >= ITEM_HELMET && id <= ITEM_BOOTS ? id - ITEM_HELMET : -1;
}

int Surv_ArmorPoints(void)
{
    int i, n = 0;
    for (i = 0; i < ARMOR_SLOTS; i++)
        if (g_surv.armor[i].id) n += s_armor_points[i];
    return n;
}

int Surv_Equip(ItemStack* from)
{
    int       slot = Surv_ArmorSlot(from->id);
    ItemStack t;
    if (slot < 0) return 0;
    t = g_surv.armor[slot];
    g_surv.armor[slot] = *from;
    *from = t;
    return 1;
}

int Surv_Struck(int n)
{
    int i, broke = 0, points = Surv_ArmorPoints();
    if (n <= 0) return 0;
    if (points)
    {
        /* 4 percent for each point.  The rest of a half heart is a matter of
           luck, so that weak blows also count                              */
        n = (n * (25 - points) + rand() % 25) / 25;
        for (i = 0; i < ARMOR_SLOTS; i++)
        {
            ItemStack* s = &g_surv.armor[i];
            if (!s->id) continue;
            s->wear++;
            if ((int)s->wear < Surv_ToolLife(s->id)) continue;
            memset(s, 0, sizeof(*s));
            broke = 1;
        }
    }
    if (n > 0) Surv_Damage(n);
    return broke;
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
    int tier = GetRule(block).tier;
    return tier >= 3 ? "Needs an iron pick" : tier == 2 ? "Needs a stone pick" :
        "Needs a wood pick";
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
        s_spill[s_spills].id = (unsigned short)id;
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
    int out = item_base(block), n = 1;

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
    case LUMINITE_ORE: out = ITEM_RAW_LUMINITE; n = 1 + rand() % 2; break;
    case LANTERN_HANGING: out = LANTERN; break;
    case GLASS:      return 0;
    case FENCE:      out = ITEM_FENCE; break;
    case BEDROLL:    out = ITEM_BEDROLL; break;
    case SAPLING:    out = ITEM_SAPLING; break;
    case LEAVES_PLACED: out = LEAVES; break;
    case PINE_WOOD:  out = ITEM_PINE_LOG; break;
    case BIRCH_WOOD: out = ITEM_BIRCH_LOG; break;
    case MOSSY_STONE:  out = ITEM_MOSSY_COBBLE; break;
    case MOSSY_COBBLE: out = ITEM_MOSSY_COBBLE; break;
    case PINE_SAPLING:  out = ITEM_PINE_SAPLING; break;
    case BIRCH_SAPLING: out = ITEM_BIRCH_SAPLING; break;
    case PINE_LEAVES: case BIRCH_LEAVES:
        if (rand() % LEAF_SAPLING == 0)
            out = block == PINE_LEAVES ? ITEM_PINE_SAPLING : ITEM_BIRCH_SAPLING;
        else if (rand() % LEAF_STICK == 0) out = ITEM_STICK;
        else return 0;
        break;
    case BERRY_BUSH: out = ITEM_BERRIES; n = 1 + rand() % 2; break;
    case BERRY_BARE: out = ITEM_STICK; break;
    case REEDS:      out = ITEM_REEDS; break;
    case FERN:       out = ITEM_FERN; break;
    case MUSHROOM:   out = ITEM_MUSHROOM; break;
    case GLOWCAP:    out = ITEM_GLOWCAP; break;
    case CROP: case CROP + 1: case CROP + 2:
        out = ITEM_SEEDS;
        break;
    case CROP_RIPE:
        /* Always enough seeds to plant again                              */
        return Gain(ITEM_GRAIN, 1 + rand() % 3) +
            Gain(ITEM_SEEDS, 1 + rand() % 2);
    case DEAD_BUSH: out = ITEM_STICK; n = 1 + rand() % 2; break;
    case DRY_GRASS: if (rand() % 3 == 0) out = ITEM_SEEDS; break;
    case CARROTS + 2: case POTATOES + 2:
        n = 2 + rand() % 3;
        break;
    case TALL_GRASS:
        n = rand() % 20;
        if (n < 6) out = ITEM_SEEDS;
        else if (n < 8) out = ITEM_GRAIN;
        else if (n == 8) out = ITEM_CARROT;
        else if (n == 9) out = ITEM_POTATO;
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
#define FR STATION_FIRE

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
    { ITEM_COOKED_MEAT, 2, FR,  {{ITEM_RAW_MEAT, 2}, {PLANK, 1}} },
    { ITEM_IRON_INGOT, 1, FU,   {{IRON_ORE, 1}} },
    /* A furnace turns one thing into another, and burns any fuel for it    */
    { ITEM_COOKED_MEAT, 1, FU,  {{ITEM_RAW_MEAT, 1}} },
    { ITEM_BAKED_POTATO, 1, FU, {{ITEM_POTATO, 1}} },
    { ITEM_CHARCOAL, 1, FU,     {{WOOD, 1}} },
    { ITEM_CHARCOAL, 1, FU,     {{ITEM_PINE_LOG, 1}} },
    { ITEM_CHARCOAL, 1, FU,     {{ITEM_BIRCH_LOG, 1}} },
    { ITEM_IRON_PICK, 1, WB,    {{ITEM_IRON_INGOT, 3}, {ITEM_STICK, 2}} },
    { ITEM_IRON_AXE, 1, WB,     {{ITEM_IRON_INGOT, 3}, {ITEM_STICK, 2}} },
    { ITEM_IRON_SHOVEL, 1, WB,  {{ITEM_IRON_INGOT, 1}, {ITEM_STICK, 2}} },
    { ITEM_IRON_SWORD, 1, WB,   {{ITEM_IRON_INGOT, 2}, {ITEM_STICK, 1}} },
    { GLASS, 1, FU,             {{SAND, 1}} },
    { STONE, 1, FU,             {{COBBLE, 1}} },
    { BRICK, 1, FU,             {{DIRT, 1}} },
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
    { ITEM_LUMINITE, 1, FU,     {{ITEM_RAW_LUMINITE, 1}} },
    { ITEM_HAMMER, 1, WB,       {{ITEM_LUMINITE, 1}, {ITEM_IRON_INGOT, 2}, {ITEM_STICK, 2}} },
    { LANTERN, 2, WB,           {{ITEM_LUMINITE, 1}, {ITEM_IRON_INGOT, 1}} },
    { LUMINITE_BRICK, 4, WB,    {{ITEM_LUMINITE, 1}, {STONE, 4}} },
    { PLANK, 4, 0,              {{ITEM_PINE_LOG, 1}} },
    { PLANK, 4, 0,              {{ITEM_BIRCH_LOG, 1}} },
    { ITEM_STEW, 1, FR,         {{ITEM_MUSHROOM, 2}, {PLANK, 1}} },
    { ITEM_POULTICE, 1, 0,      {{ITEM_MOSS, 1}, {ITEM_REEDS, 1}} },
    { ITEM_BEDROLL, 1, WB,      {{ITEM_REEDS, 8}, {PLANK, 2}} },
    { ITEM_MOSSY_STONE, 4, WB,  {{ITEM_MOSS, 1}, {STONE, 4}} },
    { ITEM_MOSSY_COBBLE, 4, WB, {{ITEM_MOSS, 1}, {COBBLE, 4}} },
    { ITEM_HELMET, 1, WB,       {{ITEM_IRON_INGOT, 4}} },
    { ITEM_CHESTPLATE, 1, WB,   {{ITEM_IRON_INGOT, 7}} },
    { ITEM_LEGGINGS, 1, WB,     {{ITEM_IRON_INGOT, 6}} },
    { ITEM_BOOTS, 1, WB,        {{ITEM_IRON_INGOT, 3}} },
    /* v1.12: forgotten lands */
    { ITEM_COMPASS, 1, WB,      {{ITEM_IRON_INGOT, 3}, {ITEM_LUMINITE, 1}} },
    { SANDSTONE, 2, 0,          {{SAND, 4}} },
    { CARVED_SANDSTONE, 4, WB,  {{SANDSTONE, 4}} },
    { BRICK, 1, FU,             {{CLAY, 1}} },
    { DARK_STONE, 4, WB,        {{SLATE, 4}} },
    { COMPOST, 2, 0,            {{MUD, 2}, {DRY_GRASS, 2}} },
    { HAY, 1, 0,                {{DRY_GRASS, 6}} },
    { ITEM_REEDS, 1, 0,         {{CATTAIL, 1}} },
    { ITEM_SILK, 1, 0,          {{VINES, 4}} },
    { ITEM_POULTICE, 1, 0,      {{LILY, 1}, {ITEM_REEDS, 1}} },
    { ITEM_STEW, 1, FR,         {{MARSH_MUSHROOM, 2}, {PLANK, 1}} },
    /* v2.0: building */
    { PINE_PLANK, 4, 0,         {{ITEM_PINE_LOG, 1}} },
    { BIRCH_PLANK, 4, 0,        {{ITEM_BIRCH_LOG, 1}} },
    { BOG_PLANK, 4, WB,         {{PLANK, 4}, {MUD, 1}} },
    { PLASTER, 4, WB,           {{CEMENT, 2}, {SAND, 2}} },
    { TIMBER_FRAME, 4, WB,      {{PLASTER, 2}, {PLANK, 2}} },
    { CLAY_TILES, 4, WB,        {{BRICK, 4}} },
    { SLATE_TILES, 4, WB,       {{SLATE, 4}, {ITEM_STICK, 1}} },
    { MUD_BRICK, 4, WB,         {{MUD, 4}, {ITEM_REEDS, 1}} },
    { SLATE_BRICK, 4, WB,       {{SLATE, 2}, {COBBLE, 2}} },
    { SANDSTONE_BRICK, 4, WB,   {{SANDSTONE, 4}, {SAND, 1}} },
    { POLISHED_STONE, 4, WB,    {{LIGHT_STONE, 4}} },
    { COBBLE_PATH, 4, 0,        {{COBBLE, 2}, {SAND, 2}} },
    { REED_MAT, 2, 0,           {{ITEM_REEDS, 3}} },
    { IRON_PLATE, 4, WB,        {{ITEM_IRON_INGOT, 1}, {STONE, 4}} },
    { IRON_GRATE, 4, WB,        {{ITEM_IRON_INGOT, 2}} },
    { CHECKER_FLOOR, 4, WB,     {{PLASTER, 2}, {BRICK, 2}} },
    { BLACK_BRICK, 4, WB,       {{DARK_STONE, 4}, {COBBLE, 1}} },
    { BLACK_CRACKED, 1, FU,     {{BLACK_BRICK, 1}} },
    { BLACK_MOSSY, 4, WB,       {{BLACK_BRICK, 4}, {ITEM_MOSS, 1}} },
    { BLACK_STONE, 1, FU,       {{DARK_STONE, 1}} },
    { BLACK_PILLAR, 2, WB,      {{BLACK_STONE, 2}} },
    { BLACK_CARVED, 4, WB,      {{BLACK_STONE, 4}} },
    { INLAID_FLOOR, 4, WB,      {{BLACK_STONE, 4}, {BRICK, 1}} },
    { POT, 2, WB,               {{BRICK, 3}} },
    { POT_SPROUT, 1, 0,         {{POT, 1}, {ITEM_SEEDS, 1}} },
    { POT_FLOWER, 1, 0,         {{POT, 1}, {RED_FLOWER, 1}} },
    { VASE, 1, WB,              {{BRICK, 4}} },
    { CANDLES, 2, FR,           {{ITEM_SILK, 1}, {ITEM_RAW_MEAT, 1}} },
    { CHAIN, 4, WB,             {{ITEM_IRON_INGOT, 1}} },
    { ITEM_SILK, 1, 0,          {{COBWEB, 1}} },
    { COMPOST, 2, 0,            {{DIRT, 2}, {BONES, 1}} },
    { COMPOST, 2, 0,            {{DIRT, 2}, {CLOVER, 3}} },
    { COMPOST, 2, 0,            {{DIRT, 2}, {FROND, 3}} },
    { ITEM_STICK, 2, 0,         {{BAMBOO, 1}} },
    { ITEM_SEEDS, 3, 0,         {{TALL_SUNFLOWER, 1}} },
    { ITEM_POULTICE, 1, 0,      {{THISTLE, 1}, {ITEM_REEDS, 1}} },
    { COLOR_21, 4, WB,          {{ITEM_WOOL, 1}, {TULIPS, 1}} },
    { COLOR_29, 4, WB,          {{ITEM_WOOL, 1}, {DAISIES, 1}} },
    { COLOR_25, 4, WB,          {{ITEM_WOOL, 1}, {BLUEBELLS, 1}} },
    { COLOR_02, 4, WB,          {{ITEM_WOOL, 1}, {CACTUS, 1}} },
    { COLOR_26, 4, WB,          {{ITEM_WOOL, 1}, {HEATHER, 1}} },
    /* v1.11: home and farm */
    { CAMPFIRE, 1, 0,           {{ITEM_STICK, 4}, {ITEM_COAL, 1}} },
    { ITEM_CHARCOAL, 1, FR,     {{WOOD, 1}} },
    { ITEM_CHARCOAL, 1, FR,     {{ITEM_PINE_LOG, 1}} },
    { ITEM_CHARCOAL, 1, FR,     {{ITEM_BIRCH_LOG, 1}} },
    { ITEM_BAKED_POTATO, 2, FR, {{ITEM_POTATO, 2}, {PLANK, 1}} },
    { ITEM_VEG_STEW, 1, FR,     {{ITEM_CARROT, 1}, {ITEM_POTATO, 1}, {PLANK, 1}} },
    { ITEM_BREAD, 2, 0,         {{ITEM_GRAIN, 3}, {ITEM_EGG, 1}} },
    { ITEM_BREAD, 2, 0,         {{ITEM_GRAIN, 3}, {ITEM_MILK, 1}} },
    { ITEM_SHEARS, 1, WB,       {{ITEM_IRON_INGOT, 2}} },
    { COMPOST, 2, 0,            {{DIRT, 2}, {LEAVES, 4}} },
    { COMPOST, 2, 0,            {{DIRT, 2}, {ITEM_SEEDS, 4}} },
    { HAY, 1, 0,                {{ITEM_GRAIN, 4}} },
    { ITEM_GRAIN, 4, 0,         {{HAY, 1}} },
    { THATCH, 4, 0,             {{HAY, 1}} },
    { THATCH, 2, 0,             {{ITEM_REEDS, 2}} },
    { TABLE, 1, WB,             {{PLANK, 2}, {ITEM_STICK, 4}} },
    { CHAIR, 1, WB,             {{PLANK, 2}, {ITEM_STICK, 2}} },
    { BOOKSHELF, 1, WB,         {{PLANK, 4}, {ITEM_REEDS, 3}} },
    { PANEL, 4, WB,             {{PLANK, 4}} },
    { SHUTTER, 2, WB,           {{PLANK, 1}, {ITEM_STICK, 4}} },
#define SLABS(i, a) \
    { SLAB_OF(i), 6, WB, {{a, 3}} }, \
    { STAIRS_OF(i), 4, WB, {{a, 6}} }
    SLABS(MATERIAL_PLANK, PLANK),
    SLABS(MATERIAL_COBBLE, COBBLE),
    SLABS(MATERIAL_STONE, STONE),
    SLABS(MATERIAL_BRICK, BRICK),
    SLABS(MATERIAL_THATCH, THATCH),
    SLABS(MATERIAL_PINE, PINE_PLANK),
    SLABS(MATERIAL_BIRCH, BIRCH_PLANK),
    SLABS(MATERIAL_BOG, BOG_PLANK),
    SLABS(MATERIAL_CLAY_TILES, CLAY_TILES),
    SLABS(MATERIAL_SLATE_TILES, SLATE_TILES),
    SLABS(MATERIAL_MUD_BRICK, MUD_BRICK),
    SLABS(MATERIAL_SLATE_BRICK, SLATE_BRICK),
    SLABS(MATERIAL_SANDSTONE, SANDSTONE_BRICK),
    SLABS(MATERIAL_POLISHED, POLISHED_STONE),
    SLABS(MATERIAL_BLACK, BLACK_BRICK),
#undef SLABS
    { RUG, 2, WB,               {{ITEM_WOOL, 1}, {RED_FLOWER, 1}} },
    { RUG + 1, 2, WB,           {{ITEM_WOOL, 1}, {BLUE_FLOWER, 1}} },
    { RUG + 2, 2, WB,           {{ITEM_WOOL, 1}, {LEAVES, 1}} },
    { RUG + 3, 2, WB,           {{ITEM_WOOL, 1}} },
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
#undef FR

int Surv_RecipeCount(void)
{
    return (int)(sizeof(s_recipes) / sizeof(s_recipes[0]));
}

const char* Surv_GroupName(int group)
{
    static const char* const names[GROUP_COUNT] = {
        "Basics", "Tools and weapons", "Building", "Slabs and stairs", "Home and farm", "Colored blocks"
    };
    return names[group];
}

int Surv_RecipeGroup(int i)
{
    int id = s_recipes[i].out;
    if (id >= COLOR_00 && id <= COLOR_31) return GROUP_COLORS;
    if (id == CAMPFIRE || Surv_FoodValue(id)) return GROUP_BASICS;
    if (is_slab(id) || is_stairs(id)) return GROUP_CUTS;
    if (id >= BLOCK_WIDE) return id >= TULIPS && id <= COBWEB ? GROUP_HOME : GROUP_BUILD;
    if (id >= ITEM_WIDE) return GROUP_TOOLS;
    if (id >= HOME_FIRST && id < LAND_FIRST && id != ITEM_SHEARS && id != PANEL &&
        !is_slab(id) && !is_stairs(id)) return GROUP_HOME;
    if (Surv_ToolLife(id) || id == ITEM_ARROW || id == ITEM_BUCKET) return GROUP_TOOLS;
    switch (id)
    {
    case PLANK: case ITEM_STICK: case WORKBENCH: case FURNACE: case TORCH: case ITEM_CHARCOAL:
    case ITEM_BREAD: case ITEM_COOKED_MEAT: case ITEM_IRON_INGOT:
    case ITEM_LUMINITE: case LANTERN: case ITEM_STEW: case ITEM_POULTICE:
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
        if (Surv_Supply(r->in[k].id) < r->in[k].count) return CRAFT_MISSING;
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
    {
        /* Real coal first, and charcoal for the rest                       */
        int have = Surv_CountItem(r->in[k].id), n = r->in[k].count;
        Surv_RemoveItem(r->in[k].id, n);
        if (r->in[k].id == ITEM_COAL && have < n)
            Surv_RemoveItem(ITEM_CHARCOAL, (n - have) * CHARCOAL_PER_COAL);
    }
    if (Surv_AddItem(r->out, r->out_count) > 0)
    {
        memcpy(g_surv.slot, before, sizeof(before));
        return CRAFT_FULL;
    }
    /* The milk is used, and the bucket comes back                         */
    for (k = 0; k < RECIPE_INPUTS; k++)
        if (r->in[k].id == ITEM_MILK && Surv_AddItem(ITEM_BUCKET, 1) > 0)
        {
            memcpy(g_surv.slot, before, sizeof(before));
            return CRAFT_FULL;
        }
    return CRAFT_OK;
}

/* =========================================================================
   Furnaces
========================================================================= */

int Surv_SmeltsTo(int id)
{
    int i;
    if (!id) return 0;
    for (i = 0; i < Surv_RecipeCount(); i++)
        if (s_recipes[i].station == STATION_FURNACE && s_recipes[i].in[0].id == id)
            return s_recipes[i].out;
    return 0;
}

int Surv_SmeltKind(int id)
{
    int out = Surv_SmeltsTo(id);
    if (!out) return -1;
    if (out == ITEM_CHARCOAL) return SMELT_COAL;
    if (Surv_FoodValue(out)) return SMELT_FOOD;
    return out == ITEM_IRON_INGOT || out == ITEM_LUMINITE ? SMELT_ORE : SMELT_BLOCKS;
}

float Surv_SmeltSeconds(int id)
{
    static const float seconds[SMELT_KINDS] = { 8.0f, 6.0f, 6.0f, 4.0f };
    int kind = Surv_SmeltKind(id);
    return kind < 0 ? 0.0f : seconds[kind];
}

float Surv_FuelSeconds(int id)
{
    if (is_log(item_places(id))) return 16.0f;
    switch (id)
    {
    case ITEM_COAL:     return 64.0f;       /* eight ores                   */
    case ITEM_CHARCOAL: return 64.0f / CHARCOAL_PER_COAL;
    case HAY:           return 24.0f;
    case PLANK: case PINE_PLANK: case BIRCH_PLANK: case BOG_PLANK: case PANEL:
    case WORKBENCH: case CHEST: case TABLE: case CHAIR: case BOOKSHELF: case THATCH:
    case ITEM_DOOR: case ITEM_FENCE: case ITEM_GATE: case SHUTTER:
        return 8.0f;
    case ITEM_STICK: case ITEM_SAPLING: case ITEM_PINE_SAPLING: case ITEM_BIRCH_SAPLING:
    case BAMBOO: case DEAD_BUSH: case ITEM_REEDS: case REED_MAT: case DRY_GRASS:
        return 4.0f;
    }
    return 0.0f;
}

/* =========================================================================
   Workbench
========================================================================= */

#define REPAIRS  3          /* from worn out to new                         */

int Surv_RepairWith(const ItemStack* s)
{
    int id = s->id;
    if (!id || !s->wear || !Surv_ToolLife(id)) return 0;
    if (Surv_ItemIsTool(id))
        return ToolTierOf(id) == 1 ? PLANK : ToolTierOf(id) == 2 ? COBBLE : ITEM_IRON_INGOT;
    if (id == ITEM_WOOD_SWORD) return PLANK;
    if (id == ITEM_STONE_SWORD) return COBBLE;
    if (id == ITEM_BOW) return ITEM_SILK;
    return ITEM_IRON_INGOT;
}

int Surv_Repair(ItemStack* s)
{
    int with = Surv_RepairWith(s), part;
    if (!with || Surv_CountItem(with) < 1) return CRAFT_MISSING;
    Surv_RemoveItem(with, 1);
    part = (Surv_ToolLife(s->id) + REPAIRS - 1) / REPAIRS;
    s->wear = (unsigned short)(s->wear > part ? s->wear - part : 0);
    return CRAFT_OK;
}

int Surv_ApartGives(const ItemStack* s, ItemStack* out, int* takes)
{
    int i, k, n = 0, life = Surv_ToolLife(s->id);
    memset(out, 0, RECIPE_INPUTS * sizeof(ItemStack));
    *takes = 0;
    if (!s->id || (s->id >= COLOR_00 && s->id <= COLOR_31)) return 0;
    for (i = 0; i < Surv_RecipeCount(); i++)
    {
        const Recipe* r = &s_recipes[i];
        if (r->out != s->id || r->station != STATION_WORKBENCH) continue;
        /* Half of what went in, and less of it the more it is worn         */
        *takes = r->out_count;
        for (k = 0; k < RECIPE_INPUTS && r->in[k].id; k++)
        {
            int c = r->in[k].count;
            c = life ? (c * (life - (int)s->wear) + life) / (life * 2) : (c + 1) / 2;
            if (c <= 0) continue;
            out[n].id = r->in[k].id;
            out[n++].count = (unsigned short)c;
        }
        return n;
    }
    return 0;
}

int Surv_TakeApart(ItemStack* s)
{
    ItemStack before[INV_SLOTS], worn = *s, out[RECIPE_INPUTS];
    int       k, takes, n = Surv_ApartGives(s, out, &takes);
    if (!n || s->count < takes) return CRAFT_MISSING;
    memcpy(before, g_surv.slot, sizeof(before));
    TakeFromSlot(s, takes);
    for (k = 0; k < n; k++)
        if (Surv_AddItem(out[k].id, out[k].count) > 0)
        {
            memcpy(g_surv.slot, before, sizeof(before));
            *s = worn;                      /* it may be armor             */
            return CRAFT_FULL;
        }
    return CRAFT_OK;
}

/* =========================================================================
   Guide: how to get everything, in the order that a new player needs it
========================================================================= */

typedef struct { unsigned short id; const char* line1; const char* line2; } Gather;

/* Lines are at most 27 characters, to fit the panel */
static const Gather s_gather[] =
{
    { WOOD,           "Mine tree trunks",       "By hand, faster with axe" },
    { DIRT,           "Mine grass or dirt",     "By hand or shovel" },
    { SAND,           "Mine sand, low ground",  "By hand or shovel" },
    { COBBLE,         "Mine stone",             "Needs a wood pick" },
    { ITEM_COAL,      "Mine coal ore in stone", "Needs a wood pick" },
    { IRON_ORE,       "Mine iron ore, deep",    "Needs a stone pick" },
    { ITEM_RAW_LUMINITE, "Mine glowing ore, deep", "Needs an iron pick" },
    { ITEM_BERRIES,   "Press RT on a berry bush", "It grows new ones" },
    { ITEM_MUSHROOM,  "Pick them in caves",   "Cook them into stew" },
    { ITEM_GLOWCAP,   "Pick them in caves",   "They give some light" },
    { ITEM_REEDS,     "Cut them by the water", "For beds and poultices" },
    { ITEM_MOSS,      "Hunt mossbacks",       "Careful: they fight back" },
    { ITEM_PINE_LOG,  "Cut pines",            "In cold regions" },
    { ITEM_BIRCH_LOG, "Cut birches",          "They grow in groves" },
    { ITEM_KNUCKLE,   "Fight knockers in caves", "Feeds crops and saplings" },
    { ITEM_APPLE,     "Break leaves",           "Drops about 1 in 20" },
    { ITEM_SAPLING,   "Break leaves, or cut",   "down a tree. Plant it!" },
    { ITEM_SEEDS,     "Break tall grass.",      "Plant them on dirt" },
    { ITEM_GRAIN,     "Grow seeds, faster",     "within 4 blocks of water" },
    { ITEM_CARROT,    "Break tall grass,",      "then plant and grow more" },
    { ITEM_POTATO,    "Break tall grass,",      "then plant and grow more" },
    { ITEM_EGG,       "Your own chickens",      "lay them now and then" },
    { ITEM_MILK,      "Press RT on a mossback", "with an empty bucket" },
    { ITEM_PAGE,      "Look in chests in ruins",  "RT shows a ruin on the map" },
    { ITEM_FEATHER_CHARM, "Defeat a sentinel",  "Softens your falls" },
    { ITEM_EMBER,     "Defeat a sentinel",      "Lights fires, even wet" },
    { ITEM_BELL,      "Defeat a sentinel",      "Warns you of enemies" },
    { CLAY,           "Dig it in deserts",      "Makes bricks" },
    { CACTUS,         "Cut it in deserts",      "Careful: it stings" },
    { DEAD_BUSH,      "Cut it in deserts",      "It drops sticks" },
    { DRY_GRASS,      "Cut it in deserts",      "Makes hay and compost" },
    { MUD,            "Dig it in marshes",      "Crops grow on it" },
    { CATTAIL,        "Cut them in marshes",    "Makes reeds" },
    { LILY,           "Cut them in marshes",    "Makes poultices" },
    { VINES,          "Cut them in marshes",    "Makes silk" },
    { MARSH_MUSHROOM, "Pick them in marshes",   "Cook them into stew" },
    { SLATE,          "Mine it in highlands",   "Needs a wood pick" },
    { HEATHER,        "Pick it in highlands",   "Dyes blocks light blue" },
    { LEAVES,         "Break leaves",           "or craft from saplings" },
    { TULIPS,         "Pick them in plains",    "Dyes blocks orange" },
    { DAISIES,        "Pick them in plains",    "Dyes blocks white" },
    { TALL_SUNFLOWER, "Pick it in plains",      "Gives three seeds" },
    { BLUEBELLS,      "Pick them by birches",   "Dyes blocks blue" },
    { FROND,          "Cut it in the grass",    "Makes compost" },
    { CLOVER,         "Pick it in the grass",   "Makes compost" },
    { THISTLE,        "Pick it in highlands",   "Makes poultices" },
    { BAMBOO,         "Cut it in marshes",      "Plant it, and it grows" },
    { BONES,          "Look in ruins",          "Makes compost" },
    { COBWEB,         "Look in ruins",          "Makes silk" },
    { ITEM_RAW_MEAT,  "Hunt pigs, sheep,",    "or chickens" },
    { ITEM_WOOL,      "Shear or hunt sheep",    "1 to 3 each" },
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
        e->recipe = (short)(i - GATHER_COUNT);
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
#define SEEN_TAMED             123

typedef struct { unsigned short seen; const char* text; } Goal;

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
    { ITEM_COAL,        "Find coal, or make charcoal from logs in a furnace" },
    { TORCH,            "Craft torches from coal and a stick" },
    { FURNACE,          "Craft a furnace from 8 cobble" },
    { SEEN_PLACED_FURNACE, "Place the furnace" },
    { IRON_ORE,         "Dig deeper for iron ore" },
    { ITEM_IRON_INGOT,  "Put iron ore and some fuel into the furnace" },
    { ITEM_IRON_PICK,   "Craft an iron pick from 3 ingots" },
    { ITEM_COOKED_MEAT, "Hunt for meat, and cook it in the furnace" },
    { ITEM_SEEDS,       "Break tall grass to find seeds" },
    { SEEN_PLANTED,     "Plant seeds on dirt or grass, near water if you can" },
    { ITEM_BEDROLL,     "Craft a bedroll from wool to sleep through the night" },
    { ITEM_RAW_LUMINITE, "Find a cave and mine glowing luminite ore" },
    { ITEM_HAMMER,      "Smelt luminite and craft a sounding hammer" },
    { CAMPFIRE,         "Craft a campfire, and light it with a torch" },
    { SEEN_TAMED,       "Press RT on an animal with grain to make it yours" },
    { ITEM_CHESTPLATE,  "Craft iron armor, hold it, and press RT to put it on" },
    { ITEM_COMPASS,     "Craft a compass: it marks your bed on the map" },
    { ITEM_PAGE,        "Explore ruins, and look for journal pages" }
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
    if (block == ITEM_SEEDS || block == ITEM_CARROT || block == ITEM_POTATO)
        SetSeen(SEEN_PLANTED);
}

void Surv_NoteTamed(void) { SetSeen(SEEN_TAMED); }

void Surv_NoteItems(void)
{
    int i;
    for (i = 0; i < INV_SLOTS; i++)
        if (g_surv.slot[i].id) SetSeen(g_surv.slot[i].id);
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
        if (g_surv.starve_timer >= STARVE_GRACE + STARVE_SECONDS)
        {
            g_surv.starve_timer = STARVE_GRACE;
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
    int   n;
    if (speed <= 0.0f) return 0;
    over = speed * speed / (2.0f * GRAVITY) - SAFE_FALL_BLOCKS;
    n = over >= 0.5f ? (int)(over + 0.5f) : 0;
    return Surv_CountItem(ITEM_FEATHER_CHARM) ? n / 2 : n;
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
    int held = Surv_HeldId(), food = Surv_FoodValue(held);
    if (!food || g_surv.hunger >= HUNGER_MAX) return 0;
    g_surv.hunger += food;
    if (g_surv.hunger > HUNGER_MAX) g_surv.hunger = HUNGER_MAX;
    Surv_UseHeldOne();
    if (held == ITEM_MILK) Surv_AddItem(ITEM_BUCKET, 1);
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

#define SURV_PATH     Slot_Path("survival.dat")
#define SURV_VERSION  2

/* Version 1, up to v1.11.1: ids of one byte, and no armor.  seen[] had 0, 16,
   or 32 bytes.                                                            */
typedef struct { unsigned char id, count; unsigned short wear; } OldStack;
typedef struct {
    OldStack      slot[INV_SLOTS];
    int           selected, health, hunger;
    float         spawn_x, spawn_y, spawn_z;
    float         exhaustion, regen_timer, starve_timer;
    unsigned char seen[32];
} OldState;

typedef struct {
    char          magic[4];
    int           version;
    int           seed;
    int           size;         /* sizeof(SurvivalState), guards layout    */
    SurvivalState state;
} SurvivalFile;

#define SURV_HEADER     ((DWORD)offsetof(SurvivalFile, state))
#define OLD_MIN_STATE   ((int)offsetof(OldState, seen))

static void FromOld(const OldState* o, SurvivalState* s)
{
    int i;
    memset(s, 0, sizeof(*s));
    for (i = 0; i < INV_SLOTS; i++)
    {
        s->slot[i].id = o->slot[i].id;
        s->slot[i].count = o->slot[i].count;
        s->slot[i].wear = o->slot[i].wear;
    }
    s->selected = o->selected;
    s->health = o->health;
    s->hunger = o->hunger;
    s->spawn_x = o->spawn_x; s->spawn_y = o->spawn_y; s->spawn_z = o->spawn_z;
    s->exhaustion = o->exhaustion;
    s->regen_timer = o->regen_timer;
    s->starve_timer = o->starve_timer;
    memcpy(s->seen, o->seen, sizeof(o->seen));
}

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
    int i, n;

    Stream_DrainWrites();
    memset(&f, 0, sizeof(f));
    if (Slot_ReadFile(SURV_PATH, &f, sizeof(f), &n) <= 0) return 0;

    if (n < (int)SURV_HEADER || f.magic[0] != 'C' || f.magic[1] != 'X' ||
        f.magic[2] != 'B' || f.magic[3] != 'V' || f.seed != seed ||
        f.size < 0 || n != (int)SURV_HEADER + f.size)
    {
        Slot_SetAside(SURV_PATH);
        return 0;
    }
    if (f.version == 1 && f.size >= OLD_MIN_STATE && f.size <= (int)sizeof(OldState))
    {
        /* What the file does not have is zero                              */
        OldState old;
        memcpy(&old, &f.state, sizeof(old));
        FromOld(&old, &g_surv);
        if (f.size == OLD_MIN_STATE) SeedSeen();
    }
    else if (f.version == SURV_VERSION && f.size >= (int)offsetof(SurvivalState, marked) &&
        f.size <= (int)sizeof(SurvivalState))
        g_surv = f.state;                   /* the rest is zero            */
    else
    {
        Slot_SetAside(SURV_PATH);
        return 0;
    }
    for (i = 0; i < ARMOR_SLOTS; i++)
        if (Surv_ArmorSlot(g_surv.armor[i].id) != i || g_surv.armor[i].count != 1)
            memset(&g_surv.armor[i], 0, sizeof(ItemStack));
    if (g_surv.selected < 0 || g_surv.selected >= INV_HOTBAR) g_surv.selected = 0;
    if (g_surv.health > HEALTH_MAX) g_surv.health = HEALTH_MAX;
    if (g_surv.hunger < 0 || g_surv.hunger > HUNGER_MAX) g_surv.hunger = HUNGER_MAX;
    for (i = 0; i < INV_SLOTS; i++)
        if (!is_item(g_surv.slot[i].id) || g_surv.slot[i].count == 0)
            memset(&g_surv.slot[i], 0, sizeof(ItemStack));
    if (g_surv.health <= 0) Surv_Respawn();
    return 1;
}

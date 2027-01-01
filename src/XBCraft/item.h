#ifndef _item_h_
#define _item_h_

/*---------------------------------------------------------------------------
    CraftXB - item.h
    Block type constants, atlas tile tables, and block property queries.
    No changes from original Craft other than extern "C" guards.
---------------------------------------------------------------------------*/

/* --- solid block types -------------------------------------------------- */
#define EMPTY        0
#define GRASS        1
#define SAND         2
#define STONE        3
#define BRICK        4
#define WOOD         5
#define CEMENT       6
#define DIRT         7
#define PLANK        8
#define SNOW         9
#define GLASS       10
#define COBBLE      11
#define LIGHT_STONE 12
#define DARK_STONE  13
#define CHEST       14
#define LEAVES      15
#define CLOUD       16

/* --- plant / billboard types -------------------------------------------- */
#define TALL_GRASS    17
#define YELLOW_FLOWER 18
#define RED_FLOWER    19
#define PURPLE_FLOWER 20
#define SUN_FLOWER    21
#define WHITE_FLOWER  22
#define BLUE_FLOWER   23

/* --- survival blocks (24-31) -------------------------------------------- */
#define COAL_ORE    24
#define IRON_ORE    25
#define WORKBENCH   26
#define FURNACE     27
#define TORCH       28      /* drawn and handled like a plant              */

/* --- colour blocks (32-63) ---------------------------------------------- */
#define COLOR_00 32
#define COLOR_01 33
#define COLOR_02 34
#define COLOR_03 35
#define COLOR_04 36
#define COLOR_05 37
#define COLOR_06 38
#define COLOR_07 39
#define COLOR_08 40
#define COLOR_09 41
#define COLOR_10 42
#define COLOR_11 43
#define COLOR_12 44
#define COLOR_13 45
#define COLOR_14 46
#define COLOR_15 47
#define COLOR_16 48
#define COLOR_17 49
#define COLOR_18 50
#define COLOR_19 51
#define COLOR_20 52
#define COLOR_21 53
#define COLOR_22 54
#define COLOR_23 55
#define COLOR_24 56
#define COLOR_25 57
#define COLOR_26 58
#define COLOR_27 59
#define COLOR_28 60
#define COLOR_29 61
#define COLOR_30 62
#define COLOR_31 63

/* --- items that are not blocks (survival, 64+) -------------------------- */
#define ITEM_FIRST        64
#define ITEM_STICK        64
#define ITEM_COAL         65
#define ITEM_IRON_INGOT   66
#define ITEM_APPLE        67
#define ITEM_GRAIN        68
#define ITEM_BREAD        69
#define ITEM_WOOD_PICK    70    /* tools: tier * 3 + kind, see survival.cpp */
#define ITEM_WOOD_AXE     71
#define ITEM_WOOD_SHOVEL  72
#define ITEM_STONE_PICK   73
#define ITEM_STONE_AXE    74
#define ITEM_STONE_SHOVEL 75
#define ITEM_IRON_PICK    76
#define ITEM_IRON_AXE     77
#define ITEM_IRON_SHOVEL  78
#define ITEM_WOOD_SWORD   79
#define ITEM_STONE_SWORD  80
#define ITEM_IRON_SWORD   81
#define ITEM_RAW_MEAT     82
#define ITEM_COOKED_MEAT  83
#define ITEM_WOOL         84
#define ITEM_FEATHER      85
#define ITEM_CLOTH        86
#define ITEM_SILK         87
#define ITEM_DOOR         88    /* 88 and later: see item_places()         */
#define ITEM_FENCE        89
#define ITEM_GATE         90
#define ITEM_BEDROLL      91
#define ITEM_SEEDS        92
#define ITEM_SAPLING      93
#define ITEM_BUCKET       94
#define ITEM_WATER_BUCKET 95
#define ITEM_BOW          96
#define ITEM_ARROW        97
#define ITEM_BANDAGE      98
#define ITEM_LIMIT        99    /* one past the last item id                */

/* --- blocks that only exist in the world (128+) --------------------------
   These never appear in the inventory.  item_places() and Surv_BlockBroken()
   translate between them and the items above.                             */
#define WATER         128       /* still water: never runs dry             */
#define WATER_FLOW    129       /* 129-133: 1 to 5 blocks from its source  */
#define WATER_LAST    133
#define DOOR          136       /* 136-143: add the bits below             */
#define DOOR_UPPER    1
#define DOOR_ALONG_Z  2         /* closed panel runs along Z, not X        */
#define DOOR_OPEN     4
#define GATE          144       /* 144-147                                 */
#define GATE_ALONG_Z  1
#define GATE_OPEN     2
#define FENCE         148
#define BEDROLL       149
#define SAPLING       150
#define CROP          151       /* 151-154: four stages, the last is ripe  */
#define CROP_RIPE     154
#define LEAVES_PLACED 155       /* put there by a player: does not decay   */

/* --- atlas tiles used by the HUD ---------------------------------------- */
#define TILE_ITEM_FIRST   80    /* icons of ITEM_FIRST to ITEM_IRON_SHOVEL  */
#define TILE_ITEM_MORE    104   /* icons of ITEM_WOOD_SWORD and later       */
#define TILE_HEART        96    /* 96 full, 97 half, 98 empty               */
#define TILE_FOOD         99    /* 99 full, 100 half, 101 empty             */

/* --- global tables ------------------------------------------------------ */
extern const int items[];       /* buildable item list                      */
extern const int item_count;    /* number of entries in items[]             */
extern const int blocks[256][6];/* w -> (left,right,top,bottom,front,back)  */
extern const int plants[256];   /* w -> atlas tile index for billboard      */

#ifdef __cplusplus
extern "C" {
#endif

    int is_plant(int w);
    int is_obstacle(int w);
    int is_transparent(int w);
    int is_destructable(int w);
    int is_water(int w);
    int is_door(int w);
    int is_gate(int w);
    int is_crop(int w);
    int is_shape(int w);        /* drawn from boxes, see shape.h           */
    int plant_tile(int w);
    int item_places(int id);    /* block that an inventory item becomes, or
                                   EMPTY if it is not placed               */
    int item_tile(int id);      /* flat icon tile, or -1 for cubes         */

#ifdef __cplusplus
}
#endif

#endif /* _item_h_ */
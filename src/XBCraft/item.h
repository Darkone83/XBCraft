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
#define LUMINITE_ORE   29   /* glows a little                              */
#define LUMINITE_BRICK 30   /* glows                                       */
#define LANTERN        31   /* stands on the floor; see LANTERN_HANGING    */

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
#define ITEM_RAW_LUMINITE 99
#define ITEM_LUMINITE     100
#define ITEM_HAMMER       101   /* sounding hammer                         */
#define ITEM_KNUCKLE      102
#define ITEM_PINE_LOG     103   /* 103 to 106 are cubes: see item_places() */
#define ITEM_BIRCH_LOG    104
#define ITEM_MOSSY_STONE  105
#define ITEM_MOSSY_COBBLE 106
#define ITEM_PINE_SAPLING 107
#define ITEM_BIRCH_SAPLING 108
#define ITEM_BERRIES      109
#define ITEM_MUSHROOM     110
#define ITEM_GLOWCAP      111
#define ITEM_REEDS        112
#define ITEM_MOSS         113
#define ITEM_POULTICE     114
#define ITEM_STEW         115
#define ITEM_FERN         116
#define ITEM_CHARCOAL     117   /* two do the work of one coal             */
#define ITEM_LIMIT        118   /* one past the last id of this group.  120
                                   and up are goal flags in survival.cpp.
                                   More items follow at HOME_FIRST         */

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
#define LANTERN_HANGING 156     /* under a ceiling                         */
#define CHEST_LOOT    157       /* in ruins: filled when first opened      */
#define PINE_WOOD     158
#define BIRCH_WOOD    159
#define PINE_LEAVES   160
#define BIRCH_LEAVES  161
#define MOSSY_STONE   162
#define MOSSY_COBBLE  163
#define PINE_SAPLING  164
#define BIRCH_SAPLING 165
#define BERRY_BUSH    166       /* ripe                                    */
#define BERRY_BARE    167       /* picked; grows back                      */
#define REEDS         168
#define FERN          169
#define MUSHROOM      170
#define GLOWCAP       171       /* glows a little                          */

/* --- home and farm (172 and later) ---------------------------------------
   These ids mean the same in the world and in the inventory.  Blocks with
   several ids, one for each direction or state, are carried as the first of
   them: see item_base().                                                   */
#define HOME_FIRST    172
#define SLAB          172       /* 172-176: one for each MATERIAL_*        */
#define STAIRS        177       /* 177-196: MATERIAL_* * 4 + side          */
#define MATERIAL_PLANK   0
#define MATERIAL_COBBLE  1
#define MATERIAL_STONE   2
#define MATERIAL_BRICK   3
#define MATERIAL_THATCH  4
#define MATERIALS        5
/* Sides, as in Shape_Boxes(): 0 is -X, 1 is +X, 2 is -Z, and 3 is +Z.  The
   high half of stairs, the back of a chair, and shutters are there.        */
#define TABLE         197
#define CHAIR         198       /* 198-201: + side                         */
#define SHUTTER       202       /* 202-209: + side, + 4 if open            */
#define SHUTTER_OPEN  4
#define RUG           210       /* 210-213: red, blue, green, white        */
#define BOOKSHELF     214
#define PANEL         215       /* carved wood                             */
#define HAY           216
#define THATCH        217
#define CAMPFIRE      218       /* lit                                     */
#define CAMPFIRE_OUT  219
#define COMPOST       220       /* crops on it grow faster                 */
#define CARROTS       221       /* 221-223: three stages, the last is ripe */
#define POTATOES      224       /* 224-226                                 */
#define WORLD_LIMIT   227
#define ITEM_SHEARS        227
#define ITEM_EGG           228
#define ITEM_MILK          229  /* in a bucket                             */
#define ITEM_CARROT        230
#define ITEM_POTATO        231
#define ITEM_BAKED_POTATO  232
#define ITEM_VEG_STEW      233
#define HOME_LIMIT    234
/* Furnaces and chests keep the direction that they were built in.  FURNACE
   and CHEST themselves have their front at -Z.  These are the other three:
   front at -X, +X, and +Z.  World only.                                    */
#define FURNACE_TURNED 234      /* 234-236                                 */
#define CHEST_TURNED   237      /* 237-239                                 */
#define CAMPFIRE_LOW   240      /* low on fuel, or in the rain              */

/* --- forgotten lands: both in the world and in the inventory ------------- */
#define LAND_FIRST     241
#define SANDSTONE      241
#define CARVED_SANDSTONE 242
#define CLAY           243
#define CACTUS         244
#define MUD            245
#define SLATE          246
#define DEAD_BUSH      247
#define HEATHER        248
#define CATTAIL        249
#define DRY_GRASS      250
#define LILY           251      /* lies on the water below it               */
#define VINES          252      /* hang from the block above                */
#define MARSH_MUSHROOM 253
#define STATUE         254      /* the base of a sentinel.  World only.  255
                                   is taken: see ID_FLOOR in chunks.cpp     */
#define LILY_FLOWER    134      /* LILY in flower.  World only              */

/* --- items from 256 on ----------------------------------------------------
   Items that are never a block do not need to fit in a byte                */
#define ITEM_WIDE      256
#define ITEM_HELMET    256      /* iron armor, head to foot                */
#define ITEM_CHESTPLATE 257
#define ITEM_LEGGINGS  258
#define ITEM_BOOTS     259
#define ITEM_COMPASS   260
#define ITEM_PAGE      261      /* of a journal: marks a ruin on the map    */
#define ITEM_FEATHER_CHARM 262  /* relics: they work while they are carried */
#define ITEM_EMBER     263
#define ITEM_BELL      264
#define ITEM_TOP       265      /* one past the last id of this group      */

/* --- blocks from 512 on ----------------------------------------------------
   The grid of a chunk has one byte for a block.  These do not fit in it, so
   each chunk has a table of the ones that it uses: see grid.h.  They mean the
   same in the world and in the inventory.                                  */
#define BLOCK_WIDE     512
#define PINE_PLANK     512      /* 512-527: tile TILE_WIDE + id - 512       */
#define BIRCH_PLANK    513
#define BOG_PLANK      514
#define TIMBER_FRAME   515
#define PLASTER        516
#define CLAY_TILES     517
#define SLATE_TILES    518
#define MUD_BRICK      519
#define SLATE_BRICK    520
#define SANDSTONE_BRICK 521
#define POLISHED_STONE 522
#define COBBLE_PATH    523
#define REED_MAT       524
#define IRON_PLATE     525
#define IRON_GRATE     526
#define CHECKER_FLOOR  527
#define BLACK_BRICK    528      /* 528-542: the lost builders               */
#define BLACK_CRACKED  529
#define BLACK_MOSSY    530
#define BLACK_STONE    531
#define BLACK_PILLAR   532
#define BLACK_CARVED   533
#define BLACK_RUNES    534      /* the carved lines glow                    */
#define BRONZE_PLATE   535
#define BRONZE_LATTICE 536
#define SEALED_DOOR    537
#define WOKEN_DOOR     538      /* its lock glows                           */
#define CRYSTAL        539      /* glows                                    */
#define INLAID_FLOOR   540
#define STONE_FACE     544      /* 544-547: + side of the front, where the
                                   first is at -Z: see block_front()        */
#define WOKEN_FACE     548      /* 548-551                                  */
#define TULIPS         552      /* 552-559: wild plants                     */
#define DAISIES        553
#define TALL_SUNFLOWER 554
#define FROND          555
#define CLOVER         556
#define THISTLE        557
#define BLUEBELLS      558
#define BAMBOO         559      /* stands on itself                         */
#define POT            560      /* 560-567: decorations                     */
#define POT_SPROUT     561
#define POT_FLOWER     562
#define VASE           563
#define CANDLES        564      /* glow                                     */
#define BONES          565
#define CHAIN          566      /* hangs from the block above               */
#define COBWEB         567      /* 567-570: + side of the wall that it is on */
#define FURNACE_LIT    572      /* 572-575: + front, as STONE_FACE.  World
                                   only                                     */
#define SLAB_WIDE      576      /* 576-585: materials from MATERIALS on     */
#define STAIRS_WIDE    592      /* 592-631: the same, * 4 + side            */
#define ID_TOP         640      /* one past the last id of all              */

/* More materials for slabs and stairs.  block_material() knows all of them  */
#define MATERIAL_PINE       5
#define MATERIAL_BIRCH      6
#define MATERIAL_BOG        7
#define MATERIAL_CLAY_TILES 8
#define MATERIAL_SLATE_TILES 9
#define MATERIAL_MUD_BRICK  10
#define MATERIAL_SLATE_BRICK 11
#define MATERIAL_SANDSTONE  12
#define MATERIAL_POLISHED   13
#define MATERIAL_BLACK      14
#define MATERIAL_COUNT      15
#define SLAB_OF(m)   ((m) < MATERIALS ? SLAB + (m) : SLAB_WIDE + (m) - MATERIALS)
#define STAIRS_OF(m) ((m) < MATERIALS ? STAIRS + (m) * 4 : STAIRS_WIDE + ((m) - MATERIALS) * 4)

/* --- atlas tiles used by the HUD ---------------------------------------- */
#define TILE_ITEM_FIRST   80    /* icons of ITEM_FIRST to ITEM_IRON_SHOVEL  */
#define TILE_ITEM_MORE    104   /* icons of ITEM_WOOD_SWORD and later       */
#define TILE_WIDE         256   /* the second set starts here               */
#define TILE_CITY         272
#define TILE_PLANTS       288
#define TILE_FURNACE_COLD 304
#define TILES             512
#define TILE_FLIP      0x8000   /* for make_box(): mirror it                */
#define TILE_LANTERN      128
#define TILE_ARMOR        162   /* icons of ITEM_HELMET and later           */
#define TILE_COMPASS      169   /* icons of ITEM_COMPASS and later          */
#define TILE_SHIELD       166   /* 166 full, 167 half, 168 empty            */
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
    int is_log(int w);              /* trunks of all trees                     */
    int is_leaves(int w);
    int is_sapling(int w);
    int is_wild(int w);             /* plants that the Plants setting hides    */
    int is_water(int w);
    int is_door(int w);
    int is_gate(int w);
    int is_crop(int w);
    int is_item(int id);        /* 1 for everything that can be carried    */
    int item_base(int w);       /* the item for a block from HOME_FIRST on */
    int block_kind(int w);      /* FURNACE or CHEST for turned ones, or w  */
    int block_front(int w);     /* side of the front of these two          */
    int furnace_lit(int w, int lit);    /* the same furnace, burning or not */
    int block_turned(int w, int side);  /* w with its front at that side   */
    int is_campfire(int w);     /* burning or not                         */
    int is_burning(int w);
    int is_glowing(int w);      /* its texture is always fully lit, as a
                                   block, in the hand, and as a drop       */
    int is_lily(int w);
    int is_slab(int w);
    int is_stairs(int w);
    int block_material(int w);  /* MATERIAL_* of a slab or stairs          */
    int stairs_side(int w);     /* 0 to 3, or the back of a chair          */
    int material_block(int m);  /* the full block                          */
    int is_lattice(int w);      /* one pane with its neighbours, as glass  */
    int is_pot(int w);          /* stands on any block: pots to bones      */
    int is_partial(int w);      /* in the way, but not as a full cube: see
                                   Shape_Solid()                           */
    int is_shutter(int w);
    int crop_ripe(int w);       /* the last stage of a crop, or 0          */
    int is_soil(int w);         /* crops and saplings grow on it           */
    int is_shape(int w);        /* drawn from boxes, see shape.h           */
    int plant_tile(int w);
    int item_places(int id);    /* block that an inventory item becomes, or
                                   EMPTY if it is not placed               */
    int item_tile(int id);      /* flat icon tile, or -1 for cubes         */

#ifdef __cplusplus
}
#endif

#endif /* _item_h_ */
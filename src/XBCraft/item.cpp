/*---------------------------------------------------------------------------
    CraftXB - item.c
    Block type tables and property query functions.
    No changes from original Craft -- pure data, no C99 issues.
---------------------------------------------------------------------------*/

#include "item.h"
#include "util.h"

/* Buildable items exposed in the player's hotbar */
extern const int items[] = {
    GRASS, SAND, STONE, BRICK, WOOD, CEMENT, DIRT, PLANK,
    SNOW, GLASS, COBBLE, LIGHT_STONE, DARK_STONE, CHEST, LEAVES,
    TALL_GRASS, YELLOW_FLOWER, RED_FLOWER, PURPLE_FLOWER,
    SUN_FLOWER, WHITE_FLOWER, BLUE_FLOWER,
    TORCH, LANTERN, LUMINITE_BRICK, LUMINITE_ORE, WORKBENCH, FURNACE, ITEM_DOOR, ITEM_FENCE, ITEM_GATE,
    ITEM_BUCKET, ITEM_WATER_BUCKET, ITEM_SAPLING, ITEM_SEEDS, ITEM_BEDROLL,
    ITEM_PINE_LOG, ITEM_BIRCH_LOG, ITEM_MOSSY_STONE, ITEM_MOSSY_COBBLE,
    ITEM_PINE_SAPLING, ITEM_BIRCH_SAPLING, ITEM_FERN, ITEM_REEDS,
    ITEM_MUSHROOM, ITEM_GLOWCAP,
    SLAB, SLAB + 1, SLAB + 2, SLAB + 3, SLAB + 4,
    STAIRS, STAIRS + 4, STAIRS + 8, STAIRS + 12, STAIRS + 16,
    TABLE, CHAIR, SHUTTER, BOOKSHELF, PANEL, RUG, RUG + 1, RUG + 2, RUG + 3,
    HAY, THATCH, CAMPFIRE, COMPOST, ITEM_CARROT, ITEM_POTATO,
    SANDSTONE, CARVED_SANDSTONE, CLAY, MUD, SLATE, CACTUS,
    DEAD_BUSH, DRY_GRASS, HEATHER, CATTAIL, LILY, VINES, MARSH_MUSHROOM,
    PINE_PLANK, BIRCH_PLANK, BOG_PLANK, TIMBER_FRAME, PLASTER, CLAY_TILES,
    SLATE_TILES, MUD_BRICK, SLATE_BRICK, SANDSTONE_BRICK, POLISHED_STONE,
    COBBLE_PATH, REED_MAT, IRON_PLATE, IRON_GRATE, CHECKER_FLOOR,
    SLAB_WIDE, SLAB_WIDE + 1, SLAB_WIDE + 2, SLAB_WIDE + 3, SLAB_WIDE + 4,
    SLAB_WIDE + 5, SLAB_WIDE + 6, SLAB_WIDE + 7, SLAB_WIDE + 8, SLAB_WIDE + 9,
    STAIRS_WIDE, STAIRS_WIDE + 4, STAIRS_WIDE + 8, STAIRS_WIDE + 12,
    STAIRS_WIDE + 16, STAIRS_WIDE + 20, STAIRS_WIDE + 24, STAIRS_WIDE + 28,
    STAIRS_WIDE + 32, STAIRS_WIDE + 36,
    BLACK_BRICK, BLACK_CRACKED, BLACK_MOSSY, BLACK_STONE, BLACK_PILLAR,
    BLACK_CARVED, BLACK_RUNES, BRONZE_PLATE, BRONZE_LATTICE, SEALED_DOOR,
    WOKEN_DOOR, STONE_FACE, WOKEN_FACE, CRYSTAL, INLAID_FLOOR,
    TULIPS, DAISIES, TALL_SUNFLOWER, FROND, CLOVER, THISTLE, BLUEBELLS, BAMBOO,
    POT, POT_SPROUT, POT_FLOWER, VASE, CANDLES, BONES, CHAIN, COBWEB,
    COLOR_00, COLOR_01, COLOR_02, COLOR_03, COLOR_04, COLOR_05,
    COLOR_06, COLOR_07, COLOR_08, COLOR_09, COLOR_10, COLOR_11,
    COLOR_12, COLOR_13, COLOR_14, COLOR_15, COLOR_16, COLOR_17,
    COLOR_18, COLOR_19, COLOR_20, COLOR_21, COLOR_22, COLOR_23,
    COLOR_24, COLOR_25, COLOR_26, COLOR_27, COLOR_28, COLOR_29,
    COLOR_30, COLOR_31
};

extern const int item_count = sizeof(items) / sizeof(int);

/* Per-block atlas tile indices: w -> (left, right, top, bottom, front, back)
   Entries 64-255 are zero-initialised (C partial aggregate init).          */
extern const int blocks[256][6] = {
    {  0,  0,  0,  0,  0,  0}, /*  0 - empty        */
    { 16, 16, 32,  0, 16, 16}, /*  1 - grass        */
    {  1,  1,  1,  1,  1,  1}, /*  2 - sand  (tile 1 = sandy tan, flip-mapped)    */
    {  2,  2,  2,  2,  2,  2}, /*  3 - stone (tile 2 = gray, flip-mapped)         */
    {  3,  3,  3,  3,  3,  3}, /*  4 - brick        */
    { 20, 20, 36,  4, 20, 20}, /*  5 - wood         */
    {  5,  5,  5,  5,  5,  5}, /*  6 - cement       */
    {  6,  6,  6,  6,  6,  6}, /*  7 - dirt         */
    {  7,  7,  7,  7,  7,  7}, /*  8 - plank        */
    { 24, 24, 40,  8, 24, 24}, /*  9 - snow         */
    {  9,  9,  9,  9,  9,  9}, /* 10 - glass        */
    { 10, 10, 10, 10, 10, 10}, /* 11 - cobble       */
    { 11, 11, 11, 11, 11, 11}, /* 12 - light stone  */
    { 12, 12, 12, 12, 12, 12}, /* 13 - dark stone   */
    { 13, 13, 13, 13, 13, 13}, /* 14 - chest        */
    { 14, 14, 14, 14, 14, 14}, /* 15 - leaves       */
    { 15, 15, 15, 15, 15, 15}, /* 16 - cloud        */
    {  0,  0,  0,  0,  0,  0}, /* 17 - tall grass   (plant, no cube faces) */
    {  0,  0,  0,  0,  0,  0}, /* 18 - yellow flower */
    {  0,  0,  0,  0,  0,  0}, /* 19 - red flower   */
    {  0,  0,  0,  0,  0,  0}, /* 20 - purple flower */
    {  0,  0,  0,  0,  0,  0}, /* 21 - sun flower   */
    {  0,  0,  0,  0,  0,  0}, /* 22 - white flower */
    {  0,  0,  0,  0,  0,  0}, /* 23 - blue flower  */
    { 64, 64, 64, 64, 64, 64}, /* 24 - coal ore     */
    { 65, 65, 65, 65, 65, 65}, /* 25 - iron ore     */
    { 67, 67, 66,  7, 67, 67}, /* 26 - workbench    */
    { 69, 69, 70, 70, 68, 69}, /* 27 - furnace      */
    {  0,  0,  0,  0,  0,  0}, /* 28 - torch        (plant, no cube faces) */
    { 17, 17, 17, 17, 17, 17}, /* 29 - luminite ore */
    { 18, 18, 18, 18, 18, 18}, /* 30 - luminite brick */
    /* 31 - lantern: see shape.cpp */
    {  0,  0,  0,  0,  0,  0},
    /* 32-63: colour blocks */
    {176,176,176,176,176,176}, {177,177,177,177,177,177},
    {178,178,178,178,178,178}, {179,179,179,179,179,179},
    {180,180,180,180,180,180}, {181,181,181,181,181,181},
    {182,182,182,182,182,182}, {183,183,183,183,183,183},
    {184,184,184,184,184,184}, {185,185,185,185,185,185},
    {186,186,186,186,186,186}, {187,187,187,187,187,187},
    {188,188,188,188,188,188}, {189,189,189,189,189,189},
    {190,190,190,190,190,190}, {191,191,191,191,191,191},
    {192,192,192,192,192,192}, {193,193,193,193,193,193},
    {194,194,194,194,194,194}, {195,195,195,195,195,195},
    {196,196,196,196,196,196}, {197,197,197,197,197,197},
    {198,198,198,198,198,198}, {199,199,199,199,199,199},
    {200,200,200,200,200,200}, {201,201,201,201,201,201},
    {202,202,202,202,202,202}, {203,203,203,203,203,203},
    {204,204,204,204,204,204}, {205,205,205,205,205,205},
    {206,206,206,206,206,206}, {207,207,207,207,207,207},
    /* 64-255: zero-initialised by C partial aggregate init */
};

/* Per-plant atlas tile indices: w -> tile (billboard face texture).
   Entries 24-255 are zero-initialised.                                     */
extern const int plants[256] = {
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, /* 0-16  */
    48, /* 17 - tall grass   */
    49, /* 18 - yellow flower */
    50, /* 19 - red flower   */
    51, /* 20 - purple flower */
    52, /* 21 - sun flower   */
    53, /* 22 - white flower */
    54, /* 23 - blue flower  */
    0, 0, 0, 0,
    71  /* 28 - torch        */
    /* 29-255: zero-initialised */
};

int is_plant(int w)
{
    switch (w)
    {
    case TALL_GRASS:
    case YELLOW_FLOWER:
    case RED_FLOWER:
    case PURPLE_FLOWER:
    case SUN_FLOWER:
    case WHITE_FLOWER:
    case BLUE_FLOWER:
    case TORCH:
    case SAPLING:
    case CROP: case CROP + 1: case CROP + 2: case CROP_RIPE:
    case PINE_SAPLING: case BIRCH_SAPLING: case BERRY_BUSH: case BERRY_BARE:
    case REEDS: case FERN: case MUSHROOM: case GLOWCAP:
        return 1;
    default:
        return (w >= CARROTS && w < POTATOES + 3) ||
            (w >= DEAD_BUSH && w <= DRY_GRASS) || w == VINES || w == MARSH_MUSHROOM ||
            (w >= TULIPS && w <= CHAIN);
    }
}

int is_obstacle(int w)
{
    w = ABS(w);
    if (is_plant(w) || is_water(w) || w == BEDROLL || w == LANTERN || w == LANTERN_HANGING ||
        (w >= RUG && w < RUG + 4) || is_campfire(w) || is_lily(w) || (w >= COBWEB && w < COBWEB + 4))
        return 0;
    if (is_shutter(w)) return w < SHUTTER + SHUTTER_OPEN;
    if (is_door(w)) return !(w & DOOR_OPEN);
    if (is_gate(w)) return !(w & GATE_OPEN);
    switch (w)
    {
    case EMPTY:
    case CLOUD:
        return 0;
    default:
        return 1;
    }
}

int is_transparent(int w)
{
    if (w == EMPTY)
        return 1;
    w = ABS(w);
    if (is_plant(w) || is_water(w) || is_shape(w))
        return 1;
    switch (w)
    {
    case EMPTY:
    case GLASS:
    case LEAVES: case LEAVES_PLACED: case PINE_LEAVES: case BIRCH_LEAVES:
    case IRON_GRATE: case BRONZE_LATTICE:
        return 1;
    default:
        return 0;
    }
}

int is_destructable(int w)
{
    if (is_water(w)) return 0;
    switch (w)
    {
    case EMPTY:
    case CLOUD:
        return 0;
    default:
        return 1;
    }
}

int is_log(int w)     { return w == WOOD || w == PINE_WOOD || w == BIRCH_WOOD; }
int is_sapling(int w) { return w == SAPLING || w == PINE_SAPLING || w == BIRCH_SAPLING; }

int is_leaves(int w)
{
    return w == LEAVES || w == LEAVES_PLACED || w == PINE_LEAVES || w == BIRCH_LEAVES;
}

int is_wild(int w)
{
    return (w >= TALL_GRASS && w <= BLUE_FLOWER) || (w >= BERRY_BUSH && w <= GLOWCAP) ||
        (w >= DEAD_BUSH && w <= MARSH_MUSHROOM) || w == LILY_FLOWER ||
        (w >= TULIPS && w <= BAMBOO);
}

int block_kind(int w)
{
    if (w >= FURNACE_TURNED && w < FURNACE_TURNED + 3) return FURNACE;
    if (w >= FURNACE_LIT && w < FURNACE_LIT + 4) return FURNACE;
    if (w >= CHEST_TURNED && w < CHEST_TURNED + 3) return CHEST;
    return w;
}

int block_front(int w)
{
    int i = w >= CHEST_TURNED ? w - CHEST_TURNED : w - FURNACE_TURNED;
    if ((w >= STONE_FACE && w < WOKEN_FACE + 4) || (w >= FURNACE_LIT && w < FURNACE_LIT + 4))
        return (w & 3) ^ 2;
    if (w < FURNACE_TURNED || i > 2) return 2;
    return i == 2 ? 3 : i;
}

int furnace_lit(int w, int lit)
{
    return lit ? FURNACE_LIT + (block_front(w) ^ 2) : block_turned(FURNACE, block_front(w));
}

int block_turned(int w, int side)
{
    if (w == STONE_FACE || w == WOKEN_FACE) return w + (side ^ 2);
    if (side == 2) return w;
    return (w == CHEST ? CHEST_TURNED : FURNACE_TURNED) + (side == 3 ? 2 : side);
}

int is_campfire(int w) { return w == CAMPFIRE || w == CAMPFIRE_OUT || w == CAMPFIRE_LOW; }
int is_glowing(int w)
{
    return w == LUMINITE_ORE || w == LUMINITE_BRICK || w == LANTERN || w == LANTERN_HANGING ||
        w == CRYSTAL || w == BLACK_RUNES || w == TORCH || w == GLOWCAP || w == CANDLES;
}

int is_burning(int w)  { return w == CAMPFIRE || w == CAMPFIRE_LOW; }
int is_lily(int w)     { return w == LILY || w == LILY_FLOWER; }
int is_slab(int w)
{
    return (w >= SLAB && w < SLAB + MATERIALS) ||
        (w >= SLAB_WIDE && w < SLAB_WIDE + MATERIAL_COUNT - MATERIALS);
}

int is_stairs(int w)
{
    return (w >= STAIRS && w < STAIRS + MATERIALS * 4) ||
        (w >= STAIRS_WIDE && w < STAIRS_WIDE + (MATERIAL_COUNT - MATERIALS) * 4);
}

int block_material(int w)
{
    if (w >= STAIRS_WIDE) return MATERIALS + (w - STAIRS_WIDE) / 4;
    if (w >= SLAB_WIDE) return MATERIALS + w - SLAB_WIDE;
    return w >= STAIRS ? (w - STAIRS) / 4 : w - SLAB;
}

int stairs_side(int w)
{
    return w >= STAIRS_WIDE ? (w - STAIRS_WIDE) & 3 : w >= CHAIR ? w - CHAIR : (w - STAIRS) & 3;
}

int material_block(int m)
{
    static const short whole[MATERIAL_COUNT] = {
        PLANK, COBBLE, STONE, BRICK, THATCH, PINE_PLANK, BIRCH_PLANK, BOG_PLANK,
        CLAY_TILES, SLATE_TILES, MUD_BRICK, SLATE_BRICK, SANDSTONE_BRICK,
        POLISHED_STONE, BLACK_BRICK
    };
    return whole[m];
}

int is_lattice(int w) { return w == GLASS || w == IRON_GRATE || w == BRONZE_LATTICE; }
int is_pot(int w)     { return w >= POT && w <= BONES; }

int is_shutter(int w) { return w >= SHUTTER && w < SHUTTER + 8; }
int is_soil(int w)    { return w == GRASS || w == DIRT || w == COMPOST || w == MUD; }

int is_partial(int w)
{
    return is_slab(w) || is_stairs(w) || (w >= CHAIR && w < CHAIR + 4) ||
        (w >= SHUTTER && w < SHUTTER + SHUTTER_OPEN) || w == CACTUS;
}

int item_base(int w)
{
    w = block_kind(w);
    if (is_stairs(w)) return w - stairs_side(w);
    if (w >= STONE_FACE && w < WOKEN_FACE + 4) return w & ~3;
    if (w >= COBWEB && w < COBWEB + 4) return COBWEB;
    if (w >= CHAIR && w < CHAIR + 4) return CHAIR;
    if (is_shutter(w)) return SHUTTER;
    if (is_campfire(w)) return CAMPFIRE;
    if (w == LILY_FLOWER) return LILY;
    if (w == STATUE) return CARVED_SANDSTONE;
    if (w >= CARROTS && w < CARROTS + 3) return ITEM_CARROT;
    if (w >= POTATOES && w < POTATOES + 3) return ITEM_POTATO;
    return w;
}

int is_item(int id)
{
    if (id >= BLOCK_WIDE)
        return (id <= INLAID_FLOOR || (id >= STONE_FACE && id < COBWEB + 4) ||
            is_slab(id) || is_stairs(id)) && item_base(id) == id;
    if (id >= ITEM_WIDE) return id < ITEM_TOP;
    if (id >= HOME_FIRST)
        return (id < HOME_LIMIT || (id >= LAND_FIRST && id < STATUE)) && item_base(id) == id;
    return id > 0 && id < ITEM_LIMIT;
}

int item_tile(int id)
{
    if (id >= BLOCK_WIDE)
        return id >= TULIPS && id <= COBWEB ? plant_tile(id) : -1;
    if (id >= ITEM_COMPASS) return TILE_COMPASS + (id - ITEM_COMPASS);
    if (id >= ITEM_WIDE) return TILE_ARMOR + (id - ITEM_WIDE);
    if (id == LILY) return 219;
    if (id >= LAND_FIRST) return is_plant(id) ? plant_tile(id) : -1;
    if (id >= HOME_FIRST)
    {
        switch (id)
        {
        case CAMPFIRE: return 149;
        case TABLE:    return 150;
        case CHAIR:    return 151;
        case SHUTTER:  return 152;
        case COMPOST:  return 156;
        case ITEM_SHEARS: case ITEM_EGG: case ITEM_MILK:
            return 153 + (id - ITEM_SHEARS);
        case ITEM_CARROT: case ITEM_POTATO: case ITEM_BAKED_POTATO: case ITEM_VEG_STEW:
            return 157 + (id - ITEM_CARROT);
        }
        return -1;
    }
    /* Icons of ITEM_PINE_LOG and later.  -1 is drawn as a cube             */
    static const short late[ITEM_LIMIT - ITEM_PINE_LOG] = {
        -1, -1, -1, -1, 39, 41, 42, 37, 38, 45, 46, 43, 44, 35,
        TILE_ITEM_FIRST + (ITEM_COAL - ITEM_FIRST)      /* charcoal: as coal */
    };
    if (id >= ITEM_PINE_LOG)   return id < ITEM_LIMIT ? late[id - ITEM_PINE_LOG] : -1;
    if (id == LANTERN)         return TILE_LANTERN;
    if (id >= ITEM_WOOD_SWORD) return TILE_ITEM_MORE + (id - ITEM_WOOD_SWORD);
    if (id >= ITEM_FIRST)      return TILE_ITEM_FIRST + (id - ITEM_FIRST);
    if (is_plant(id))          return plant_tile(id);
    return -1;
}

int is_water(int w) { return w >= WATER && w <= WATER_LAST; }
int is_door(int w)  { return w >= DOOR && w < DOOR + 8; }
int is_gate(int w)  { return w >= GATE && w < GATE + 4; }
int is_crop(int w)  { return crop_ripe(w) != 0; }

int crop_ripe(int w)
{
    if (w >= CROP && w <= CROP_RIPE) return CROP_RIPE;
    if (w >= CARROTS && w < CARROTS + 3) return CARROTS + 2;
    if (w >= POTATOES && w < POTATOES + 3) return POTATOES + 2;
    return 0;
}

int is_shape(int w)
{
    return is_door(w) || is_gate(w) || w == FENCE || w == BEDROLL ||
        w == LANTERN || w == LANTERN_HANGING || (w >= SLAB && w < BOOKSHELF) ||
        is_campfire(w) || w == CACTUS || is_lily(w) ||
        (w >= COBWEB && w < COBWEB + 4) || (w >= BLOCK_WIDE && (is_slab(w) || is_stairs(w)));
}

int plant_tile(int w)
{
    switch (w)
    {
    case SAPLING:   return 118;
    case CROP:      return 77;
    case CROP + 1:  return 78;
    case CROP + 2:  return 79;
    case CROP_RIPE: return 95;
    case BERRY_BUSH: return 31;
    case BERRY_BARE: return 33;
    case REEDS:     return 34;
    case FERN:      return 35;
    case MUSHROOM:  return 37;
    case GLOWCAP:   return 38;
    case PINE_SAPLING:  return 39;
    case BIRCH_SAPLING: return 41;
    }
    if (w >= CARROTS && w < POTATOES + 3) return 141 + (w - CARROTS);
    if (w >= DEAD_BUSH && w <= DRY_GRASS) return 215 + (w - DEAD_BUSH);
    if (w == CHAIN) return TILE_PLANTS + 15;
    if (w == COBWEB) return TILE_PLANTS + 14;
    if (w >= TULIPS) return TILE_PLANTS + (w - TULIPS);
    if (w == VINES) return 221;
    if (w == MARSH_MUSHROOM) return 222;
    return plants[w];
}

int item_places(int id)
{
    switch (id)
    {
    case ITEM_DOOR:    return DOOR;
    case ITEM_FENCE:   return FENCE;
    case ITEM_GATE:    return GATE;
    case ITEM_BEDROLL: return BEDROLL;
    case ITEM_SEEDS:   return CROP;
    case ITEM_SAPLING: return SAPLING;
    case ITEM_PINE_LOG:      return PINE_WOOD;
    case ITEM_BIRCH_LOG:     return BIRCH_WOOD;
    case ITEM_MOSSY_STONE:   return MOSSY_STONE;
    case ITEM_MOSSY_COBBLE:  return MOSSY_COBBLE;
    case ITEM_PINE_SAPLING:  return PINE_SAPLING;
    case ITEM_BIRCH_SAPLING: return BIRCH_SAPLING;
    case ITEM_MUSHROOM:      return MUSHROOM;
    case ITEM_GLOWCAP:       return GLOWCAP;
    case ITEM_REEDS:         return REEDS;
    case ITEM_FERN:          return FERN;
    case LEAVES:       return LEAVES_PLACED;
    case CLOUD:        return EMPTY;
    case ITEM_CARROT:  return CARROTS;
    case ITEM_POTATO:  return POTATOES;
    }
    if (id >= BLOCK_WIDE) return is_item(id) ? id : EMPTY;
    if (id >= HOME_FIRST && id < CARROTS) return id;
    if (id >= LAND_FIRST && id < STATUE) return id;
    return id < ITEM_FIRST ? id : EMPTY;
}

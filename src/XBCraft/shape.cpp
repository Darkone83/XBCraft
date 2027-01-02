/*---------------------------------------------------------------------------
    XbCraft - shape.cpp
    Blocks that are not full cubes.  See shape.h.
---------------------------------------------------------------------------*/

#include <xtl.h>
#include <string.h>
#include "cube.h"
#include "item.h"
#include "shape.h"

#define TILE_PLANK       7
#define TILE_DOOR_TOP    73
#define TILE_DOOR_BOTTOM 74
#define TILE_BED_TOP     75
#define TILE_BED_SIDE    76
#define TILE_LAMP_SIDE   19
#define TILE_LAMP_TOP    21
#define TILE_TABLE       133
#define TILE_PANEL       134
#define TILE_SHUTTER     136
#define TILE_THATCH      139
#define TILE_BARK        20
#define TILE_LOG_END     36
#define TILE_EMBERS      18
#define TILE_ASH         12

int Shape_Joins(int w)
{
    if (w == FENCE || is_gate(w)) return 1;
    return is_obstacle(w) && !is_shape(w) && !is_transparent(w);
}

static ShapeBox* Box(ShapeBox* b, int x0, int y0, int z0, int x1, int y1, int z1,
    int faces, int tile)
{
    int i;
    b->lo[0] = (unsigned char)x0; b->hi[0] = (unsigned char)x1;
    b->lo[1] = (unsigned char)y0; b->hi[1] = (unsigned char)y1;
    b->lo[2] = (unsigned char)z0; b->hi[2] = (unsigned char)z1;
    b->faces = (unsigned char)faces;
    for (i = 0; i < 6; i++) b->tile[i] = (unsigned short)tile;
    return b + 1;
}

#define NO_ENDS_X  (FACE_ALL & ~(FACE_LEFT | FACE_RIGHT))
#define NO_ENDS_Z  (FACE_ALL & ~(FACE_FRONT | FACE_BACK))

static ShapeBox* Door(ShapeBox* b, int w)
{
    int       tile = (w & DOOR_UPPER) ? TILE_DOOR_TOP : TILE_DOOR_BOTTOM;
    int       along_z = (w & DOOR_ALONG_Z) != 0;
    int       ends = (w & DOOR_UPPER) ? FACE_ALL & ~FACE_BOTTOM : FACE_ALL & ~FACE_TOP;
    ShapeBox* e;

    if (w & DOOR_OPEN)
    {
        /* Swung against the side of the doorway */
        if (along_z) e = Box(b, 0, 0, 0, 16, 16, 3, ends, tile);
        else         e = Box(b, 0, 0, 0, 3, 16, 16, ends, tile);
    }
    else if (along_z) e = Box(b, 7, 0, 0, 10, 16, 16, ends, tile);
    else              e = Box(b, 0, 0, 7, 16, 16, 10, ends, tile);
    b->tile[2] = b->tile[3] = TILE_PLANK;
    return e;
}

static ShapeBox* Gate(ShapeBox* b, int w)
{
    int y;
    if (w & GATE_ALONG_Z)
    {
        b = Box(b, 7, 3, 0, 9, 16, 2, FACE_ALL, TILE_PLANK);
        b = Box(b, 7, 3, 14, 9, 16, 16, FACE_ALL, TILE_PLANK);
        for (y = 6; y <= 12; y += 6)
        {
            if (w & GATE_OPEN)
            {
                b = Box(b, 9, y, 0, 16, y + 3, 2, FACE_ALL, TILE_PLANK);
                b = Box(b, 9, y, 14, 16, y + 3, 16, FACE_ALL, TILE_PLANK);
            }
            else b = Box(b, 7, y, 2, 9, y + 3, 14, NO_ENDS_Z, TILE_PLANK);
        }
        if (!(w & GATE_OPEN)) b = Box(b, 7, 6, 7, 9, 15, 9, FACE_ALL, TILE_PLANK);
    }
    else
    {
        b = Box(b, 0, 3, 7, 2, 16, 9, FACE_ALL, TILE_PLANK);
        b = Box(b, 14, 3, 7, 16, 16, 9, FACE_ALL, TILE_PLANK);
        for (y = 6; y <= 12; y += 6)
        {
            if (w & GATE_OPEN)
            {
                b = Box(b, 0, y, 9, 2, y + 3, 16, FACE_ALL, TILE_PLANK);
                b = Box(b, 14, y, 9, 16, y + 3, 16, FACE_ALL, TILE_PLANK);
            }
            else b = Box(b, 2, y, 7, 14, y + 3, 9, NO_ENDS_X, TILE_PLANK);
        }
        if (!(w & GATE_OPEN)) b = Box(b, 7, 6, 7, 9, 15, 9, FACE_ALL, TILE_PLANK);
    }
    return b;
}

/* A box that is t thick, against one side of the cell */
static ShapeBox* Against(ShapeBox* b, int side, int t, int y0, int y1,
    int from, int to, int faces, int tile)
{
    switch (side)
    {
    case 0:  return Box(b, 0, y0, from, t, y1, to, faces, tile);
    case 1:  return Box(b, 16 - t, y0, from, 16, y1, to, faces, tile);
    case 2:  return Box(b, from, y0, 0, to, y1, t, faces, tile);
    }
    return Box(b, from, y0, 16 - t, to, y1, 16, faces, tile);
}

static const unsigned char s_rug[4] = { 187, 201, 178, 205 };

static ShapeBox* Home(ShapeBox* b, int w, int joins)
{
    ShapeBox* first = b;
    int side, i;

    if (w == CACTUS)
    {
        b = Box(b, 1, 0, 1, 15, 16, 15, FACE_ALL, 211);
        first->tile[2] = first->tile[3] = 212;
        return b;
    }
    if (w >= COBWEB && w < COBWEB + 4)
    {
        /* It hangs from the wall at one side, and the art has the wall at
           its left                                                         */
        side = w - COBWEB;
        i = (TILE_PLANTS + 14) | (side & 1 ? TILE_FLIP : 0);
        if (side < 2) return Box(b, 0, 0, 8, 16, 16, 8, FACE_FRONT | FACE_BACK, i);
        return Box(b, 8, 0, 0, 8, 16, 16, FACE_LEFT | FACE_RIGHT, i);
    }
    if (w == LILY) return Box(b, 0, 0, 0, 16, 0, 16, FACE_TOP | FACE_BOTTOM, 219);
    if (is_slab(w))
        return Box(b, 0, 0, 0, 16, 8, 16, FACE_ALL, cube_tile(material_block(block_material(w)), 2));
    if (is_stairs(w))
    {
        i = cube_tile(material_block(block_material(w)), 0);
        b = Box(b, 0, 0, 0, 16, 8, 16, FACE_ALL, i);
        return Against(b, stairs_side(w), 8, 8, 16, 0, 16, FACE_ALL & ~FACE_BOTTOM, i);
    }
    if (w == TABLE)
    {
        /* Tables side by side become one, with legs at its corners         */
        b = Box(b, 0, 13, 0, 16, 16, 16, FACE_ALL, TILE_PLANK);
        first->tile[2] = TILE_TABLE;
        for (i = 0; i < 4; i++)
        {
            int x = (i & 1) ? 12 : 1, z = (i & 2) ? 12 : 1;
            if ((joins & ((i & 1) ? 2 : 1)) || (joins & ((i & 2) ? 8 : 4))) continue;
            b = Box(b, x, 0, z, x + 3, 13, z + 3, FACE_ALL & ~(FACE_TOP | FACE_BOTTOM), TILE_PLANK);
        }
        return b;
    }
    if (w >= CHAIR && w < CHAIR + 4)
    {
        b = Box(b, 2, 7, 2, 14, 9, 14, FACE_ALL, TILE_PLANK);
        for (i = 0; i < 4; i++)
        {
            int x = (i & 1) ? 12 : 2, z = (i & 2) ? 12 : 2;
            b = Box(b, x, 0, z, x + 2, 7, z + 2, FACE_ALL & ~(FACE_TOP | FACE_BOTTOM), TILE_PLANK);
        }
        side = w - CHAIR;
        b = Against(b, side, 4, 9, 16, 2, 14, FACE_ALL & ~FACE_BOTTOM, TILE_PANEL);
        /* The back is as thick as the legs */
        if (side < 2) { b[-1].lo[0] = (unsigned char)(side ? 12 : 2); b[-1].hi[0] = (unsigned char)(side ? 14 : 4); }
        else { b[-1].lo[2] = (unsigned char)(side == 3 ? 12 : 2); b[-1].hi[2] = (unsigned char)(side == 3 ? 14 : 4); }
        return b;
    }
    if (is_shutter(w))
    {
        side = (w - SHUTTER) & 3;
        if (!((w - SHUTTER) & SHUTTER_OPEN))
            return Against(b, side, 2, 0, 16, 0, 16, FACE_ALL, TILE_SHUTTER);
        /* Two halves, swung out to the left and right of the window        */
        for (i = 0; i < 2; i++)
        {
            int from = side & 1 ? 8 : 0;
            b = Against(b, side < 2 ? 2 + i : i, 2, 0, 16, from, from + 8, FACE_ALL, TILE_SHUTTER);
        }
        return b;
    }
    if (w >= RUG && w < RUG + 4)
        return Box(b, 0, 0, 0, 16, 1, 16, FACE_ALL & ~FACE_BOTTOM, s_rug[w - RUG]);
    /* Campfire: two logs, two more across them, and the embers             */
    b = Box(b, 1, 0, 3, 15, 3, 6, FACE_ALL, TILE_BARK);
    b = Box(b, 1, 0, 10, 15, 3, 13, FACE_ALL, TILE_BARK);
    b = Box(b, 3, 3, 1, 6, 6, 15, FACE_ALL, TILE_BARK);
    b = Box(b, 10, 3, 1, 13, 6, 15, FACE_ALL, TILE_BARK);
    for (i = 0; i < 2; i++) first[i].tile[0] = first[i].tile[1] = TILE_LOG_END;
    for (i = 2; i < 4; i++) first[i].tile[4] = first[i].tile[5] = TILE_LOG_END;
    return Box(b, 5, 0, 5, 11, 2, 11, FACE_TOP, is_burning(w) ? TILE_EMBERS : TILE_ASH);
}

int Shape_Links(int w, int nb)
{
    return w == FENCE ? Shape_Joins(nb) : nb == w;
}

int Shape_Solid(int w, ShapeBox* out)
{
    ShapeBox* b;
    if (w < CHAIR || w >= CHAIR + 4) return Shape_Boxes(w, 0, out);
    /* The legs do not matter */
    b = Box(out, 2, 0, 2, 14, 9, 14, FACE_ALL, 0);
    b = Against(b, w - CHAIR, 4, 9, 16, 2, 14, FACE_ALL, 0);
    return (int)(b - out);
}

int Shape_Boxes(int w, int joins, ShapeBox* out)
{
    ShapeBox* b = out;
    int y;

    if (w == LILY_FLOWER) b = Box(b, 0, 0, 0, 16, 0, 16, FACE_TOP | FACE_BOTTOM, 220);
    else if (w >= HOME_FIRST) b = Home(b, w, joins);
    else if (is_door(w)) b = Door(b, w);
    else if (is_gate(w)) b = Gate(b, w);
    else if (w == FENCE)
    {
        b = Box(b, 6, 0, 6, 10, 16, 10, FACE_ALL, TILE_PLANK);
        for (y = 6; y <= 12; y += 6)
        {
            if (joins & 1) b = Box(b, 0, y, 7, 6, y + 3, 9, NO_ENDS_X, TILE_PLANK);
            if (joins & 2) b = Box(b, 10, y, 7, 16, y + 3, 9, NO_ENDS_X, TILE_PLANK);
            if (joins & 4) b = Box(b, 7, y, 0, 9, y + 3, 6, NO_ENDS_Z, TILE_PLANK);
            if (joins & 8) b = Box(b, 7, y, 10, 9, y + 3, 16, NO_ENDS_Z, TILE_PLANK);
        }
    }
    else if (w == BEDROLL)
    {
        b = Box(b, 1, 0, 1, 15, 4, 15, FACE_ALL & ~FACE_BOTTOM, TILE_BED_SIDE);
        out[0].tile[2] = TILE_BED_TOP;
    }
    else if (w == LANTERN || w == LANTERN_HANGING)
    {
        /* Glass body, lid, and the handle or the rod that it hangs from    */
        y = w == LANTERN ? 0 : 3;
        b = Box(b, 5, y, 5, 11, y + 8, 11, FACE_ALL, TILE_LAMP_SIDE);
        out[0].tile[2] = out[0].tile[3] = TILE_LAMP_TOP;
        b = Box(b, 6, y + 8, 6, 10, y + 10, 10, FACE_ALL & ~FACE_BOTTOM, TILE_LAMP_TOP);
        if (w == LANTERN_HANGING)
            b = Box(b, 7, y + 10, 7, 9, 16, 9, FACE_ALL & ~(FACE_BOTTOM | FACE_TOP), TILE_LAMP_TOP);
    }
    return (int)(b - out);
}

int Shape_Model(int w, float* data)
{
    ShapeBox box[SHAPE_MAX];
    DWORD    colors[6];
    int      i, v = 0, n = Shape_Boxes(w, 0, box);
    if (n > 2) n = 2;
    for (i = 0; i < 6; i++) colors[i] = 0xFF000000 | (DWORD)cube_shade(i, w) * 0x010101;
    for (i = 0; i < n; i++)
        v += make_box(data + v * CRAFT_VERT_FLOATS, box[i].faces, 0.0f, 0.0f, 0.0f,
            box[i].lo, box[i].hi, box[i].tile, colors);
    return v;
}

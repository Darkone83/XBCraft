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

int Shape_Joins(int w)
{
    if (w == FENCE || is_gate(w)) return 1;
    return is_obstacle(w) && !is_shape(w) && !is_transparent(w);
}

static ShapeBox* Box(ShapeBox* b, int x0, int y0, int z0, int x1, int y1, int z1,
    int faces, int tile)
{
    b->lo[0] = (unsigned char)x0; b->hi[0] = (unsigned char)x1;
    b->lo[1] = (unsigned char)y0; b->hi[1] = (unsigned char)y1;
    b->lo[2] = (unsigned char)z0; b->hi[2] = (unsigned char)z1;
    b->faces = (unsigned char)faces;
    memset(b->tile, tile, sizeof(b->tile));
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

int Shape_Boxes(int w, int joins, ShapeBox* out)
{
    ShapeBox* b = out;
    int y;

    if (is_door(w)) b = Door(b, w);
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
    return (int)(b - out);
}

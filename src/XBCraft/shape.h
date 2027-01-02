#ifndef _shape_h_
#define _shape_h_

/*---------------------------------------------------------------------------
    XbCraft - shape.h
    Blocks that are not full cubes: doors, gates, fences, beds, and
    furniture.
    The mesher draws these boxes, and the crosshair tests against them.
---------------------------------------------------------------------------*/

#define SHAPE_MAX   9           /* boxes in one block                       */

typedef struct {
    unsigned char lo[3], hi[3]; /* sixteenths of the cell                   */
    unsigned char faces;        /* FACE_* bits worth drawing                */
    unsigned short tile[6];        /* may have TILE_FLIP                     */
} ShapeBox;

/* 1 if block w, a fence or a table, joins up with its neighbour nb         */
int Shape_Links(int w, int nb);

/* What is_partial() blocks keep others out of.  Returns the number of boxes,
   1 or 2.                                                                  */
int Shape_Solid(int w, ShapeBox* out);

/* 1 if a fence reaches out to this neighbour                               */
int Shape_Joins(int w);

/* joins: bits for the neighbours at -X, +X, -Z, and +Z.  Returns the number
   of boxes.                                                                */
int Shape_Boxes(int w, int joins, ShapeBox* out);

/* All sides of a block of at most two boxes, as in make_cube().  Returns the
   number of vertices, up to 48.                                            */
int Shape_Model(int w, float* data);

#endif /* _shape_h_ */

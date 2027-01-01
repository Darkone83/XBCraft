#ifndef _shape_h_
#define _shape_h_

/*---------------------------------------------------------------------------
    XbCraft - shape.h
    Blocks that are not full cubes: doors, gates, fences, and bedrolls.
    The mesher draws these boxes, and the crosshair tests against them.
---------------------------------------------------------------------------*/

#define SHAPE_MAX   9           /* boxes in one block                       */

typedef struct {
    unsigned char lo[3], hi[3]; /* sixteenths of the cell                   */
    unsigned char faces;        /* FACE_* bits worth drawing                */
    unsigned char tile[6];
} ShapeBox;

/* 1 if a fence reaches out to this neighbour                               */
int Shape_Joins(int w);

/* joins: bits for the neighbours at -X, +X, -Z, and +Z.  Returns the number
   of boxes.                                                                */
int Shape_Boxes(int w, int joins, ShapeBox* out);

#endif /* _shape_h_ */

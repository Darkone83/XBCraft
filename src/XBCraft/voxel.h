#ifndef _voxel_h_
#define _voxel_h_

/*---------------------------------------------------------------------------
    XbCraft - voxel.h
    Small solid models of every item, for items on the ground and arrows in
    flight.

    A block becomes a small cube.  A flat icon is cut out of the atlas and
    gets the thickness of one pixel, so every pixel looks like a voxel.  All
    models share one static vertex buffer that is built at startup.

    Models are 1 unit wide and centred on the origin.
---------------------------------------------------------------------------*/

#include <xtl.h>

/* Opaque pixels of each atlas tile, one bit per pixel.  Row 0 is the bottom,
   and bit 0 is the left edge.  The atlas loader fills this in.             */
extern unsigned short g_tile_mask[TILES][16];
extern DWORD g_tile_color[TILES];      /* the average color of each tile       */

int  Voxel_Build(void);             /* after the atlas is loaded            */
void Voxel_Free(void);

/* Call Voxel_Draw() only between Begin and End.  m is a 4x4 matrix for row
   vectors, and light is the colour from Chunks_LightColor().               */
int  Voxel_Begin(void);             /* returns 0 if there are no models     */
void Voxel_Draw(int id, const float* m, DWORD light);
void Voxel_End(void);

int  Voxel_IsCube(int id);
int  Voxel_Quads(int id);           /* size of a model, 0 if it has none    */

#endif /* _voxel_h_ */

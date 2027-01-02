#ifndef _cube_h_
#define _cube_h_

/*---------------------------------------------------------------------------
    XbCraft - cube.h
    Voxel geometry builders.

    Vertex format (D3DFVF_XYZ | D3DFVF_DIFFUSE | D3DFVF_TEX1):
        float  x, y, z      -- position        (12 bytes, offset  0)
        DWORD  diffuse      -- D3DCOLOR XRGB   ( 4 bytes, offset 12)
        float  u, v         -- atlas texcoord  ( 8 bytes, offset 16)
        --                                       24 bytes total

    All geometry is D3DPT_QUADLIST: 4 vertices per face.  The NV2A draws
    quads natively, so this needs no index buffer.

    Diffuse holds the baked face brightness.  D3DRS_LIGHTING must be FALSE.
---------------------------------------------------------------------------*/

#include <xtl.h>       /* DWORD */

#define CRAFT_VERT_STRIDE   24  /* bytes per vertex                         */
#define CRAFT_VERT_FLOATS    6  /* float-sized slots per vertex             */
#define CRAFT_WIRE_FLOATS    3  /* float-sized slots per wireframe vertex   */

/* Face bits for make_cube() */
#define FACE_LEFT    0x01   /* -X */
#define FACE_RIGHT   0x02   /* +X */
#define FACE_TOP     0x04   /* +Y */
#define FACE_BOTTOM  0x08   /* -Y */
#define FACE_FRONT   0x10   /* -Z */
#define FACE_BACK    0x20   /* +Z */
#define FACE_ALL     0x3F

/* Atlas layout in video memory.  Each 16 px tile sits in a 32 px cell with
   an 8 px clamped gutter, so bilinear filtering and mipmaps never pick up
   the neighbouring tile.                                                   */
#define ATLAS_SIZE     512      /* across.  It is twice as high             */
#define ATLAS_CELL      32
#define ATLAS_GUTTER     8
#define ATLAS_TILE      16
#define ATLAS_LEVELS     4

/* Texture coordinates of a tile.  v0 is the bottom edge of the artwork.    */
void atlas_uv(int tile, float* u0, float* v0, float* u1, float* v1);

/* Writes the faces selected by the FACE_* mask, 4 vertices each.  (x,y,z) is
   the block centre and n is the half size.  Returns the vertex count.
   colors holds 4 vertex colours for each selected face, in order.  Pass NULL
   for plain face shading.                                                  */
int  make_cube(float* data, int faces,
    float x, float y, float z, float n, int w, const DWORD* colors);

/* Atlas tile of one face of a cube block */
int  cube_tile(int w, int face);

/* A box of any size.  lo and hi are in sixteenths of the cell, measured from
   its lower corner, and the texture is cut to match.  faces as for
   make_cube().  tile and colors hold 6 entries, one per face, in FACE_ order.
   TILE_FLIP mirrors a tile.  Returns the vertex count.                     */
int  make_box(float* data, int faces, float x, float y, float z,
    const unsigned char* lo, const unsigned char* hi,
    const unsigned short* tile, const DWORD* colors);

/* Corner signs (x,y,z as -1 or 1) of a face's vertex.  face is a bit number. */
const signed char* cube_corner(int face, int vertex);

/* Brightness of a face, 0 to 255.                                          */
int  cube_shade(int face, int w);

/* Writes two crossed quads (8 vertices).  Draw with culling off.
   rotation is an index from 0 to 15.  color is the light on the plant.     */
int  make_plant(float* data, float x, float y, float z, float n,
    int w, int rotation, DWORD color);

/* 24 XYZ vertices (12 lines) for the block selection box.                  */
void make_cube_wireframe(float* data, float x, float y, float z, float n);

#endif /* _cube_h_ */

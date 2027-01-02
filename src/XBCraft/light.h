#ifndef _light_h_
#define _light_h_

/*---------------------------------------------------------------------------
    XbCraft - light.h
    Block lighting for one chunk at a time.

    Light spreads at most 14 blocks from direct sun or a torch, so the light
    in a chunk depends only on blocks within 15 blocks of it.  The caller
    copies those blocks into a 62x62 region, and Light_Bake() floods the
    region.  The result is baked into the vertex colours of the mesh, and the
    region buffer is reused for the next chunk.

    Nothing is saved to disk.  A bake is cheaper than a disk seek, and
    recomputed light can never be out of date.

    Each cell holds sunlight in the high nibble and torchlight in the low
    nibble.  They are separate so that the time of day dims only the sun.
    LIGHT_SOLID marks cells that light cannot enter.
---------------------------------------------------------------------------*/

#include "config.h"

#define LIGHT_PAD     15
#define LIGHT_SIDE    (CHUNK_SIZE + 2 * LIGHT_PAD)
#define LIGHT_LAYER   (LIGHT_SIDE * LIGHT_SIDE)
#define LIGHT_SOLID   0xFF      /* torch level 15 is never used             */
#define LIGHT_SKY     0xF0

/* Region index of chunk-local (x,y,z), each from -LIGHT_PAD; y from -1     */
#define LIGHT_IDX(y, x, z) \
    (((y) + 1) * LIGHT_LAYER + ((x) + LIGHT_PAD) * LIGHT_SIDE + (z) + LIGHT_PAD)

/* How a block type treats light */
#define PASS_ALL      0         /* air, glass, plants, clouds               */
#define PASS_DIFFUSE  1         /* leaves: light spreads, no direct sun     */
#define PASS_NONE     2
#define PASS_DIM      3         /* slabs and stairs: lit, but light ends there */

/* Allocate buffers.  Returns 0 if there is no memory.                      */
int  Light_Init(void);
void Light_Shutdown(void);

/* Describe a block type.  emit is 0 to 14.                                 */
void Light_SetBlock(int w, int pass, int emit);

/* Make room for rows layers (y = 0 to rows - 1), plus a floor and an empty
   top layer.  Returns the block buffer to fill, or NULL.                   */
unsigned char* Light_Region(int rows);

/* Light the region.  Returns the light buffer, same layout.  Rows from solid
   upwards must hold nothing but air and clouds.                            */
const unsigned char* Light_Bake(int rows, int solid);

/* Brightness tables: 0 to 255 for a level from 0 to 60 (quarter steps)     */
extern unsigned char g_lightCurve[61];

#endif /* _light_h_ */

#ifndef _map_h_
#define _map_h_

/*---------------------------------------------------------------------------
    XbCraft - map.h
    The picture of the mini map: one texel for one or two blocks, north up.

    A few rows are looked up in each frame, and the finished picture goes to
    the texture that is not on screen.  hud.cpp draws it.
---------------------------------------------------------------------------*/

#include <xtl.h>

#define MAP_OFF    0
#define MAP_NEAR   1                /* 1 block for each texel               */
#define MAP_FAR    2                /* 2 blocks                             */
extern int g_map;                   /* settings menu                        */

#define MAP_TEX    64               /* texture size                         */
#define MAP_SCAN   60               /* texels in use                        */
#define MAP_VIEW   48               /* texels on screen at once             */

int  Map_Init(void);
void Map_Free(void);
void Map_Clear(void);               /* another world                        */

/* y is the height of the eyes.  In a cave, the map shows the cave, as far as
   there is light, and a few blocks around the player.                      */
void Map_Update(float x, float y, float z, int underground);

/* The texture on screen, the place at its middle, and blocks per texel.
   Returns NULL if there is no picture yet.                                 */
IDirect3DTexture8* Map_Picture(float* cx, float* cz, int* scale);

#endif /* _map_h_ */

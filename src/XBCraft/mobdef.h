#ifndef _mobdef_h_
#define _mobdef_h_

/*---------------------------------------------------------------------------
    XbCraft - mobdef.h
    Species data: one D:\mobs\*.mob file each, built by tools\mobs\mobpack.py.

    A species loads in the background the first time that something asks for
    it, and its GPU objects are created on the main thread.  When more than
    MOBDEF_KEEP species are in memory, the least recently used one that has
    no live mobs is dropped.
---------------------------------------------------------------------------*/

#include <xtl.h>
#include "mobfmt.h"

/* Saved in mobs.dat, so add new species at the end */
#define MOB_PIG       0
#define MOB_SHEEP     1
#define MOB_CHICKEN   2
#define MOB_GHOUL     3
#define MOB_CRAWLER   4
#define MOB_SPITTER   5
#define MOB_KNOCKER   6
#define MOB_CHIMEBACK 7
#define MOB_MOSSBACK  8
#define MOB_SENTINEL  9
#define MOB_TYPES     10

typedef struct {
    int              state;             /* private to mobdef.cpp           */
    MobHeader        h;
    unsigned char*   data;              /* parts, clips, and keys          */
    const MobPart*   part;
    const MobClip*   clip;
    const MobKey*    key;
    unsigned short   track[MOB_CLIPS][MOB_MAX_PARTS][2];  /* first, count  */
    IDirect3DVertexBuffer8* vb;
    IDirect3DTexture8*      tex;
#if MOB_P8
    IDirect3DPalette8*      pal;
#endif
    DWORD            used;
} MobDef;

/* The species if it is ready, or NULL.  Starts loading it if needed.       */
const MobDef* Mobdef_Get(int type);

/* Waits for the file.  Only for loading screens.                           */
const MobDef* Mobdef_LoadNow(int type);

/* Finish loads and drop unused species.  live[type] = mobs in the world.   */
void Mobdef_Update(const int* live);
void Mobdef_Shutdown(void);

int  Mobdef_Failed(void);               /* species that could not be read   */
int  Mobdef_Loaded(void);

#endif /* _mobdef_h_ */

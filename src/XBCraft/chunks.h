#ifndef _chunks_h_
#define _chunks_h_

/*---------------------------------------------------------------------------
    XbCraft - chunks.h
    Chunk streaming, meshing, the block atlas, and world draw calls.
---------------------------------------------------------------------------*/

#include <xtl.h>

#define CRAFT_FVF       (D3DFVF_XYZ | D3DFVF_DIFFUSE | D3DFVF_TEX1)

typedef struct {
    int   loaded;           /* chunks in memory                            */
    int   unpacked;         /* of which have unpacked blocks               */
    int   packed_bytes;     /* RAM used by packed blocks                   */
    float stream_ms;        /* streaming time in the last update           */
    int drawn_chunks;       /* chunks drawn last frame                     */
    int quads;              /* quads in all vertex buffers                 */
    int rebuilds;           /* meshes built since boot                     */
    int dropped_quads;      /* quads lost because a chunk was too complex  */
} ChunkStats;

/* Allocate buffers, open or create D:\chunks.dat for the given seed, and
   load the block atlas.  Call once after Render_Init().                   */
HRESULT Chunks_Init(void);
void    Chunks_Shutdown(void);
void    Chunks_ClearLoadedNoSave(void);

/* Select the world to generate.  Call before Chunks_LoadAround().
   generation: WORLD_GEN_* in world.h                                      */
void    Chunks_SetWorld(int seed, int survival, int generation);

/* Block access.  Chunks_GetBlock returns 0 for chunks that are not loaded.
   Chunks_SetBlock returns 0 if the block could not be stored.             */
int     Chunks_GetBlock(int x, int y, int z);
int     Chunks_SetBlock(int x, int y, int z, int w);
/* The same, but the mesh may be a few frames late.  For growth and water,
   which change many blocks that nobody is waiting for.                    */
int     Chunks_SetBlockLater(int x, int y, int z, int w);
int     Chunks_IsEdited(int x, int z);  /* differs from what was generated */
int     Chunks_IsLoaded(int x, int z);
int     Chunks_CavesMissing(int p, int q);  /* not built yet, for tests     */
int     Chunks_IsHidden(int w);     /* 1 if turned off in settings         */

/* Highest solid block at (x,z), ignoring clouds and plants.  Returns
   WORLD_Y_MIN if there is none.                                           */
int     Chunks_HighestBlock(int x, int z);

/* Per-frame streaming.  Call every frame before Chunks_Draw.              */
void    Chunks_Update(float px, float pz, int render_r);

/* Queue edited chunks for writing.  Chunks_FlushOne queues at most one, and
   returns 0 when there is nothing left (or the queue refused it).         */
int     Chunks_FlushOne(void);
/* 1 if a saved chunk could not be read since the last call.  New terrain is
   shown there, and is never saved, so the chunk on the disk stays.        */
int     Chunks_TakeReadError(void);
void    Chunks_FlushAll(void);

/* Draw all visible chunks within render_r of the player.                  */
void    Chunks_Draw(float x, float y, float z,
    float rx, float ry, float fov, float daylight, int render_r);

/* Water is translucent, so draw it after everything else in the world.    */
void    Chunks_DrawWater(float daylight);

/* 1 if a sphere is in the last drawn view and within range of its eye.     */
int     Chunks_SphereVisible(float x, float y, float z, float r, float range);

/* Light at a block near the player: sun and torch, 0 to 15 each.          */
void    Chunks_Light(int x, int y, int z, int* sun, int* torch);

/* The same as a colour, including the time of day.                        */
DWORD   Chunks_LightColor(int x, int y, int z, float daylight);

/* Blocking versions for the loading screen and settings menu.  Load or
   generate, mesh, and pack everything around a position.
   progress_cb(done, total) may be NULL.                                   */
void    Chunks_LoadAround(float px, float pz, int render_r,
    void (*progress_cb)(int done, int total));
void    Chunks_RebuildAll(void);
void    Chunks_MarkAllDirty(void);

IDirect3DTexture8* Chunks_GetAtlas(void);
const ChunkStats*  Chunks_GetStats(void);

#endif /* _chunks_h_ */

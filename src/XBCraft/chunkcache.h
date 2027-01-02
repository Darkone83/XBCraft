#ifndef _chunkcache_h_
#define _chunkcache_h_

/*---------------------------------------------------------------------------
    CraftXB - chunkcache.h
    Chunk persistence and streaming via D:\chunks.dat.

    File layout:
        [Header   32 bytes ] magic, version, seed, counts, offsets
        [Index    N * 16   ] hash table: (p,q) -> file offset + size
        [Data     variable ] RLE-compressed block arrays, one per chunk

    Index is an open-addressing hash table stored directly in the file.
    A copy is kept in RAM, so lookups do not touch the disk.

    Only chunks that the player has edited are stored.  Everything else is
    regenerated from the seed.

    RLE format (per chunk):
        Scan order: for each x in [0,CHUNK_SIZE), z in [0,CHUNK_SIZE),
                    y in [0,WORLD_Y_MAX).
        Pairs of bytes: [run_length, block_type].
        run_length 0 is illegal (used as sentinel -- not emitted).
        Maximum compressed size: 2 * CHUNK_SIZE * CHUNK_SIZE * WORLD_Y_MAX
        Typical compressed size: ~4-8 KB (mostly air columns).

    After ChunkCache_Init, all access to the file goes through the
    background loader (stream.h).

    All I/O uses CreateFileA / ReadFile / WriteFile / SetFilePointer.
    No CRT file functions (RXDK safe).
---------------------------------------------------------------------------*/

#include "grid.h"

/* -------------------------------------------------------------------------
   Init / shutdown
------------------------------------------------------------------------- */

/* Open or create D:\chunks.dat for the given seed.
   Returns 1 on success.  Returns 0 if the file exists but cannot be read, is
   damaged, or has a different seed.  It is never deleted or replaced.     */
int  ChunkCache_Init(int seed);

/* Read the seed of the world saved in D:\\chunks.dat without opening it for
   use.  Returns 1, 0 if there is no such file, -1 if it cannot be read, or
   -2 if it is damaged.                                                    */
int  ChunkCache_StoredSeed(int* seed);

/* The same check for any chunk file */
int  ChunkCache_Probe(const char* path);

/* Finish the upgrade of a v1.1 file that was interrupted                  */
void ChunkCache_Recover(const char* dir);

/* Finish all pending writes and close the file.                           */
void ChunkCache_Shutdown(void);

/* Walk through the index.  Returns 1 and the chunk in slot i, 0 if the slot is
   empty, or -1 after the last one.                                         */
int  ChunkCache_Entry(int i, int* p, int* q);

/* -------------------------------------------------------------------------
   Packed chunks
   The RLE format in the file is also used for distant chunks in RAM.
   Buffers come from malloc().
------------------------------------------------------------------------- */

/* Returns a new buffer, or NULL if there is no memory.                    */
unsigned char* ChunkCache_Pack(const BlockGrid* g, int* size);

/* g must be allocated and empty.  Returns 0 if the data is corrupt.       */
int  ChunkCache_Unpack(const unsigned char* data, int size, BlockGrid* g);

/* Checks a buffer without unpacking it.  *top receives the chunk height.  */
int  ChunkCache_Validate(const unsigned char* data, int size, int* top);

/* -------------------------------------------------------------------------
   Background reads and writes
------------------------------------------------------------------------- */

typedef struct CCRead CCRead;

/* Start loading chunk (p,q).  Returns NULL if it is not in the file.      */
CCRead* ChunkCache_BeginRead(int p, int q);
int     ChunkCache_Has(int p, int q);       /* NULL meant too little memory */

/* 0 = still loading.  Otherwise frees the read and returns 1 (the caller
   owns *data), -1 (the disk could not read it), or -2 (it is damaged).    */
int  ChunkCache_PollRead(CCRead* r, unsigned char** data, int* size, int* top);
void ChunkCache_CancelRead(CCRead* r);

/* Queue packed data for writing.  Copies data.  Returns 0 if the index is
   full or there is no memory.  Until the write finishes, BeginRead serves
   the chunk from the copy.                                                */
int  ChunkCache_Write(int p, int q, const unsigned char* data, int size);

/* Free finished writes, and queue failed ones again.  Returns 1 if any had
   failed.                                                                 */
int  ChunkCache_ServiceWrites(void);

/* -------------------------------------------------------------------------
   Save / load player state  (D:\save.dat)
------------------------------------------------------------------------- */

typedef struct {
    float x, y, z;
    float rx, ry;
    float day_time;
} CCSaveState;

/* Write player state + current seed to D:\save.dat.
   Returns 1 on success.                                                   */
int  ChunkCache_SaveState(CCSaveState* s);

/* Read player state from D:\save.dat.
   Returns 1 on success, 0 if file missing / seed mismatch / corrupt.     */
int  ChunkCache_LoadState(CCSaveState* s);

/* Delete D:\chunks.dat and D:\save.dat (New Game).
   Call before ChunkCache_Init for a clean slate.                          */
void ChunkCache_DeleteAll(void);

#endif /* _chunkcache_h_ */
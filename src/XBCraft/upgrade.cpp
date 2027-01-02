/*---------------------------------------------------------------------------
    XbCraft - upgrade.cpp
    See upgrade.h.
---------------------------------------------------------------------------*/

#include <xtl.h>
#include <stdlib.h>
#include <string.h>
#include "chunkcache.h"
#include "config.h"
#include "db.h"
#include "grid.h"
#include "item.h"
#include "stream.h"
#include "slot.h"
#include "trace.h"
#include "upgrade.h"
#include "world.h"

#define KEPT_PATH    Slot_Path("kept.dat")
#define KEPT_MAGIC   0x4B425843     /* "CXBK"                               */

typedef struct { int magic, seed, count; short pq[KEEP_MAX][2]; } KeptFile;
static KeptFile s_kept;             /* file scope: too large for the stack  */

/* =========================================================================
   Chunks
========================================================================= */

static void Store(int x, int y, int z, int w, void* arg)
{
    /* The new depths, and nothing above them                               */
    if (y <= DEEP_BASE) grid_set((BlockGrid*)arg, x, y, z, w);
}

/* Read one chunk, and wait for it                                          */
static int ReadChunk(int p, int q, BlockGrid* g)
{
    CCRead*        r = ChunkCache_BeginRead(p, q);
    unsigned char* data;
    int            size, top, result;
    if (!r) return 0;
    while ((result = ChunkCache_PollRead(r, &data, &size, &top)) == 0) Sleep(1);
    if (result < 0) return 0;
    result = ChunkCache_Unpack(data, size, g);
    free(data);
    return result;
}

static int WriteChunk(int p, int q, const BlockGrid* g)
{
    int            size, ok;
    unsigned char* data = ChunkCache_Pack(g, &size);
    if (!data) return 0;
    ok = ChunkCache_Write(p, q, data, size);
    free(data);
    return ok;
}

static int Lift(int p, int q, int survival)
{
    BlockGrid from, to;
    int x, y, z, w, ok = 0;
    int x0 = p * CHUNK_SIZE, z0 = q * CHUNK_SIZE;

    if (!grid_alloc(&from, x0, z0)) return 0;
    if (!grid_alloc(&to, x0, z0)) { grid_free(&from); return 0; }
    if (ReadChunk(p, q, &from))
    {
        create_world_columns(p, q, 0, CHUNK_SIZE, survival, Store, &to);
        ok = 1;
        for (x = x0; x < x0 + CHUNK_SIZE && ok; x++)
            for (z = z0; z < z0 + CHUNK_SIZE && ok; z++)
                for (y = 0; y < from.top; y++)
                {
                    w = grid_get(&from, x, y, z);
                    /* Clouds stay where they are, for all chunks alike     */
                    if (w == CLOUD) { if (!grid_get(&to, x, y, z)) grid_set(&to, x, y, z, w); continue; }
                    if (y == 0)
                    {
                        /* The old bedrock becomes what is there now, but
                           never a hole under something that was built      */
                        if (!grid_get(&to, x, DEEP_BASE, z))
                            grid_set(&to, x, DEEP_BASE, z, survival ? STONE : w);
                        continue;
                    }
                    if (y + DEEP_BASE >= WORLD_Y_MAX) continue;
                    if (w == EMPTY)
                    {
                        if (grid_get(&to, x, y + DEEP_BASE, z) == CLOUD) continue;
                        grid_set(&to, x, y + DEEP_BASE, z, EMPTY);
                    }
                    else if (!grid_set(&to, x, y + DEEP_BASE, z, w)) { ok = 0; break; }
                }
        if (ok) ok = WriteChunk(p, q, &to);
    }
    grid_free(&from);
    grid_free(&to);
    return ok;
}

int Upgrade_Run(int seed, int survival, int from_generation,
    void (*progress)(int done, int total))
{
    HANDLE hf;
    DWORD  n;
    int    i, p, q, count, shallow = WORLD_GEN_SHALLOW(from_generation), ok = 1;

    TraceN("upgrade: from generation", from_generation);
    Stream_DrainWrites();
    db_commit();
    ChunkCache_Shutdown();
    ok = Slot_UpgradeBegin();
    if (!ChunkCache_Init(seed)) ok = 0;
    if (!ok) { Trace("upgrade: no backup, so no upgrade"); return 0; }

    /* The list first: a chunk that is written again keeps its place in the
       index, but this does not depend on it                                */
    memset(&s_kept, 0, sizeof(s_kept));
    s_kept.magic = KEPT_MAGIC;
    s_kept.seed = seed;
    for (i = 0; ChunkCache_Entry(i, &p, &q) >= 0; i++)
    {
        if (ChunkCache_Entry(i, &p, &q) == 0 || s_kept.count >= KEEP_MAX) continue;
        s_kept.pq[s_kept.count][0] = (short)p;
        s_kept.pq[s_kept.count++][1] = (short)q;
    }
    count = s_kept.count;

    world_seed(seed);
    world_generation(WORLD_GEN_LATEST);
    world_keep(&s_kept.pq[0][0], count);
    if (shallow)
        for (i = 0; i < count && ok; i++)
        {
            if (progress) progress(i, count);
            ok = Lift(s_kept.pq[i][0], s_kept.pq[i][1], survival);
            if ((i & 7) == 7)
            {
                Stream_DrainWrites();
                if (ChunkCache_ServiceWrites()) ok = 0;
            }
        }
    Stream_DrainWrites();
    if (ChunkCache_ServiceWrites()) ok = 0;
    /* Edits from v1.1 that are not in a chunk yet                          */
    if (shallow) db_lift(DEEP_BASE);
    for (i = 0; db_chunk_at(i, &p, &q) && s_kept.count < KEEP_MAX; i++)
    {
        int k;
        for (k = 0; k < s_kept.count; k++)
            if (s_kept.pq[k][0] == p && s_kept.pq[k][1] == q) break;
        if (k < s_kept.count) continue;
        s_kept.pq[s_kept.count][0] = (short)p;
        s_kept.pq[s_kept.count++][1] = (short)q;
    }
    db_commit();

    hf = CreateFileA(KEPT_PATH, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hf == INVALID_HANDLE_VALUE) ok = 0;
    else
    {
        if (!WriteFile(hf, &s_kept, sizeof(s_kept), &n, NULL) || n != sizeof(s_kept)) ok = 0;
        CloseHandle(hf);
    }
    if (!ok)
    {
        /* Put everything back, and go on with the old world                */
        Trace("upgrade: failed, restoring the backup");
        db_close();
        ChunkCache_Shutdown();
        ok = Slot_UpgradeUndo();
        world_keep(NULL, 0);
        /* The backup stays marked, and is put back before the next start    */
        if (!ok) { Slot_FailRead("The backup"); return -1; }
        ChunkCache_Init(seed);
        db_init(DB_PATH);
        return 0;
    }
    TraceN("upgrade: chunks kept", s_kept.count);
    return 1;
}

/* =========================================================================
   The list of old chunks
========================================================================= */

void Upgrade_LoadKept(int seed)
{
    int n;

    world_keep(NULL, 0);
    if (Slot_ReadFile(KEPT_PATH, &s_kept, sizeof(s_kept), &n) <= 0) return;
    if (n == sizeof(s_kept) && s_kept.magic == KEPT_MAGIC && s_kept.seed == seed &&
        s_kept.count >= 0 && s_kept.count <= KEEP_MAX)
        world_keep(&s_kept.pq[0][0], s_kept.count);
}

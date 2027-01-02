/*---------------------------------------------------------------------------
    XbCraft - db.cpp
    Reader for the v1.1 block edit file, D:\craft.db.

    v1.1 saved placed blocks here and never saved broken ones.  Edits now
    live in chunks.dat.  This module loads old edits, hands them to each
    chunk as it loads, and shrinks the file as they move across.
---------------------------------------------------------------------------*/

#include <xtl.h>
#include <string.h>
#include <stdlib.h>

#include "db.h"
#include "config.h"
#include "slot.h"
#include "stream.h"
#include "grid.h"

/* =========================================================================
   File format
========================================================================= */

#define SAVE_MAGIC_0  'X'
#define SAVE_MAGIC_1  'B'
#define SAVE_MAGIC_2  'C'
#define SAVE_MAGIC_3  'R'
#define SAVE_VERSION  1

/* On-disk block entry -- 16 bytes */
typedef struct { int x, y, z, w; } BlockEntry;

/* On-disk header -- written before the block array */
typedef struct
{
    char  magic[4];
    BYTE  version;
    BYTE  has_state;
    float px, py, pz;
    float prx, pry;
    DWORD nblocks;
} SaveHeader;

/* =========================================================================
   Module state
========================================================================= */

#define MAX_BLOCK_EDITS  16384   /* 16K edits * 16 bytes = 256KB heap     */

static int          s_enabled = 0;
static char         s_path[128] = { 0 };

/* Player state */
static int          s_has_state = 0;
static float        s_px, s_py, s_pz, s_prx, s_pry;

/* Block edit array -- heap allocated at db_init */
static BlockEntry* s_blocks = NULL;
static int          s_nblocks = 0;
static int          s_changed = 0;     /* file is out of date              */

/* =========================================================================
   Helpers
========================================================================= */

static int floordiv_local(int n, int d)
{
    return n / d - (n % d != 0 && (n ^ d) < 0);
}

static int chunked_local(int v)
{
    return floordiv_local(v, CHUNK_SIZE);
}

/* =========================================================================
   Save / Load
========================================================================= */

static int SaveFile(void)
{
    SaveHeader hdr;
    char*      buf;
    int        size = (int)sizeof(hdr), ok;

    hdr.magic[0] = SAVE_MAGIC_0;
    hdr.magic[1] = SAVE_MAGIC_1;
    hdr.magic[2] = SAVE_MAGIC_2;
    hdr.magic[3] = SAVE_MAGIC_3;
    hdr.version = SAVE_VERSION;
    hdr.has_state = (BYTE)s_has_state;
    hdr.px = s_px;  hdr.py = s_py;  hdr.pz = s_pz;
    hdr.prx = s_prx; hdr.pry = s_pry;
    hdr.nblocks = (DWORD)s_nblocks;

    if (s_nblocks > 0 && s_blocks) size += s_nblocks * (int)sizeof(BlockEntry);
    buf = (char*)malloc((size_t)size);
    if (!buf) return 0;
    memcpy(buf, &hdr, sizeof(hdr));
    if (size > (int)sizeof(hdr)) memcpy(buf + sizeof(hdr), s_blocks, (size_t)size - sizeof(hdr));
    ok = Stream_WriteFile(s_path, buf, size);
    free(buf);
    return ok;
}

static void LoadFile(void)
{
    HANDLE     hFile;
    DWORD      dwRead;
    SaveHeader hdr;
    int        n, r;

    /* Read and validate header */
    r = Slot_ReadFile(s_path, &hdr, sizeof(hdr), &n);
    if (r <= 0 || n < (int)sizeof(hdr)) return;
    hFile = CreateFileA(
        s_path, GENERIC_READ, FILE_SHARE_READ, NULL,
        OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hFile == INVALID_HANDLE_VALUE) { Slot_FailRead("craft.db"); return; }
    if (!ReadFile(hFile, &hdr, sizeof(hdr), &dwRead, NULL) || dwRead != sizeof(hdr))
    {
        Slot_FailRead("craft.db");
        goto done;
    }

    if (hdr.magic[0] != SAVE_MAGIC_0 || hdr.magic[1] != SAVE_MAGIC_1 ||
        hdr.magic[2] != SAVE_MAGIC_2 || hdr.magic[3] != SAVE_MAGIC_3)
        goto done;

    if (hdr.version != SAVE_VERSION) goto done;

    /* Player state */
    s_has_state = hdr.has_state;
    s_px = hdr.px;  s_py = hdr.py;  s_pz = hdr.pz;
    s_prx = hdr.prx; s_pry = hdr.pry;

    /* Block edits */
    if (hdr.nblocks > 0 && s_blocks)
    {
        DWORD n = hdr.nblocks;
        if (n > (DWORD)MAX_BLOCK_EDITS) n = (DWORD)MAX_BLOCK_EDITS;
        if (!ReadFile(hFile, s_blocks,
            n * (DWORD)sizeof(BlockEntry), &dwRead, NULL))
        {
            dwRead = 0;
            Slot_FailRead("craft.db");
        }
        s_nblocks = (int)(dwRead / (DWORD)sizeof(BlockEntry));
    }

done:
    CloseHandle(hFile);
}

/* =========================================================================
   Public API
========================================================================= */

void db_enable(void) { s_enabled = 1; }
void db_disable(void) { s_enabled = 0; }
int  get_db_enabled(void) { return s_enabled; }

int db_init(const char* path)
{
    int i;
    if (!s_enabled) return 0;

    /* Copy path -- DB_PATH fits well within 128 chars */
    for (i = 0; i < 127 && path[i]; i++) s_path[i] = path[i];
    s_path[i] = '\0';

    /* Allocate block edit array */
    s_blocks = (BlockEntry*)malloc(MAX_BLOCK_EDITS * sizeof(BlockEntry));
    s_nblocks = 0;
    s_changed = 0;
    if (!s_blocks) return 1;

    s_has_state = 0;
    memset(s_blocks, 0, MAX_BLOCK_EDITS * sizeof(BlockEntry));

    /* Load existing save if present */
    LoadFile();
    return 0;
}

void db_close(void)
{
    if (!s_enabled) return;
    db_commit();
    if (s_blocks) { free(s_blocks); s_blocks = NULL; }
    s_nblocks = 0;
}

void db_abandon(void)
{
    s_changed = 0;
    db_close();
}

/* Rewrites the file only when edits have moved out of it.                 */
void db_commit(void)
{
    if (!s_enabled || !s_changed) return;
    Stream_DrainWrites();       /* the chunks must be on disk first        */
    if (SaveFile()) s_changed = 0;      /* or try again at the next save   */
}

/* --- Player state ------------------------------------------------------- */

int db_load_state(float* x, float* y, float* z, float* rx, float* ry)
{
    if (!s_enabled || !s_has_state) return 0;
    *x = s_px; *y = s_py; *z = s_pz;
    *rx = s_prx; *ry = s_pry;
    return 1;
}

/* --- Block edits -------------------------------------------------------- */

void db_lift(int dy)
{
    int i;
    if (!db_has_blocks()) return;
    for (i = 0; i < s_nblocks; i++) s_blocks[i].y += dy;
    s_changed = 1;
}

int db_chunk_at(int i, int* p, int* q)
{
    if (!db_has_blocks() || i < 0 || i >= s_nblocks) return 0;
    *p = chunked_local(s_blocks[i].x);
    *q = chunked_local(s_blocks[i].z);
    return 1;
}

int db_has_blocks(void) { return s_enabled && s_blocks && s_nblocks > 0; }

int db_chunk_has_blocks(int p, int q)
{
    int i;
    if (!db_has_blocks()) return 0;
    for (i = 0; i < s_nblocks; i++)
        if (chunked_local(s_blocks[i].x) == p &&
            chunked_local(s_blocks[i].z) == q) return 1;
    return 0;
}

int db_take_blocks(BlockGrid* g, int p, int q)
{
    int i = 0, taken = 0;
    if (!s_enabled || !s_blocks) return 0;

    while (i < s_nblocks)
    {
        if (chunked_local(s_blocks[i].x) == p &&
            chunked_local(s_blocks[i].z) == q)
        {
            grid_set(g, s_blocks[i].x, s_blocks[i].y,
                s_blocks[i].z, s_blocks[i].w);
            s_blocks[i] = s_blocks[s_nblocks - 1];
            s_nblocks--;
            taken++;
        }
        else
        {
            i++;
        }
    }
    if (taken) s_changed = 1;
    return taken;
}

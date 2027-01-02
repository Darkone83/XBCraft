/*---------------------------------------------------------------------------
    CraftXB - chunkcache.cpp
    Chunk persistence and streaming via D:\chunks.dat.

    See chunkcache.h for file format documentation.

    Build constraints (RXDK / MSVC 2003 / C89):
        - All declarations at top of blocks.
        - No sprintf / sscanf / strlen.
        - Ftoi() for float-to-int (avoid __ftol2_sse).
        - File-scope statics only for persistent state.
        - Heap-allocated RLE buffers (not stack) -- chunks are large.
---------------------------------------------------------------------------*/

#include <xtl.h>
#include <stdlib.h>
#include <string.h>

#include "chunkcache.h"
#include "grid.h"
#include "config.h"
#include "util.h"
#include "item.h"
#include "stream.h"
#include "slot.h"

/* =========================================================================
   File format constants
========================================================================= */

#define CC_MAGIC_0      'C'
#define CC_MAGIC_1      'X'
#define CC_MAGIC_2      'B'
#define CC_MAGIC_3      'W'
#define CC_VERSION      1

#define CC_HEADER_SIZE  32          /* bytes                               */

/* Index entry: 16 bytes                                                   */
typedef struct {
    short  p;           /* chunk X coord  (0 = empty slot when flags==0)  */
    short  q;           /* chunk Z coord                                   */
    int    offset;      /* byte offset from file start to chunk data       */
    int    size;        /* compressed byte count                           */
    int    flags;       /* bit 0 = occupied                                */
} CCEntry;              /* sizeof == 16                                    */

#define CC_ENTRY_SIZE   16          /* must match sizeof(CCEntry)          */
#define CC_ENTRY_OCCUPIED  0x01
#define CC_ENTRY_PADDED    0x02     /* data area is rounded up to CC_ALIGN */

/* Data areas are padded so that an edited chunk usually fits back into its
   old place instead of being appended to the file again.                  */
#define CC_ALIGN        4096

/* Index capacity for new files -- power of 2 for hash masking.  Files from
   v1.1 keep the 256 or 512 slots recorded in their header.                */
#define CC_INDEX_CAP    2048
#define CC_INDEX_MAX    65536

/* Save file constants                                                     */
#define CS_MAGIC_0  'C'
#define CS_MAGIC_1  'X'
#define CS_MAGIC_2  'B'
#define CS_MAGIC_3  'S'
#define CS_VERSION  1
#define CS_SIZE     64

/* =========================================================================
   Module state
========================================================================= */

static HANDLE  s_hFile = INVALID_HANDLE_VALUE;
static int     s_seed = 0;
static int     s_index_cap = 0;    /* number of index slots            */
static int     s_chunk_count = 0;    /* entries written                  */
static int     s_data_start = 0;    /* byte offset of data section      */
static int     s_next_offset = 0;    /* next free byte in data section   */
static void    cc_finish_writes(int keep);
static CCEntry* s_index = NULL;      /* RAM copy of the on-disk index    */

/* =========================================================================
   Internal helpers -- file I/O
========================================================================= */

static int cc_seek(int offset)
{
    DWORD r = SetFilePointer(s_hFile, (LONG)offset, NULL, FILE_BEGIN);
    return (r != INVALID_SET_FILE_POINTER) ? 1 : 0;
}

static int s_short = 0;     /* the last cc_read() ran into the end of the file */

static int cc_read(void* buf, int size)
{
    DWORD got = 0;
    s_short = 0;
    if (!ReadFile(s_hFile, buf, (DWORD)size, &got, NULL)) return 0;
    s_short = (int)got < size;
    return ((int)got == size) ? 1 : 0;
}

static int cc_write(const void* buf, int size)
{
    DWORD written = 0;
    if (!WriteFile(s_hFile, buf, (DWORD)size, &written, NULL)) return 0;
    return ((int)written == size) ? 1 : 0;
}

/* =========================================================================
   Header read / write
========================================================================= */

static void cc_fill_header(unsigned char* hdr)
{
    int ver = CC_VERSION;
    memset(hdr, 0, CC_HEADER_SIZE);
    hdr[0] = CC_MAGIC_0; hdr[1] = CC_MAGIC_1;
    hdr[2] = CC_MAGIC_2; hdr[3] = CC_MAGIC_3;
    memcpy(hdr + 4, &ver, 4);
    memcpy(hdr + 8, &s_seed, 4);
    memcpy(hdr + 12, &s_chunk_count, 4);
    memcpy(hdr + 16, &s_index_cap, 4);
    memcpy(hdr + 20, &s_data_start, 4);
    memcpy(hdr + 24, &s_next_offset, 4);
}

static int cc_write_header(void)
{
    unsigned char hdr[CC_HEADER_SIZE];
    cc_fill_header(hdr);
    if (!cc_seek(0)) return 0;
    return cc_write(hdr, CC_HEADER_SIZE);
}

static int cc_read_header(void)
{
    unsigned char hdr[CC_HEADER_SIZE];
    int ver;
    int stored_seed;
    if (!cc_seek(0)) return 0;
    if (!cc_read(hdr, CC_HEADER_SIZE)) return 0;
    if (hdr[0] != CC_MAGIC_0 || hdr[1] != CC_MAGIC_1 ||
        hdr[2] != CC_MAGIC_2 || hdr[3] != CC_MAGIC_3) return 0;
    memcpy(&ver, hdr + 4, 4);
    memcpy(&stored_seed, hdr + 8, 4);
    memcpy(&s_chunk_count, hdr + 12, 4);
    memcpy(&s_index_cap, hdr + 16, 4);
    memcpy(&s_data_start, hdr + 20, 4);
    memcpy(&s_next_offset, hdr + 24, 4);
    if (ver != CC_VERSION) return 0;
    if (stored_seed != s_seed) return 0;
    return 1;
}

/* =========================================================================
   Index helpers
========================================================================= */

/* Byte offset in file of index slot i                                     */
static int cc_slot_offset(int slot)
{
    return CC_HEADER_SIZE + slot * CC_ENTRY_SIZE;
}

/* Open-addressing hash -- linear probe                                    */
static int cc_hash(int p, int q)
{
    unsigned int h = (unsigned int)((p * 31) ^ (q * 17));
    return (int)(h & (unsigned int)(s_index_cap - 1));
}

/* Find index slot for (p,q).  Returns slot index, or -1 if not found.
   Also returns first empty slot seen via *empty_slot (-1 if none).
   Works on the RAM copy, so a miss costs no disk access.                  */
static int cc_find_slot(int p, int q, int* empty_slot)
{
    int start, i;
    *empty_slot = -1;
    if (!s_index) return -1;
    start = cc_hash(p, q);
    for (i = 0; i < s_index_cap; i++)
    {
        int slot = (start + i) & (s_index_cap - 1);
        if (!(s_index[slot].flags & CC_ENTRY_OCCUPIED))
        {
            *empty_slot = slot;
            return -1;
        }
        if ((int)s_index[slot].p == p && (int)s_index[slot].q == q) return slot;
    }
    return -1;  /* table full, not found                                   */
}

/* =========================================================================
   RLE encode / decode
   Scan order: x outer, z mid, y inner (column-major -- best compression).
========================================================================= */

#define WIDE_MARK  'W'

/* Entries in the table of wide ids at buf, or -1 if it is corrupt          */
static int cc_wides(const unsigned char* buf, int size)
{
    int i, n;
    if (size <= 0) return 0;                /* from before v2.0.1          */
    if (size < 2 || buf[0] != WIDE_MARK) return -1;
    n = buf[1];
    if (n > WIDE_SLOTS || size < 2 + n * 2) return -1;
    for (i = 0; i < n; i++)
        if ((buf[2 + i * 2] | (buf[3 + i * 2] << 8)) < BLOCK_WIDE) return -1;
    return n;
}

/* Returns number of bytes written, or 0 if buf is too small.             */
static int cc_rle_encode(const BlockGrid* g, unsigned char* buf, int buf_size)
{
    unsigned char* out = buf;
    unsigned char* end = buf + buf_size;
    int top = g->top;
    int col;

    for (col = 0; col < GRID_LAYER; col++)
    {
        const unsigned char* p = g->data + col;
        int y = 0;
        while (y < WORLD_Y_MAX)
        {
            /* Above top, everything is air                                */
            int w = (y < top) ? *p : 0;
            int start = y, run;
            while (y < top && *p == w) { y++; p += GRID_LAYER; }
            if (w == 0 && y >= top) y = WORLD_Y_MAX;
            for (run = y - start; run > 0; run -= 255)
            {
                if (out + 2 > end) return 0;
                *out++ = (unsigned char)(run > 255 ? 255 : run);
                *out++ = (unsigned char)w;
            }
        }
    }
    /* The table of wide ids, if the chunk has one: see grid.h             */
    if (g->wides)
    {
        if (out + 2 + g->wides * 2 > end) return 0;
        *out++ = WIDE_MARK;
        *out++ = (unsigned char)g->wides;
        for (col = 0; col < g->wides; col++)
        {
            *out++ = (unsigned char)(g->wide[col] & 0xFF);
            *out++ = (unsigned char)(g->wide[col] >> 8);
        }
    }
    return (int)(out - buf);
}

/* g must be allocated and empty.  Returns 0 if the data is corrupt.       */
static int cc_rle_decode(const unsigned char* buf, int buf_size, BlockGrid* g)
{
    int col, pos = 0;

    for (col = 0; col < GRID_LAYER; col++)
    {
        int y = 0;
        while (y < WORLD_Y_MAX)
        {
            int run, w;
            unsigned char* p;
            if (pos + 2 > buf_size) return 0;
            run = buf[pos];
            w = buf[pos + 1];
            pos += 2;
            if (run == 0 || y + run > WORLD_Y_MAX) return 0;
            if (w == 0) { y += run; continue; }

            /* The top block first: it grows the grid and updates top      */
            if (y + run > g->top || (w != CLOUD && y + run > g->solid))
            {
                if (!grid_set(g, g->ox + col / CHUNK_SIZE, y + run - 1,
                    g->oz + col % CHUNK_SIZE, w)) return 0;
            }
            p = g->data + y * GRID_LAYER + col;
            y += run;
            for (; run > 0; run--) { *p = (unsigned char)w; p += GRID_LAYER; }
        }
    }
    col = cc_wides(buf + pos, buf_size - pos);
    if (col < 0) return 0;
    for (g->wides = 0; g->wides < col; g->wides++)
        g->wide[g->wides] = (unsigned short)(buf[pos + 2 + g->wides * 2] |
            (buf[pos + 3 + g->wides * 2] << 8));
    return 1;
}

/* =========================================================================
   Index blank -- write zeroed index table to file
========================================================================= */

static int cc_blank_index(void)
{
    memset(s_index, 0, (size_t)(s_index_cap * CC_ENTRY_SIZE));
    if (!cc_seek(CC_HEADER_SIZE)) return 0;
    return cc_write(s_index, s_index_cap * CC_ENTRY_SIZE);
}

/* (Re)allocate the RAM index for s_index_cap slots                        */
static int cc_alloc_index(void)
{
    if (s_index) { free(s_index); s_index = NULL; }
    if (s_index_cap <= 0 || s_index_cap > CC_INDEX_MAX ||
        (s_index_cap & (s_index_cap - 1)) != 0) return 0;
    s_index = (CCEntry*)malloc((size_t)(s_index_cap * CC_ENTRY_SIZE));
    return s_index != NULL;
}

/* =========================================================================
   Public API
========================================================================= */

/* Rewrite a v1.1 file (256 or 512 index slots) with CC_INDEX_CAP slots.
   v1.1 stopped storing chunks once the index was full, so edits outside the
   first 256 chunks were lost.  The old file stays in place until the new
   one is complete.  Returns 0 if the old file must be kept as it is.      */
static int cc_upgrade_index(void)
{
    HANDLE   hOld = s_hFile, hNew;
    CCEntry* old_index = s_index;
    int      old_cap = s_index_cap, old_start = s_data_start;
    int      old_next = s_next_offset, old_count = s_chunk_count;
    int      i, empty, slot, ok = 1;

    hNew = CreateFileA(Slot_Path("chunks.new"), GENERIC_READ | GENERIC_WRITE,
        0, NULL, CREATE_ALWAYS, 0, NULL);
    if (hNew == INVALID_HANDLE_VALUE) return 0;

    s_index = NULL;
    s_index_cap = CC_INDEX_CAP;
    s_data_start = CC_HEADER_SIZE + s_index_cap * CC_ENTRY_SIZE;
    s_next_offset = s_data_start;
    s_chunk_count = 0;
    s_hFile = hNew;
    if (!cc_alloc_index() || !cc_blank_index()) ok = 0;

    for (i = 0; ok && i < old_cap; i++)
    {
        CCEntry        e = old_index[i];
        unsigned char* buf;
        if (!(e.flags & CC_ENTRY_OCCUPIED) || e.size <= 0) continue;
        buf = (unsigned char*)malloc((size_t)e.size);
        if (!buf) { ok = 0; break; }

        s_hFile = hOld;
        ok = cc_seek(e.offset) && cc_read(buf, e.size);
        s_hFile = hNew;
        if (ok)
        {
            e.offset = s_next_offset;
            e.flags = CC_ENTRY_OCCUPIED | CC_ENTRY_PADDED;
            s_next_offset += (e.size + CC_ALIGN - 1) & ~(CC_ALIGN - 1);
            slot = cc_find_slot((int)e.p, (int)e.q, &empty);
            if (slot < 0) slot = empty;
            ok = slot >= 0 && cc_seek(e.offset) && cc_write(buf, e.size);
            if (ok) { s_index[slot] = e; s_chunk_count++; }
        }
        free(buf);
    }
    if (ok) ok = cc_seek(CC_HEADER_SIZE) &&
        cc_write(s_index, s_index_cap * CC_ENTRY_SIZE) && cc_write_header();

    if (!ok)
    {
        CloseHandle(hNew);
        DeleteFileA(Slot_Path("chunks.new"));
        if (s_index) free(s_index);
        s_hFile = hOld;
        s_index = old_index;
        s_index_cap = old_cap;
        s_data_start = old_start;
        s_next_offset = old_next;
        s_chunk_count = old_count;
        return 0;
    }

    free(old_index);
    CloseHandle(hNew);
    CloseHandle(hOld);
    DeleteFileA(Slot_Path("chunks.dat"));
    MoveFileA(Slot_Path("chunks.new"), Slot_Path("chunks.dat"));
    s_hFile = CreateFileA(Slot_Path("chunks.dat"), GENERIC_READ | GENERIC_WRITE,
        0, NULL, OPEN_EXISTING, 0, NULL);
    return s_hFile != INVALID_HANDLE_VALUE;
}

/* Returns 1, 0 if there is no such file, -1 if it cannot be read, or -2 if
   it is no chunk file                                                      */
static int cc_probe(const char* path, int* seed)
{
    unsigned char* buf;
    unsigned char  hdr[CC_HEADER_SIZE];
    int            got, cap, ver, r;

    r = Slot_ReadFile(path, hdr, CC_HEADER_SIZE, &got);
    if (r <= 0) return r;
    if (got != CC_HEADER_SIZE) return -2;
    if (hdr[0] != CC_MAGIC_0 || hdr[1] != CC_MAGIC_1 ||
        hdr[2] != CC_MAGIC_2 || hdr[3] != CC_MAGIC_3) return -2;
    memcpy(&ver, hdr + 4, 4);
    memcpy(&cap, hdr + 16, 4);
    if (ver != CC_VERSION || cap <= 0 || cap > CC_INDEX_MAX || (cap & (cap - 1))) return -2;
    memcpy(seed, hdr + 8, 4);

    /* The index has to be readable too                                     */
    cap = CC_HEADER_SIZE + cap * CC_ENTRY_SIZE;
    buf = (unsigned char*)malloc((size_t)cap);
    if (!buf) return -1;
    r = Slot_ReadFile(path, buf, cap, &got);
    free(buf);
    return r > 0 && got != cap ? -2 : r;
}

int ChunkCache_Probe(const char* path)
{
    int seed;
    return cc_probe(path, &seed);
}

int ChunkCache_StoredSeed(int* seed)
{
    return cc_probe(Slot_Path("chunks.dat"), seed);
}

void ChunkCache_Recover(const char* dir)
{
    char a[64], b[64];
    strcpy(a, dir); strcat(a, "\\chunks.new");
    strcpy(b, dir); strcat(b, "\\chunks.dat");
    /* The header of the new file is written last, so a valid one is complete */
    if (ChunkCache_Probe(b) == 0 && ChunkCache_Probe(a) > 0) MoveFileA(a, b);
}

int ChunkCache_Init(int seed)
{
    int stored, probe;
    cc_finish_writes(1);
    if (s_hFile != INVALID_HANDLE_VALUE)
    {
        CloseHandle(s_hFile);
        s_hFile = INVALID_HANDLE_VALUE;
    }
    s_seed = seed;

    /* A file that is there is opened or left alone.  Only Slot_Erase() and
       Slot_Delete() remove worlds.                                        */
    probe = ChunkCache_StoredSeed(&stored);
    if (probe < 0) return 0;
    if (probe > 0)
    {
        s_hFile = CreateFileA(Slot_Path("chunks.dat"),
            GENERIC_READ | GENERIC_WRITE,
            0, NULL, OPEN_EXISTING, 0, NULL);
        if (s_hFile == INVALID_HANDLE_VALUE) { Slot_FailRead("chunks.dat"); return 0; }
        if (cc_read_header() && cc_alloc_index() &&
            cc_seek(CC_HEADER_SIZE) &&
            cc_read(s_index, s_index_cap * CC_ENTRY_SIZE))
        {
            /* File is valid and seed matches -- use it                    */
            if (s_index_cap < CC_INDEX_CAP) cc_upgrade_index();
            return s_hFile != INVALID_HANDLE_VALUE;
        }
        CloseHandle(s_hFile);
        s_hFile = INVALID_HANDLE_VALUE;
        if (s_index) { free(s_index); s_index = NULL; }
        Slot_FailRead("chunks.dat");
        return 0;
    }

    /* Create new file                                                     */
    s_hFile = CreateFileA(Slot_Path("chunks.dat"),
        GENERIC_READ | GENERIC_WRITE,
        0, NULL, CREATE_ALWAYS, 0, NULL);
    if (s_hFile == INVALID_HANDLE_VALUE) return 0;

    s_index_cap = CC_INDEX_CAP;
    s_data_start = CC_HEADER_SIZE + s_index_cap * CC_ENTRY_SIZE;
    s_chunk_count = 0;
    s_next_offset = s_data_start;

    if (!cc_alloc_index())  return 0;

    if (!cc_write_header()) return 0;
    if (!cc_blank_index())  return 0;

    return 1;
}

int ChunkCache_Entry(int i, int* p, int* q)
{
    if (!s_index || i < 0 || i >= s_index_cap) return -1;
    if (!(s_index[i].flags & CC_ENTRY_OCCUPIED) || s_index[i].size <= 0) return 0;
    *p = s_index[i].p;
    *q = s_index[i].q;
    return 1;
}

void ChunkCache_Shutdown(void)
{
    cc_finish_writes(1);
    if (s_hFile != INVALID_HANDLE_VALUE)
    {
        cc_write_header();  /* flush counts / next_offset                  */
        CloseHandle(s_hFile);
        s_hFile = INVALID_HANDLE_VALUE;
    }
    if (s_index) { free(s_index); s_index = NULL; }
}

/* =========================================================================
   Packed chunks
========================================================================= */

#define PACK_SCRATCH  (64 * 1024)       /* typical chunks need 5 to 15 KB   */
static unsigned char s_scratch[PACK_SCRATCH];

unsigned char* ChunkCache_Pack(const BlockGrid* g, int* size)
{
    unsigned char* out, * big;
    int n, cap;

    *size = 0;
    if (!g->data) return NULL;
    n = cc_rle_encode(g, s_scratch, PACK_SCRATCH);
    if (n > 0)
    {
        out = (unsigned char*)malloc((size_t)n);
        if (out) { memcpy(out, s_scratch, (size_t)n); *size = n; }
        return out;
    }

    /* Worst case: a new run at every block, plus the air above            */
    cap = GRID_LAYER * 2 * (g->top + 2) + 2 + WIDE_SLOTS * 2;
    big = (unsigned char*)malloc((size_t)cap);
    if (!big) return NULL;
    n = cc_rle_encode(g, big, cap);
    if (n <= 0) { free(big); return NULL; }
    *size = n;
    return big;
}

int ChunkCache_Unpack(const unsigned char* data, int size, BlockGrid* g)
{
    return cc_rle_decode(data, size, g);
}

int ChunkCache_Validate(const unsigned char* data, int size, int* top)
{
    int col, pos = 0;
    *top = 0;
    for (col = 0; col < GRID_LAYER; col++)
    {
        int y = 0;
        while (y < WORLD_Y_MAX)
        {
            if (pos + 2 > size || data[pos] == 0) return 0;
            y += data[pos];
            if (data[pos + 1] && y > *top) *top = y;
            pos += 2;
        }
        if (y != WORLD_Y_MAX) return 0;
    }
    return cc_wides(data + pos, size - pos) >= 0;
}

/* =========================================================================
   Background writes
   The RAM index is updated at once.  The job then writes the data, the
   index entry, and the header, in that order, so a power cut leaves the old
   entry in place.
========================================================================= */

typedef struct WriteJob {
    StreamJob        job;
    struct WriteJob* next;          /* newest first; main thread only      */
    int              p, q;
    int              slot;
    CCEntry          entry;
    unsigned char    header[CC_HEADER_SIZE];
    int              size;
    /* data follows */
} WriteJob;

static WriteJob* s_writes = NULL;

static int cc_run_write(StreamJob* job)
{
    WriteJob* w = (WriteJob*)job->user;
    return cc_seek(w->entry.offset) && cc_write(w + 1, w->size) &&
        cc_seek(cc_slot_offset(w->slot)) && cc_write(&w->entry, CC_ENTRY_SIZE) &&
        cc_seek(0) && cc_write(w->header, CC_HEADER_SIZE);
}

int ChunkCache_Write(int p, int q, const unsigned char* data, int size)
{
    CCEntry    e;
    WriteJob*  w, ** at;
    int empty, slot, room, is_new = 0;

    if (s_hFile == INVALID_HANDLE_VALUE || !s_index || size <= 0) return 0;

    slot = cc_find_slot(p, q, &empty);
    if (slot < 0)
    {
        if (empty < 0) return 0;                    /* index full          */
        slot = empty;
        is_new = 1;
        memset(&e, 0, sizeof(e));
    }
    else
    {
        e = s_index[slot];
    }

    w = (WriteJob*)malloc(sizeof(WriteJob) + (size_t)size);
    if (!w) return 0;

    /* This write replaces any older one for the same chunk                */
    for (at = &s_writes; *at; )
    {
        WriteJob* old = *at;
        if (old->p == p && old->q == q)
        {
            Stream_Cancel(&old->job);
            *at = old->next;
            free(old);
        }
        else
        {
            at = &old->next;
        }
    }

    /* Overwrite in place when the data fits, otherwise append             */
    room = e.size;
    if (e.flags & CC_ENTRY_PADDED)
        room = (e.size + CC_ALIGN - 1) & ~(CC_ALIGN - 1);
    if (is_new || room < size)
    {
        e.offset = s_next_offset;
        s_next_offset += (size + CC_ALIGN - 1) & ~(CC_ALIGN - 1);
        e.flags = CC_ENTRY_PADDED;
    }
    e.p = (short)p;
    e.q = (short)q;
    e.size = size;
    e.flags |= CC_ENTRY_OCCUPIED;
    s_index[slot] = e;
    if (is_new) s_chunk_count++;

    memset(w, 0, sizeof(WriteJob));
    w->p = p;
    w->q = q;
    w->slot = slot;
    w->entry = e;
    cc_fill_header(w->header);
    w->size = size;
    memcpy(w + 1, data, (size_t)size);
    w->job.run = cc_run_write;
    w->job.user = w;
    w->job.priority = STREAM_PRI_WRITE;
    w->next = s_writes;
    s_writes = w;
    Stream_Submit(&w->job);
    return 1;
}

int ChunkCache_ServiceWrites(void)
{
    WriteJob** at = &s_writes;
    int failed = 0;
    while (*at)
    {
        WriteJob* w = *at;
        int r = Stream_Result(&w->job);
        if (r > 0)
        {
            *at = w->next;
            free(w);
            continue;
        }
        if (r < 0)
        {
            failed = 1;
            Stream_Submit(&w->job);
        }
        at = &w->next;
    }
    return failed;
}

static void cc_finish_writes(int keep)
{
    while (s_writes)
    {
        WriteJob* w = s_writes;
        if (keep) Stream_Wait(&w->job);
        else      Stream_Cancel(&w->job);
        s_writes = w->next;
        free(w);
    }
}

/* =========================================================================
   Background reads
========================================================================= */

struct CCRead {
    StreamJob      job;
    int            offset, size;
    int            ready;           /* served from a pending write         */
    int            tries;
    int            damaged;         /* the file ends before the data does  */
    unsigned char* data;
};

static int cc_run_read(StreamJob* job)
{
    CCRead* r = (CCRead*)job->user;
    if (!cc_seek(r->offset)) return 0;
    if (cc_read(r->data, r->size)) return 1;
    r->damaged = s_short;
    return 0;
}

int ChunkCache_Has(int p, int q)
{
    int empty, slot = cc_find_slot(p, q, &empty);
    return slot >= 0 && s_index[slot].size > 0;
}

CCRead* ChunkCache_BeginRead(int p, int q)
{
    CCRead*   r;
    WriteJob* w;
    int       empty, slot;

    slot = cc_find_slot(p, q, &empty);
    if (slot < 0 || s_index[slot].size <= 0) return NULL;

    r = (CCRead*)calloc(1, sizeof(CCRead));
    if (!r) return NULL;
    r->offset = s_index[slot].offset;
    r->size = s_index[slot].size;
    r->data = (unsigned char*)malloc((size_t)r->size);
    if (!r->data) { free(r); return NULL; }

    for (w = s_writes; w; w = w->next)
    {
        if (w->p != p || w->q != q) continue;
        memcpy(r->data, w + 1, (size_t)r->size);
        r->ready = 1;
        return r;
    }

    r->job.run = cc_run_read;
    r->job.user = r;
    r->job.priority = STREAM_PRI_CHUNK;
    Stream_Submit(&r->job);
    return r;
}

int ChunkCache_PollRead(CCRead* r, unsigned char** data, int* size, int* top)
{
    int result = r->ready ? 1 : Stream_Result(&r->job);
    if (result == 0) return 0;
    if (result < 0 && r->tries < 3)
    {
        r->tries++;
        Stream_Submit(&r->job);
        return 0;
    }
    if (result < 0 && r->damaged) result = -2;
    if (result > 0 && !ChunkCache_Validate(r->data, r->size, top))
    {
        /* Wrong once may be a bad read.  Wrong every time is a bad file.  */
        if (!r->ready && r->tries < 3)
        {
            r->tries++;
            Stream_Submit(&r->job);
            return 0;
        }
        result = -2;
    }
    if (result > 0)
    {
        *data = r->data;
        *size = r->size;
    }
    else
    {
        free(r->data);
    }
    free(r);
    return result;
}

void ChunkCache_CancelRead(CCRead* r)
{
    if (!r->ready) Stream_Cancel(&r->job);
    free(r->data);
    free(r);
}

/* =========================================================================
   Save / Load player state
========================================================================= */

int ChunkCache_SaveState(CCSaveState* s)
{
    unsigned char buf[CS_SIZE];

    memset(buf, 0, CS_SIZE);
    buf[0] = CS_MAGIC_0; buf[1] = CS_MAGIC_1;
    buf[2] = CS_MAGIC_2; buf[3] = CS_MAGIC_3;

    {
        int v = CS_VERSION;
        memcpy(buf + 4, &v, 4);
    }
    memcpy(buf + 8, &s_seed, 4);
    memcpy(buf + 12, &s->x, 4);
    memcpy(buf + 16, &s->y, 4);
    memcpy(buf + 20, &s->z, 4);
    memcpy(buf + 24, &s->rx, 4);
    memcpy(buf + 28, &s->ry, 4);
    memcpy(buf + 32, &s->day_time, 4);

    Stream_SaveFile(Slot_Path("save.dat"), buf, CS_SIZE);
    return 1;
}

int ChunkCache_LoadState(CCSaveState* s)
{
    unsigned char buf[CS_SIZE];
    int got, stored_seed, ver;

    Stream_DrainWrites();
    if (Slot_ReadFile(Slot_Path("save.dat"), buf, CS_SIZE, &got) <= 0) return 0;
    memcpy(&ver, buf + 4, 4);
    memcpy(&stored_seed, buf + 8, 4);
    if (got != CS_SIZE || buf[0] != CS_MAGIC_0 || buf[1] != CS_MAGIC_1 ||
        buf[2] != CS_MAGIC_2 || buf[3] != CS_MAGIC_3 || ver != CS_VERSION ||
        stored_seed != s_seed)              /* of another world            */
    {
        Slot_SetAside(Slot_Path("save.dat"));
        return 0;
    }

    memcpy(&s->x, buf + 12, 4);
    memcpy(&s->y, buf + 16, 4);
    memcpy(&s->z, buf + 20, 4);
    memcpy(&s->rx, buf + 24, 4);
    memcpy(&s->ry, buf + 28, 4);
    memcpy(&s->day_time, buf + 32, 4);
    return 1;
}

void ChunkCache_DeleteAll(void)
{
    cc_finish_writes(0);
    Stream_DrainWrites();           /* a queued save.dat, for example      */
    if (s_hFile != INVALID_HANDLE_VALUE)
    {
        CloseHandle(s_hFile);
        s_hFile = INVALID_HANDLE_VALUE;
    }
    DeleteFileA(Slot_Path("chunks.dat"));
    DeleteFileA(Slot_Path("save.dat"));
}
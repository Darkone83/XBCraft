/*---------------------------------------------------------------------------
    XbCraft - slot.cpp
    See slot.h.
---------------------------------------------------------------------------*/

#include <xtl.h>
#include <stdlib.h>
#include <string.h>
#include "chunkcache.h"
#include "game.h"
#include "slot.h"
#include "stream.h"
#include "trace.h"

#define ROOT         "D:"
#define WORLDS_DIR   "D:\\worlds"
#define INFO_FILE    "world.dat"
#define MARKER_FILE  "upgrade.dat"      /* in a backup: put it back         */
#define MOVING_FILE  "moving.dat"       /* an old world is on its way here  */
#define SWAP_FILE    "swap.dat"         /* a complete copy waits here       */
#define SWAP_MAGIC   0x53425843         /* "CXBS"                           */
#define READ_TRIES   3
#define INFO_MAGIC   0x57425843         /* "CXBW"                           */
#define INFO_VERSION 1
#define COPY_SIZE    (64 * 1024)
#define FREE_SPARE   (4 * 1024 * 1024)  /* left over on the disk            */
#define PATH_SIZE    64

/* chunks.dat first: it is the largest, and the most likely to fail         */
static const char* const s_files[] = {
    "chunks.dat", "save.dat", "survival.dat", "chests.dat", "mobs.dat",
    "fires.dat", "furnaces.dat", "mode.dat", "craft.db", "kept.dat"
};
#define FILE_COUNT ((int)(sizeof(s_files) / sizeof(s_files[0])))
#define ALL_FILES  (FILE_COUNT + 1)     /* and world.dat, which is the last */
#define FILE_NAME(i) ((i) < FILE_COUNT ? s_files[i] : INFO_FILE)

static SlotInfo s_info[SLOT_COUNT];
static int      s_used[SLOT_COUNT];
static int      s_bad[SLOT_COUNT];      /* used, but world.dat is unreadable */
static int      s_slot = 0;
static char     s_problem[80] = "";
static char     s_damaged[80] = "";
static int      s_read_failed = 0;

/* =========================================================================
   Files
========================================================================= */

static void Join(char* out, const char* dir, const char* name)
{
    strcpy(out, dir);
    strcat(out, "\\");
    strcat(out, name);
}

static void DirOf(char* out, int slot, int backup)
{
    char number[2];
    number[0] = (char)('1' + slot);
    number[1] = '\0';
    Join(out, WORLDS_DIR, number);
    if (backup) strcat(out, "\\backup");
}

const char* Slot_Path(const char* file)
{
    static char s_path[8][PATH_SIZE];
    static int  s_next = 0;
    char  dir[PATH_SIZE];
    char* out = s_path[s_next];
    s_next = (s_next + 1) & 7;
    DirOf(dir, s_slot, 0);
    Join(out, dir, file);
    return out;
}

static void Problem(const char* name, const char* text)
{
    strcpy(s_problem, name);            /* names and texts are short        */
    strcat(s_problem, text);
    Trace(s_problem);
}

static const char* NameOf(const char* path)
{
    const char* name = path;
    for (; *path; path++) if (*path == '\\') name = path + 1;
    return name;
}

static void Unreadable(const char* path) { Problem(NameOf(path), " could not be read"); }

/* Open a file that may or may not be there.  *missing is 1 only if the disk
   says that there is no such file.  Any other failure is a file that exists
   and cannot be read, which must never be taken for a missing one.         */
static HANDLE OpenRead(const char* path, int* missing)
{
    HANDLE hf = INVALID_HANDLE_VALUE;
    DWORD  error;
    int    i;
    *missing = 0;
    for (i = 0; i < READ_TRIES; i++)
    {
        hf = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
        if (hf != INVALID_HANDLE_VALUE) return hf;
        error = GetLastError();
        if (error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND)
        {
            *missing = 1;
            return hf;
        }
    }
    Unreadable(path);
    return hf;
}

/* Returns the number of bytes, FILE_NONE, or FILE_UNREADABLE               */
#define FILE_NONE        (-1)
#define FILE_UNREADABLE  (-2)
static int SizeOf(const char* path)
{
    int    missing;
    HANDLE hf = OpenRead(path, &missing);
    DWORD  size;
    if (hf == INVALID_HANDLE_VALUE) return missing ? FILE_NONE : FILE_UNREADABLE;
    size = GetFileSize(hf, NULL);
    CloseHandle(hf);
    if (size == 0xFFFFFFFF) { Unreadable(path); return FILE_UNREADABLE; }
    return (int)size;
}

static int SizeIn(const char* dir, const char* name)
{
    char path[PATH_SIZE];
    Join(path, dir, name);
    return SizeOf(path);
}

/* Up to size bytes.  Returns 1, 0 if there is no such file, or -1           */
static int ReadWhole(const char* path, void* buf, int size, int* got)
{
    int i, missing;
    *got = 0;
    for (i = 0; i < READ_TRIES; i++)
    {
        HANDLE hf = OpenRead(path, &missing);
        DWORD  all, n = 0;
        int    ok;
        if (hf == INVALID_HANDLE_VALUE) return missing ? 0 : -1;
        all = GetFileSize(hf, NULL);
        ok = all != 0xFFFFFFFF && ReadFile(hf, buf, (DWORD)size, &n, NULL) &&
            n == (all < (DWORD)size ? all : (DWORD)size);
        CloseHandle(hf);
        if (ok) { *got = (int)n; return 1; }
    }
    Unreadable(path);
    return -1;
}

int Slot_ReadFile(const char* path, void* buf, int size, int* got)
{
    int r = ReadWhole(path, buf, size, got);
    if (r < 0) s_read_failed = 1;
    return r;
}

int         Slot_ReadFailed(void) { return s_read_failed; }
void        Slot_FailRead(const char* file) { s_read_failed = 1; Unreadable(file); }
const char* Slot_Problem(void) { return s_problem; }

/* name.dat -> name.cpy, for example */
static void WithEnding(char* out, const char* path, const char* ending)
{
    char* dot;
    strcpy(out, path);
    dot = strrchr(out, '.');
    if (dot) *dot = '\0';
    strcat(out, ending);
}

void Slot_SetAside(const char* path)
{
    char bad[PATH_SIZE];
    Stream_DrainWrites();
    WithEnding(bad, path, ".bad");
    DeleteFileA(bad);
    if (!MoveFileA(path, bad)) return;
    strcpy(s_damaged, NameOf(path));
    strcat(s_damaged, " was damaged. It was kept as ");
    strcat(s_damaged, NameOf(bad));
    Trace(s_damaged);
}

const char* Slot_TakeDamaged(void)
{
    static char s_text[sizeof(s_damaged)];
    if (!s_damaged[0]) return NULL;
    strcpy(s_text, s_damaged);
    s_damaged[0] = '\0';
    return s_text;
}

static void DeleteIn(const char* dir, const char* name)
{
    char path[PATH_SIZE];
    Join(path, dir, name);
    DeleteFileA(path);
}

static int WriteSmall(const char* dir, const char* name, const void* data, int size)
{
    char   path[PATH_SIZE];
    HANDLE hf;
    DWORD  n = 0;
    int    ok;
    Join(path, dir, name);
    hf = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hf == INVALID_HANDLE_VALUE) return 0;
    ok = WriteFile(hf, data, (DWORD)size, &n, NULL) && n == (DWORD)size;
    CloseHandle(hf);
    if (!ok) DeleteFileA(path);
    return ok;
}

/* Progress of the copy that runs now */
static SlotProgress s_progress = NULL;
static int          s_done = 0, s_total = 1;    /* in KB                   */

/* Copy file a to b.  Returns 1, 0 if there is no file a, or -1 if it failed.
   Does not touch b unless a can be opened.                                 */
static int CopyOne(const char* a, const char* b)
{
    HANDLE in, out;
    char*  buf;
    DWORD  got, put, size, total = 0;
    int    ok = 0, missing;

    in = OpenRead(a, &missing);
    if (in == INVALID_HANDLE_VALUE) return missing ? 0 : -1;
    size = GetFileSize(in, NULL);
    buf = (char*)malloc(COPY_SIZE);
    out = CreateFileA(b, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (!buf || out == INVALID_HANDLE_VALUE) Problem(NameOf(a), " could not be copied");
    else
        for (;;)
        {
            if (!ReadFile(in, buf, COPY_SIZE, &got, NULL)) { Unreadable(a); break; }
            if (!got)
            {
                /* A file that ends early was not read completely           */
                ok = total == size;
                if (!ok) Unreadable(a);
                break;
            }
            if (!WriteFile(out, buf, got, &put, NULL) || put != got)
            {
                Problem("The disk could not be written", "");
                break;
            }
            total += got;
            s_done += (int)(got / 1024);
            if (s_progress) s_progress(s_done, s_total);
        }
    if (out != INVALID_HANDLE_VALUE) CloseHandle(out);
    CloseHandle(in);
    free(buf);
    return ok ? 1 : -1;
}

/* KB in the files of a world, or -1 if one of them cannot be read          */
static int TotalOf(const char* dir)
{
    int i, size, kb = 0;
    for (i = 0; i < ALL_FILES; i++)
    {
        size = SizeIn(dir, FILE_NAME(i));
        if (size == FILE_UNREADABLE) return -1;
        if (size > 0) kb += size / 1024 + 1;
    }
    return kb;
}

static int Room(int kb)
{
    ULARGE_INTEGER room;
    if (!GetDiskFreeSpaceExA("D:\\", &room, NULL, NULL)) return 1;
    if (room.QuadPart >= (ULONGLONG)kb * 1024 + FREE_SPARE) return 1;
    Problem("Not enough disk space", "");
    return 0;
}

/* 1 if the folder holds a world that can be opened */
static int Whole(const char* dir)
{
    char path[PATH_SIZE];
    int  r;
    Join(path, dir, "chunks.dat");
    r = ChunkCache_Probe(path);
    if (r > 0) return 1;
    if (r == -1) { Unreadable(path); return 0; }
    if (r < -1) { Problem("chunks.dat is damaged", ""); return 0; }
    r = SizeIn(dir, "craft.db");                /* v1.1 had only this one   */
    if (r >= 0) return 1;
    if (r == FILE_NONE) Problem("chunks.dat is missing", "");
    return 0;
}

/* Copies of whole worlds come in two steps.  Stage() writes every file under
   a second name, such as chunks.cpy.  Until the last one is complete, the
   files that were there before are not touched.  swap.dat then says that the
   new set is complete, and FinishSwap() renames it into place.  If the power
   goes out in between, the next start finishes the job.                    */
typedef struct { int magic, files, check; } SwapFile;

static void StagedPath(char* out, const char* dir, const char* name)
{
    char path[PATH_SIZE];
    Join(path, dir, name);
    WithEnding(out, path, ".cpy");
}

static void ClearStaged(const char* dir)
{
    char path[PATH_SIZE];
    int  i;
    for (i = 0; i < ALL_FILES; i++) { StagedPath(path, dir, FILE_NAME(i)); DeleteFileA(path); }
}

/* Returns 0 if a complete copy is there but cannot be put in place yet      */
static int FinishSwap(const char* dir)
{
    char     a[PATH_SIZE], b[PATH_SIZE];
    SwapFile swap;
    int      i, n, r;

    Join(a, dir, SWAP_FILE);
    r = ReadWhole(a, &swap, sizeof(swap), &n);
    if (r == 0) return 1;
    if (r < 0) return 0;
    if (n != sizeof(swap) || swap.magic != SWAP_MAGIC || swap.check != ~swap.files)
    {
        /* The power went out while it was written: the old files are intact */
        DeleteFileA(a);
        ClearStaged(dir);
        return 1;
    }
    for (i = 0; i < ALL_FILES; i++)
    {
        Join(b, dir, FILE_NAME(i));
        if (!(swap.files & (1 << i))) { DeleteFileA(b); continue; }
        StagedPath(a, dir, FILE_NAME(i));
        r = SizeOf(a);
        if (r == FILE_NONE) continue;           /* in place already          */
        if (r < 0) return 0;
        DeleteFileA(b);
        if (!MoveFileA(a, b)) { Problem(FILE_NAME(i), " could not be replaced"); return 0; }
    }
    DeleteIn(dir, SWAP_FILE);
    return 1;
}

static int FinishSaves(const char* dir);

static int CopyWorld(const char* from, const char* to, SlotProgress progress)
{
    char     a[PATH_SIZE], b[PATH_SIZE];
    SwapFile swap;
    int      i, r = 1, kb;

    if (!FinishSwap(to) || !FinishSaves(to) || !FinishSaves(from) || !Whole(from)) return 0;
    ClearStaged(to);                            /* of an interrupted copy    */
    kb = TotalOf(from);
    if (kb < 0 || !Room(kb)) return 0;
    s_progress = progress;
    s_done = 0;
    s_total = kb > 0 ? kb : 1;
    swap.magic = SWAP_MAGIC;
    swap.files = 0;
    for (i = 0; i < ALL_FILES && r >= 0; i++)
    {
        Join(a, from, FILE_NAME(i));
        StagedPath(b, to, FILE_NAME(i));
        r = CopyOne(a, b);
        if (r > 0) swap.files |= 1 << i;
    }
    s_progress = NULL;
    swap.check = ~swap.files;
    if (r >= 0 && !WriteSmall(to, SWAP_FILE, &swap, sizeof(swap)))
    {
        Problem("The disk could not be written", "");
        r = -1;
    }
    if (r < 0) { ClearStaged(to); return 0; }
    return FinishSwap(to);
}

/* Complete or drop saves that were interrupted.  Returns 0 if one is complete
   but cannot be put in place yet.                                          */
static int FinishSaves(const char* dir)
{
    char path[PATH_SIZE], part[PATH_SIZE];
    int  i, ok = 1;
    for (i = 1; i < ALL_FILES; i++)     /* chunks.dat is not saved this way  */
    {
        Join(path, dir, FILE_NAME(i));
        if (!Stream_FinishFile(path)) { Problem(FILE_NAME(i), " could not be replaced"); ok = 0; }
        WithEnding(part, path, ".tmp");
        DeleteFileA(part);
    }
    return ok;
}

/* Drop them all, where the files are about to be replaced or deleted        */
static void ClearSaves(const char* dir)
{
    char path[PATH_SIZE], part[PATH_SIZE];
    int  i;
    for (i = 1; i < ALL_FILES; i++)
    {
        Join(path, dir, FILE_NAME(i));
        WithEnding(part, path, ".new");
        DeleteFileA(part);
        WithEnding(part, path, ".tmp");
        DeleteFileA(part);
    }
}

static void DeleteWorld(const char* dir)
{
    char path[PATH_SIZE], bad[PATH_SIZE];
    int  i;
    DeleteIn(dir, SWAP_FILE);           /* or the next start brings it back  */
    ClearSaves(dir);
    DeleteIn(dir, INFO_FILE);
    for (i = 0; i < FILE_COUNT; i++)
    {
        Join(path, dir, s_files[i]);
        DeleteFileA(path);
        WithEnding(bad, path, ".bad");
        DeleteFileA(bad);
    }
    ClearStaged(dir);
    DeleteIn(dir, "chunks.new");
}

/* =========================================================================
   world.dat
========================================================================= */

/* Returns 1, 0 if the slot is free, or -1 if it is in use but unreadable    */
static int ReadInfo(const char* dir, SlotInfo* info)
{
    char path[PATH_SIZE];
    int  i, n, r;

    Join(path, dir, INFO_FILE);
    r = ReadWhole(path, info, sizeof(*info), &n);
    /* The files of an old world that has not arrived completely             */
    if (r == 0 && SizeIn(dir, MOVING_FILE) != FILE_NONE) r = -1;
    if (r == 0) return 0;
    if (r < 0 || n != sizeof(*info) || info->magic != INFO_MAGIC || info->version != INFO_VERSION)
    {
        /* The world itself may be fine, so do not hide it                  */
        memset(info, 0, sizeof(*info));
        info->magic = INFO_MAGIC;
        info->version = INFO_VERSION;
        strcpy(info->name, r < 0 ? "Unreadable world" : "Recovered world");
    }
    info->name[SLOT_NAME_MAX] = '\0';
    for (i = 0; info->name[i]; i++)
        if (info->name[i] < 32 || info->name[i] > 126) info->name[i] = '?';
    if (info->picture < 0 || info->picture > 4) info->picture = 0;
    return r;
}

static void ReadSlot(int slot)
{
    char dir[PATH_SIZE];
    int  r;
    DirOf(dir, slot, 0);
    r = ReadInfo(dir, &s_info[slot]);
    s_used[slot] = r != 0;
    s_bad[slot] = r < 0;
}

static void ReadAll(void)
{
    int i;
    for (i = 0; i < SLOT_COUNT; i++) ReadSlot(i);
}

static int NextStamp(void)
{
    int i, top = 0;
    for (i = 0; i < SLOT_COUNT; i++)
        if (s_used[i] && s_info[i].stamp > top) top = s_info[i].stamp;
    return top + 1;
}

static void SetName(SlotInfo* info, const char* name)
{
    int i;
    for (i = 0; i < SLOT_NAME_MAX && name[i]; i++) info->name[i] = name[i];
    while (i > 0 && info->name[i - 1] == ' ') i--;
    if (!i) { strcpy(info->name, "World"); return; }
    info->name[i] = '\0';
}

static int WriteInfo(int slot)
{
    char dir[PATH_SIZE], path[PATH_SIZE];
    DirOf(dir, slot, 0);
    Join(path, dir, INFO_FILE);
    return Stream_WriteFile(path, &s_info[slot], sizeof(SlotInfo));
}

int Slot_Current(void) { return s_slot; }
void Slot_Select(int slot) { if (slot >= 0 && slot < SLOT_COUNT) s_slot = slot; }

const SlotInfo* Slot_Info(int slot)
{
    return slot >= 0 && slot < SLOT_COUNT && s_used[slot] ? &s_info[slot] : NULL;
}

void Slot_Begin(const char* name, int seed, int mode)
{
    SlotInfo* info = &s_info[s_slot];
    memset(info, 0, sizeof(*info));
    info->magic = INFO_MAGIC;
    info->version = INFO_VERSION;
    SetName(info, name);
    s_bad[s_slot] = 0;
    s_read_failed = 0;
    info->seed = seed;
    info->mode = mode;
    info->days = 1;
    /* The slot counts as used from the first save on                       */
}

void Slot_Save(int picture, int days, int seconds)
{
    SlotInfo* info = &s_info[s_slot];
    if (!info->magic) Slot_Begin("World", 0, 0);
    info->picture = picture;
    info->days = days;
    info->seconds = seconds;
    s_used[s_slot] = 0;                 /* not against itself              */
    info->stamp = NextStamp();
    s_used[s_slot] = 1;
    Stream_SaveFile(Slot_Path(INFO_FILE), info, (int)sizeof(*info));
}

int Slot_Rename(int slot, const char* name)
{
    SlotInfo old;
    if (!Slot_Info(slot)) return 0;
    Stream_DrainWrites();
    /* Writing the name also writes the rest of world.dat                    */
    if (s_bad[slot]) { ReadSlot(slot); if (s_bad[slot]) return 0; }
    old = s_info[slot];
    memset(s_info[slot].name, 0, sizeof(s_info[slot].name));
    SetName(&s_info[slot], name);
    if (WriteInfo(slot)) return 1;
    s_info[slot] = old;                 /* the old name is still on the disk */
    return 0;
}

/* =========================================================================
   Whole worlds
========================================================================= */

static int Recover(const char* dir, const char* backup);

/* Finish what was interrupted in a slot, before its files are used.  Returns
   0 if that is still not possible.                                          */
static int Settle(int slot)
{
    char a[PATH_SIZE], b[PATH_SIZE];
    DirOf(a, slot, 0);
    DirOf(b, slot, 1);
    return FinishSwap(a) && FinishSwap(b) && Recover(a, b) >= 0 && FinishSaves(a);
}

int Slot_Copy(int from, int to, SlotProgress progress)
{
    char a[PATH_SIZE], b[PATH_SIZE];
    int  ok;
    if (!Slot_Info(from) || Slot_Info(to) || from == to) return 0;
    Stream_DrainWrites();
    DirOf(a, from, 0);
    DirOf(b, to, 0);
    ok = Settle(from) && CopyWorld(a, b, progress);
    ReadAll();
    if (ok)
    {
        /* Tell them apart                                                  */
        char name[SLOT_NAME_MAX + 8];
        strcpy(name, s_info[to].name);
        name[SLOT_NAME_MAX - 5] = '\0';
        strcat(name, " copy");
        Slot_Rename(to, name);
    }
    return ok;
}

/* If it fails, the backup from before is still there                        */
int Slot_Backup(int slot, SlotProgress progress)
{
    char a[PATH_SIZE], b[PATH_SIZE];
    Stream_DrainWrites();
    DirOf(a, slot, 0);
    DirOf(b, slot, 1);
    CreateDirectoryA(b, NULL);
    return Settle(slot) && CopyWorld(a, b, progress);
}

int Slot_HasBackup(int slot)
{
    char b[PATH_SIZE];
    DirOf(b, slot, 1);
    return SizeIn(b, INFO_FILE) != FILE_NONE;
}

/* If it fails, the world is still as it was                                 */
int Slot_Restore(int slot, SlotProgress progress)
{
    char a[PATH_SIZE], b[PATH_SIZE];
    Stream_DrainWrites();
    DirOf(a, slot, 0);
    DirOf(b, slot, 1);
    if (!FinishSwap(a) || !FinishSwap(b)) return 0;
    if (!CopyWorld(b, a, progress)) return 0;
    DeleteIn(b, MARKER_FILE);
    ReadAll();
    return 1;
}

static int MoveOldWorld(void);

int Slot_Check(int slot)
{
    char  dir[PATH_SIZE], path[PATH_SIZE];
    char* buf;
    int   i, ok;

    s_read_failed = 0;
    s_problem[0] = '\0';
    Stream_DrainWrites();
    DirOf(dir, slot, 0);
    if (!Settle(slot)) return 0;
    if (SizeIn(dir, MOVING_FILE) != FILE_NONE && !MoveOldWorld()) return 0;
    if (s_bad[slot]) { ReadSlot(slot); if (s_bad[slot]) return 0; }
    ChunkCache_Recover(dir);
    if (!Whole(dir)) return 0;
    /* Read the small files to the end.  chunks.dat is too large for that, so
       each chunk of it is checked when it is needed.                        */
    buf = (char*)malloc(COPY_SIZE);
    if (!buf) { Problem("Not enough memory", ""); return 0; }
    for (i = 1, ok = 1; i < ALL_FILES && ok; i++)
    {
        HANDLE hf;
        DWORD  n, total = 0, size;
        int    missing;
        Join(path, dir, FILE_NAME(i));
        hf = OpenRead(path, &missing);
        if (hf == INVALID_HANDLE_VALUE) { ok = missing; continue; }
        size = GetFileSize(hf, NULL);
        while ((ok = ReadFile(hf, buf, COPY_SIZE, &n, NULL)) != 0 && n) total += n;
        CloseHandle(hf);
        ok = ok && total == size;
        if (!ok) Unreadable(path);
    }
    free(buf);
    return ok;
}

void Slot_Erase(int slot)
{
    char dir[PATH_SIZE];
    Stream_DrainWrites();
    DirOf(dir, slot, 0);
    DeleteWorld(dir);
    DeleteIn(dir, MOVING_FILE);
    s_used[slot] = 0;
}

void Slot_Delete(int slot)
{
    char dir[PATH_SIZE];
    Slot_Erase(slot);
    DirOf(dir, slot, 1);
    DeleteIn(dir, MARKER_FILE);
    DeleteWorld(dir);
    memset(&s_info[slot], 0, sizeof(SlotInfo));
}

/* =========================================================================
   Upgrades of older worlds
========================================================================= */

int Slot_UpgradeBegin(void)
{
    char a[PATH_SIZE], b[PATH_SIZE];
    int  kb;
    DirOf(a, s_slot, 0);
    DirOf(b, s_slot, 1);
    kb = TotalOf(a);
    /* Once for the copy, and once for chunks that grow and move            */
    if (kb < 0 || !Room(kb * 2)) return 0;
    return Slot_Backup(s_slot, NULL) && WriteSmall(b, MARKER_FILE, "XbCraft", 7);
}

void Slot_UpgradeDone(void)
{
    char b[PATH_SIZE];
    DirOf(b, s_slot, 1);
    Stream_DrainWrites();
    DeleteIn(b, MARKER_FILE);
}

/* Put a marked backup back, in place: the files there are of no use, and the
   disk may be full.  If this fails, the marker stays, and it is done again
   before the world can be opened.  Returns 1, 0 if there was nothing to do,
   or -1.                                                                   */
static int Recover(const char* dir, const char* backup)
{
    char a[PATH_SIZE], b[PATH_SIZE];
    int  i, r = SizeIn(backup, MARKER_FILE);
    if (r == FILE_NONE) return 0;
    if (r < 0) return -1;
    Trace("slot: restoring the backup");
    if (!Whole(backup) || TotalOf(backup) < 0) return -1;
    ClearSaves(dir);
    for (i = 0; i < ALL_FILES; i++)
    {
        Join(a, backup, FILE_NAME(i));
        Join(b, dir, FILE_NAME(i));
        r = CopyOne(a, b);
        if (r < 0) return -1;
        if (r == 0) DeleteFileA(b);
    }
    DeleteIn(backup, MARKER_FILE);
    return 1;
}

int Slot_UpgradeUndo(void)
{
    char a[PATH_SIZE], b[PATH_SIZE];
    DirOf(a, s_slot, 0);
    DirOf(b, s_slot, 1);
    return Recover(a, b) > 0;
}

/* =========================================================================
   Start
========================================================================= */

/* Up to v2.0.1, the one world was next to the game itself.  Returns 0
   if some of it could not be moved.  What is left stays where it is, and is
   moved later.                                                             */
static int MoveOldWorld(void)
{
    char dir[PATH_SIZE], a[PATH_SIZE], b[PATH_SIZE];
    int  i, n, r, slot = -1, moving = 0;
    char mode = 0;

    for (i = 0; i < SLOT_COUNT; i++)
    {
        DirOf(dir, i, 0);
        if (SizeIn(dir, MOVING_FILE) == FILE_NONE) continue;
        slot = i;
        moving = 1;
        break;
    }
    if (!moving)
    {
        if (SizeIn(ROOT, "chunks.dat") == FILE_NONE && SizeIn(ROOT, "craft.db") == FILE_NONE) return 1;
        /* Begin only if all of it can be read                               */
        if (TotalOf(ROOT) < 0) return 0;
        for (i = 0; i < SLOT_COUNT && slot < 0; i++)
            if (!s_used[i]) slot = i;
        if (slot < 0) { Trace("slot: no free slot for the old world"); return 0; }
        Slot_Erase(slot);
    }
    Trace("slot: moving the old world");
    DirOf(dir, slot, 0);
    if (!moving && !WriteSmall(dir, MOVING_FILE, "XbCraft", 7)) return 0;
    for (i = 0; i < FILE_COUNT; i++)
    {
        r = SizeIn(ROOT, s_files[i]);
        if (r == FILE_NONE) continue;                   /* none, or moved   */
        if (r < 0) return 0;
        Join(a, ROOT, s_files[i]);
        Join(b, dir, s_files[i]);
        DeleteFileA(b);
        if (MoveFileA(a, b)) continue;
        if (CopyOne(a, b) <= 0) { DeleteFileA(b); return 0; }
        DeleteFileA(a);
    }
    s_slot = slot;
    Slot_Begin("My world", 0, MODE_CREATIVE);
    ChunkCache_StoredSeed(&s_info[slot].seed);
    /* The first byte of mode.dat is the mode                               */
    if (ReadWhole(Slot_Path("mode.dat"), &mode, 1, &n) < 0) return 0;
    s_info[slot].mode = mode == MODE_SURVIVAL ? MODE_SURVIVAL : MODE_CREATIVE;
    s_info[slot].stamp = NextStamp();
    if (!WriteInfo(slot)) return 0;
    s_used[slot] = 1;
    DeleteIn(dir, MOVING_FILE);
    return 1;
}

void Slot_Init(void)
{
    char dir[PATH_SIZE], backup[PATH_SIZE];
    int  i, best = -1;

    CreateDirectoryA(WORLDS_DIR, NULL);         /* they may be there already */
    for (i = 0; i < SLOT_COUNT; i++)
    {
        DirOf(dir, i, 0);
        CreateDirectoryA(dir, NULL);
        DirOf(backup, i, 1);
        /* What an interrupted copy left only takes up room                 */
        if (FinishSwap(dir)) ClearStaged(dir);
        if (FinishSwap(backup)) { ClearStaged(backup); Recover(dir, backup); }
        FinishSaves(dir);
    }
    Recover(ROOT, "D:\\backup");                /* an upgrade up to v2.0.1   */
    ReadAll();
    if (!MoveOldWorld()) ReadAll();             /* the slot is not free      */
    for (i = 0; i < SLOT_COUNT; i++)
        if (s_used[i] && (best < 0 || s_info[i].stamp > s_info[best].stamp)) best = i;
    s_slot = best < 0 ? 0 : best;
}

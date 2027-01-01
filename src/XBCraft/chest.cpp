/*---------------------------------------------------------------------------
    XbCraft - chest.cpp
    See chest.h.
---------------------------------------------------------------------------*/

#include <xtl.h>
#include <string.h>
#include "chest.h"
#include "item.h"
#include "stream.h"

#define CHEST_PATH     "D:\\chests.dat"
#define CHEST_MAGIC    0x43425843       /* "CXBC"                           */
#define CHEST_VERSION  1

typedef struct { int used, x, y, z; ItemStack slot[CHEST_SLOTS]; } Chest;
typedef struct { int magic, version, seed, size; Chest chest[CHEST_MAX]; } ChestFile;

/* File scope: the main thread stack is only 64 KB */
static ChestFile s_file;
#define s_chest s_file.chest

static int Empty(const Chest* c)
{
    int i;
    for (i = 0; i < CHEST_SLOTS; i++)
        if (c->slot[i].id) return 0;
    return 1;
}

static Chest* Find(int x, int y, int z)
{
    int i;
    for (i = 0; i < CHEST_MAX; i++)
        if (s_chest[i].used && s_chest[i].x == x && s_chest[i].y == y &&
            s_chest[i].z == z) return &s_chest[i];
    return NULL;
}

void Chest_Clear(void) { memset(&s_file, 0, sizeof(s_file)); }

ItemStack* Chest_Open(int x, int y, int z)
{
    Chest* c = Find(x, y, z);
    int i;
    if (c) return c->slot;
    for (i = 0; i < CHEST_MAX; i++)
    {
        c = &s_chest[i];
        if (c->used && !Empty(c)) continue;
        memset(c, 0, sizeof(*c));
        c->used = 1;
        c->x = x; c->y = y; c->z = z;
        return c->slot;
    }
    return NULL;
}

int Chest_IsEmpty(int x, int y, int z)
{
    const Chest* c = Find(x, y, z);
    return !c || Empty(c);
}

void Chest_Save(int seed)
{
    s_file.magic = CHEST_MAGIC;
    s_file.version = CHEST_VERSION;
    s_file.seed = seed;
    s_file.size = (int)sizeof(s_file);
    Stream_SaveFile(CHEST_PATH, &s_file, (int)sizeof(s_file));
}

int Chest_Load(int seed)
{
    HANDLE hf;
    DWORD  n = 0;
    int    i, k;

    Chest_Clear();
    Stream_DrainWrites();
    hf = CreateFileA(CHEST_PATH, GENERIC_READ, FILE_SHARE_READ, NULL,
        OPEN_EXISTING, 0, NULL);
    if (hf == INVALID_HANDLE_VALUE) return 0;
    if (!ReadFile(hf, &s_file, sizeof(s_file), &n, NULL)) n = 0;
    CloseHandle(hf);
    if (n != sizeof(s_file) || s_file.magic != CHEST_MAGIC ||
        s_file.version != CHEST_VERSION || s_file.seed != seed ||
        s_file.size != (int)sizeof(s_file))
    {
        Chest_Clear();
        return 0;
    }
    for (i = 0; i < CHEST_MAX; i++)
        for (k = 0; k < CHEST_SLOTS; k++)
            if (s_chest[i].slot[k].id >= ITEM_LIMIT || s_chest[i].slot[k].count == 0)
                memset(&s_chest[i].slot[k], 0, sizeof(ItemStack));
    return 1;
}

void Chest_DeleteSave(void)
{
    Chest_Clear();
    Stream_DrainWrites();
    DeleteFileA(CHEST_PATH);
}

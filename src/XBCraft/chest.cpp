/*---------------------------------------------------------------------------
    XbCraft - chest.cpp
    See chest.h.
---------------------------------------------------------------------------*/

#include <xtl.h>
#include <string.h>
#include "chest.h"
#include "item.h"
#include "stream.h"
#include "slot.h"

#define CHEST_PATH     Slot_Path("chests.dat")
#define CHEST_MAGIC    0x43425843       /* "CXBC"                           */
#define CHEST_VERSION  2

typedef struct { int used, x, y, z; ItemStack slot[CHEST_SLOTS]; } Chest;
typedef struct { int magic, version, seed, size; Chest chest[CHEST_MAX]; } ChestFile;

/* Version 1, up to v1.11.1, had ids of one byte                            */
typedef struct { unsigned char id, count; unsigned short wear; } OldStack;
typedef struct { int used, x, y, z; OldStack slot[CHEST_SLOTS]; } OldChest;
#define OLD_SIZE ((int)(4 * sizeof(int) + CHEST_MAX * sizeof(OldChest)))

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

void Chest_Lift(int dy)
{
    int i;
    for (i = 0; i < CHEST_MAX; i++) if (s_chest[i].used) s_chest[i].y += dy;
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
    int i, k, n;

    Chest_Clear();
    Stream_DrainWrites();
    if (Slot_ReadFile(CHEST_PATH, &s_file, sizeof(s_file), &n) <= 0) { Chest_Clear(); return 0; }
    if (n == (int)OLD_SIZE && s_file.version == 1 && s_file.size == OLD_SIZE)
    {
        /* Widen in place, from the last one down, because each new entry is
           larger than the old one                                          */
        const OldChest* from = (const OldChest*)&s_file.chest[0];
        for (i = CHEST_MAX - 1; i >= 0; i--)
        {
            OldChest o = from[i];
            Chest*   c = &s_chest[i];
            c->used = o.used; c->x = o.x; c->y = o.y; c->z = o.z;
            for (k = 0; k < CHEST_SLOTS; k++)
            {
                c->slot[k].id = o.slot[k].id;
                c->slot[k].count = o.slot[k].count;
                c->slot[k].wear = o.slot[k].wear;
            }
        }
        s_file.version = CHEST_VERSION;
        s_file.size = (int)sizeof(s_file);
        n = sizeof(s_file);
    }
    if (n != sizeof(s_file) || s_file.magic != CHEST_MAGIC ||
        s_file.version != CHEST_VERSION || s_file.seed != seed ||
        s_file.size != (int)sizeof(s_file))
    {
        Chest_Clear();
        Slot_SetAside(CHEST_PATH);
        return 0;
    }
    for (i = 0; i < CHEST_MAX; i++)
        for (k = 0; k < CHEST_SLOTS; k++)
            if (!is_item(s_chest[i].slot[k].id) || s_chest[i].slot[k].count == 0)
                memset(&s_chest[i].slot[k], 0, sizeof(ItemStack));
    return 1;
}

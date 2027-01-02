/*---------------------------------------------------------------------------
    XbCraft - smelt.cpp
    See smelt.h.
---------------------------------------------------------------------------*/

#include <xtl.h>
#include <string.h>
#include "chunks.h"
#include "item.h"
#include "slot.h"
#include "smelt.h"
#include "stream.h"

#define SMELT_PATH     Slot_Path("furnaces.dat")
#define SMELT_MAGIC    0x47425843       /* "CXBG"                           */
#define SMELT_VERSION  1

typedef struct { int magic, version, seed, size; Furnace furnace[FURNACE_MAX]; } SmeltFile;

/* File scope: the main thread stack is only 64 KB */
static SmeltFile s_file;
#define s_furnace s_file.furnace

static int Idle(const Furnace* f)
{
    return !f->slot[0].id && !f->slot[1].id && !f->slot[2].id && f->burn <= 0.0f;
}

static Furnace* Find(int x, int y, int z)
{
    int i;
    for (i = 0; i < FURNACE_MAX; i++)
        if (s_furnace[i].used && s_furnace[i].x == x && s_furnace[i].y == y &&
            s_furnace[i].z == z) return &s_furnace[i];
    return NULL;
}

void Smelt_Clear(void) { memset(&s_file, 0, sizeof(s_file)); }

Furnace* Smelt_Open(int x, int y, int z)
{
    Furnace* f = Find(x, y, z);
    int i;
    if (f) return f;
    for (i = 0; i < FURNACE_MAX; i++)
    {
        f = &s_furnace[i];
        if (f->used && !Idle(f)) continue;
        memset(f, 0, sizeof(*f));
        f->used = 1;
        f->x = x; f->y = y; f->z = z;
        return f;
    }
    return NULL;
}

int Smelt_IsEmpty(int x, int y, int z)
{
    const Furnace* f = Find(x, y, z);
    return !f || (!f->slot[0].id && !f->slot[1].id && !f->slot[2].id);
}

int Smelt_Ready(const Furnace* f)
{
    int out = Surv_SmeltsTo(f->slot[SMELT_IN].id);
    const ItemStack* to = &f->slot[SMELT_OUT];
    return out && (!to->id || (to->id == out && to->count < STACK_MAX));
}

static void TakeOne(ItemStack* s)
{
    if (--s->count == 0) memset(s, 0, sizeof(*s));
}

static void Work(Furnace* f, float dt)
{
    int ready = Smelt_Ready(f);

    if (f->burn <= 0.0f)
    {
        float burns = Surv_FuelSeconds(f->slot[SMELT_FUEL].id);
        if (!ready || burns <= 0.0f)
        {
            /* It cools down, and the work on the item is lost little by
               little                                                       */
            f->burn = 0.0f;
            f->done -= dt * 2.0f;
            if (f->done < 0.0f || !f->slot[SMELT_IN].id) f->done = 0.0f;
            return;
        }
        TakeOne(&f->slot[SMELT_FUEL]);
        f->burn = f->burn_full = burns;
    }
    f->burn -= dt;
    if (!ready) { f->done = 0.0f; return; }
    f->done += dt;
    if (f->done < Surv_SmeltSeconds(f->slot[SMELT_IN].id)) return;
    f->done = 0.0f;
    f->slot[SMELT_OUT].id = (unsigned short)Surv_SmeltsTo(f->slot[SMELT_IN].id);
    f->slot[SMELT_OUT].count++;
    TakeOne(&f->slot[SMELT_IN]);
}

/* The front glows while it burns */
static void ShowFire(const Furnace* f)
{
    int w, want;
    if (!Chunks_IsLoaded(f->x, f->z)) return;
    w = Chunks_GetBlock(f->x, f->y, f->z);
    if (block_kind(w) != FURNACE) return;
    want = furnace_lit(w, f->burn > 0.0f);
    if (want != w) Chunks_SetBlockLater(f->x, f->y, f->z, want);
}

void Smelt_Update(float dt)
{
    int i;
    for (i = 0; i < FURNACE_MAX; i++)
        if (s_furnace[i].used)
        {
            Work(&s_furnace[i], dt);
            ShowFire(&s_furnace[i]);
        }
}

void Smelt_Skip(float seconds)
{
    for (; seconds > 0.0f; seconds -= 0.25f) Smelt_Update(0.25f);
}

/* =========================================================================
   Saving
========================================================================= */

void Smelt_Save(int seed)
{
    s_file.magic = SMELT_MAGIC;
    s_file.version = SMELT_VERSION;
    s_file.seed = seed;
    s_file.size = (int)sizeof(s_file);
    Stream_SaveFile(SMELT_PATH, &s_file, (int)sizeof(s_file));
}

int Smelt_Load(int seed)
{
    int i, k, n;

    Smelt_Clear();
    Stream_DrainWrites();
    if (Slot_ReadFile(SMELT_PATH, &s_file, sizeof(s_file), &n) <= 0) { Smelt_Clear(); return 0; }
    if (n != sizeof(s_file) || s_file.magic != SMELT_MAGIC || s_file.version != SMELT_VERSION ||
        s_file.seed != seed || s_file.size != (int)sizeof(s_file))
    {
        Smelt_Clear();
        Slot_SetAside(SMELT_PATH);
        return 0;
    }
    for (i = 0; i < FURNACE_MAX; i++)
    {
        Furnace* f = &s_furnace[i];
        for (k = 0; k < SMELT_SLOTS; k++)
            if (!is_item(f->slot[k].id) || f->slot[k].count == 0 || f->slot[k].count > STACK_MAX)
                memset(&f->slot[k], 0, sizeof(ItemStack));
        if (!(f->burn >= 0.0f && f->burn <= 1000.0f)) f->burn = 0.0f;
        if (!(f->burn_full >= f->burn)) f->burn_full = f->burn;
        if (!(f->done >= 0.0f && f->done <= 1000.0f)) f->done = 0.0f;
    }
    return 1;
}

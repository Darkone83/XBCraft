/*---------------------------------------------------------------------------
    XbCraft - drops.cpp
    Items on the ground.  See drops.h.
---------------------------------------------------------------------------*/

#include <xtl.h>
#include <math.h>
#include <string.h>
#include "config.h"
#include "drops.h"
#include "chunks.h"
#include "item.h"
#include "mob.h"
#include "survival.h"
#include "util.h"
#include "voxel.h"

#define DROP_SECONDS    300.0f
#define PICKUP_DELAY    0.5f
#define PICKUP_RANGE    1.6f
#define MERGE_RANGE     1.5f
#define DROP_HALF       0.15f
#define CUBE_SIZE       0.26f
#define FLAT_SIZE       0.42f
#define ARROW_SIZE      0.55f
#define DRAW_RANGE      40.0f
#define ARROW_MAX       12

typedef struct {
    int   id, count;
    float pos[3], vel[3], age;
} Drop;

typedef struct { float pos[3], vel[3]; } Flight;

static Drop     s_drop[DROP_MAX];
static Flight   s_arrow[ARROW_MAX];
static int      s_arrows = 0;

void Drop_Clear(void) { memset(s_drop, 0, sizeof(s_drop)); }

void Drop_Lift(float dy)
{
    int i;
    for (i = 0; i < DROP_MAX; i++) s_drop[i].pos[1] += dy;
}

void Drop_Add(int id, int count, float x, float y, float z)
{
    Drop* d = NULL;
    int   i;

    if (!is_item(id) || count <= 0) return;
    for (i = 0; i < DROP_MAX; i++)
    {
        Drop* o = &s_drop[i];
        if (o->id == id && o->count + count <= STACK_MAX &&
            fabsf(o->pos[0] - x) < MERGE_RANGE &&
            fabsf(o->pos[1] - y) < MERGE_RANGE &&
            fabsf(o->pos[2] - z) < MERGE_RANGE)
        {
            o->count += count;
            o->age = 0.0f;
            return;
        }
    }
    /* A free slot, or else the oldest item */
    for (i = 0; i < DROP_MAX; i++)
    {
        if (!s_drop[i].id) { d = &s_drop[i]; break; }
        if (!d || s_drop[i].age > d->age) d = &s_drop[i];
    }
    memset(d, 0, sizeof(*d));
    d->id = id;
    d->count = count;
    d->pos[0] = x; d->pos[1] = y; d->pos[2] = z;
    d->vel[1] = 3.0f;
}

void Drop_Arrow(const float* pos, const float* vel)
{
    Flight* f;
    if (s_arrows >= ARROW_MAX) return;
    f = &s_arrow[s_arrows++];
    memcpy(f->pos, pos, sizeof(f->pos));
    memcpy(f->vel, vel, sizeof(f->vel));
}

int Drop_Update(float dt, float px, float py, float pz)
{
    int i, k, result = 0;

    for (i = 0; i < DROP_MAX; i++)
    {
        Drop* d = &s_drop[i];
        float dx, dy, dz, dist, delta[3];
        int   hits, left;

        if (!d->id) continue;
        if (!Chunks_IsLoaded(FastFloor(d->pos[0] + 0.5f), FastFloor(d->pos[2] + 0.5f)))
            continue;
        d->age += dt;
        if (d->age > DROP_SECONDS) { d->id = 0; continue; }

        dx = px - d->pos[0];
        dy = py + 0.6f - d->pos[1];
        dz = pz - d->pos[2];
        dist = sqrtf(dx * dx + dy * dy + dz * dz);
        if (d->age > PICKUP_DELAY && dist < PICKUP_RANGE)
        {
            left = Surv_AddItem(d->id, d->count);
            if (left < d->count) result = d->id;
            else if (!result) result = -1;
            d->count = left;
            if (!left) { d->id = 0; continue; }
        }

        if (is_water(Chunks_GetBlock(FastFloor(d->pos[0] + 0.5f),
            FastFloor(d->pos[1] + 0.7f), FastFloor(d->pos[2] + 0.5f))))
            d->vel[1] = 0.8f;               /* floats                      */
        else d->vel[1] -= 20.0f * dt;
        if (d->vel[1] < -20.0f) d->vel[1] = -20.0f;
        for (k = 0; k < 3; k++)
        {
            delta[k] = d->vel[k] * dt;
            if (delta[k] < -0.9f) delta[k] = -0.9f;
        }
        hits = Mob_MoveBox(d->pos, delta, DROP_HALF, DROP_HALF * 2.0f);
        if (hits & (MOVE_FLOOR | MOVE_CEILING)) d->vel[1] = 0.0f;
        if (d->pos[1] < -4.0f) d->id = 0;
    }
    return result;
}

static DWORD LightAt(const float* p, float daylight)
{
    return Chunks_LightColor(FastFloor(p[0] + 0.5f), FastFloor(p[1] + 0.6f),
        FastFloor(p[2] + 0.5f), daylight);
}

static void DrawDrop(const Drop* d, int index, float daylight)
{
    /* Each one starts at its own angle */
    float turn = d->age * 1.5f + (float)index * 0.9f;
    float size = Voxel_IsCube(d->id) ? CUBE_SIZE : FLAT_SIZE;
    float c = cosf(turn) * size, s = sinf(turn) * size;
    float m[16];
    DWORD light = is_glowing(d->id) ? 0xFFFFFFFF : LightAt(d->pos, daylight);

    memset(m, 0, sizeof(m));
    m[0] = c;  m[2] = -s;
    m[5] = size;
    m[8] = s;  m[10] = c;
    m[12] = d->pos[0];
    m[13] = d->pos[1] + size * 0.5f + 0.07f + 0.05f * sinf(d->age * 3.0f + (float)index);
    m[14] = d->pos[2];
    m[15] = 1.0f;
    Voxel_Draw(d->id, m, light);
    if (d->count < 2) return;
    /* A second one shows that this is a stack */
    m[12] += c * 0.25f + s * 0.25f;
    m[13] += size * 0.2f;
    m[14] += c * 0.25f - s * 0.25f;
    Voxel_Draw(d->id, m, light);
}

/* The icon points to its upper right corner.  Turn that corner forward.    */
static void DrawArrow(const Flight* a, float daylight)
{
    const float h = 0.70711f * ARROW_SIZE;
    float f[3], side[3], up[3], m[16], len;
    int   i;

    len = sqrtf(a->vel[0] * a->vel[0] + a->vel[1] * a->vel[1] + a->vel[2] * a->vel[2]);
    if (len < 0.01f) return;
    for (i = 0; i < 3; i++) f[i] = a->vel[i] / len;
    len = sqrtf(f[0] * f[0] + f[2] * f[2]);
    if (len < 0.01f) { side[0] = 1.0f; side[1] = side[2] = 0.0f; }
    else { side[0] = -f[2] / len; side[1] = 0.0f; side[2] = f[0] / len; }
    up[0] = side[1] * f[2] - side[2] * f[1];
    up[1] = side[2] * f[0] - side[0] * f[2];
    up[2] = side[0] * f[1] - side[1] * f[0];
    for (i = 0; i < 3; i++)
    {
        m[i] = (f[i] - up[i]) * h;
        m[4 + i] = (f[i] + up[i]) * h;
        m[8 + i] = side[i] * ARROW_SIZE;
        m[12 + i] = a->pos[i];
    }
    m[3] = m[7] = m[11] = 0.0f;
    m[15] = 1.0f;
    Voxel_Draw(ITEM_ARROW, m, LightAt(a->pos, daylight));
}

void Drop_Draw(float daylight)
{
    int i, on = 0;

    for (i = 0; i < DROP_MAX + s_arrows; i++)
    {
        const float* p = i < DROP_MAX ? s_drop[i].pos : s_arrow[i - DROP_MAX].pos;
        if (i < DROP_MAX && !s_drop[i].id) continue;
        if (!Chunks_SphereVisible(p[0], p[1], p[2], 0.6f, DRAW_RANGE)) continue;
        if (!on) { if (!Voxel_Begin()) break; on = 1; }
        if (i < DROP_MAX) DrawDrop(&s_drop[i], i, daylight);
        else DrawArrow(&s_arrow[i - DROP_MAX], daylight);
    }
    if (on) Voxel_End();
    s_arrows = 0;
}

int Drop_Store(DropRecord* out)
{
    int i, n = 0;
    for (i = 0; i < DROP_MAX; i++)
    {
        const Drop* d = &s_drop[i];
        if (!d->id) continue;
        out[n].id = d->id; out[n].count = d->count;
        out[n].x = d->pos[0]; out[n].y = d->pos[1]; out[n].z = d->pos[2];
        n++;
    }
    return n;
}

void Drop_Restore(const DropRecord* in, int count)
{
    int i;
    for (i = 0; i < count; i++)
        if (is_item(in[i].id) && in[i].count > 0 &&
            in[i].count <= STACK_MAX)
            Drop_Add(in[i].id, in[i].count, in[i].x, in[i].y, in[i].z);
}

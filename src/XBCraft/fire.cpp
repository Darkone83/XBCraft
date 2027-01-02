/*---------------------------------------------------------------------------
    XbCraft - fire.cpp
    See fire.h.
---------------------------------------------------------------------------*/

#include <xtl.h>
#include <math.h>
#include <string.h>
#include "config.h"
#include "chunks.h"
#include "cube.h"
#include "fire.h"
#include "item.h"
#include "menu.h"
#include "render.h"
#include "sound.h"
#include "stream.h"
#include "slot.h"
#include "util.h"
#include "water.h"
#include "weather.h"

#define TILE_FLAME      147         /* and 148                              */
#define FLAME_RATE      5.0f        /* changes per second                   */
#define CHECK_SECONDS   0.5f
#define BATCH           12          /* fires in one draw call               */
#define CRACKLE_RANGE   10.0f
#define CRACKLE_SECONDS 2.4f

#define PUFF_MAX        64          /* in the whole world                   */
#define SMOKE_RANGE     36.0f
#define OUT_SECONDS     20.0f       /* a dead fire smokes this long         */
#define STEAM_SECONDS   4.0f

typedef struct {
    int   used, x, y, z;
    float fuel;                     /* seconds                              */
    float smoke;                    /* time left to smoke after it went out */
    float steam;
    float puff;                     /* time to the next puff                */
    int   lit;                      /* as of the last check                 */
} Fire;

typedef struct {
    float pos[3], vel[3], age, life, size;
    float dark;                     /* 0 white steam, 1 black smoke         */
    float thick;                    /* alpha at its start                   */
} Puff;

typedef struct { float x, y, z; DWORD c; float u, v; } FlameVert;
typedef struct { float x, y, z; DWORD c; } SmokeVert;

static Fire      s_fire[FIRE_MAX];
static Puff      s_puff[PUFF_MAX];
static FlameVert s_vert[BATCH * 8];
static SmokeVert s_smoke[PUFF_MAX * 4];
static float     s_time = 0.0f, s_check = 0.0f, s_crackle = 0.0f;
static float     s_eye[3];

static unsigned int s_rand = 99;
static float Rnd(float lo, float hi)
{
    s_rand = s_rand * 1103515245u + 12345u;
    return lo + (hi - lo) * (float)((s_rand >> 16) & 0x7FFF) / 32767.0f;
}

/* =========================================================================
   The list
========================================================================= */

void Fire_Clear(void)
{
    memset(s_fire, 0, sizeof(s_fire));
    memset(s_puff, 0, sizeof(s_puff));
    s_check = s_crackle = 0.0f;
}

static Fire* Find(int x, int y, int z)
{
    int i;
    for (i = 0; i < FIRE_MAX; i++)
        if (s_fire[i].used && s_fire[i].x == x && s_fire[i].y == y && s_fire[i].z == z)
            return &s_fire[i];
    return NULL;
}

/* Find or make an entry.  A full list gives up a dead fire, which then has
   fresh fuel when someone lights it again.  NULL if all 64 burn.           */
static Fire* Get(int x, int y, int z)
{
    Fire* f = Find(x, y, z);
    int   i;
    if (f) return f;
    for (i = 0; i < FIRE_MAX && !f; i++) if (!s_fire[i].used) f = &s_fire[i];
    for (i = 0; i < FIRE_MAX && !f; i++) if (!s_fire[i].lit) f = &s_fire[i];
    if (!f) return NULL;
    memset(f, 0, sizeof(*f));
    f->used = 1;
    f->x = x; f->y = y; f->z = z;
    f->fuel = FIRE_NEW;
    return f;
}

void Fire_Add(int x, int y, int z)
{
    Fire* f = Get(x, y, z);
    if (f) f->lit = 1;
}

void Fire_Placed(int x, int y, int z)
{
    Fire_Removed(x, y, z);
    Get(x, y, z);
}

void Fire_Removed(int x, int y, int z)
{
    Fire* f = Find(x, y, z);
    if (f) memset(f, 0, sizeof(*f));
}

float Fire_Fuel(int x, int y, int z)
{
    const Fire* f = Get(x, y, z);
    return f ? f->fuel : FIRE_NEW;
}

float Fire_FuelValue(int id)
{
    if (id == ITEM_COAL) return 600.0f;
    if (id == ITEM_CHARCOAL || id == WOOD || id == ITEM_PINE_LOG || id == ITEM_BIRCH_LOG) return 300.0f;
    if (id == PLANK) return 60.0f;
    return 0.0f;
}

int Fire_Feed(int x, int y, int z, int id)
{
    Fire* f = Get(x, y, z);
    float more = Fire_FuelValue(id);
    /* Waste no more than half of it                                        */
    if (!f || more <= 0.0f || f->fuel + more * 0.5f > FIRE_FULL) return 0;
    f->fuel += more;
    if (f->fuel > FIRE_FULL) f->fuel = FIRE_FULL;
    return 1;
}

void Fire_Out(int x, int y, int z, int steam)
{
    Fire* f = Get(x, y, z);
    if (!f) return;
    f->lit = 0;
    f->smoke = OUT_SECONDS;
    f->steam = steam ? STEAM_SECONDS : 0.0f;
    f->puff = 0.0f;
}

int Fire_Count(void)
{
    int i, n = 0;
    for (i = 0; i < FIRE_MAX; i++) n += s_fire[i].used && s_fire[i].lit;
    return n;
}

int Fire_Spot(int i, float* x, float* z)
{
    if (!s_fire[i].used || !s_fire[i].lit) return 0;
    *x = (float)s_fire[i].x; *z = (float)s_fire[i].z;
    return 1;
}

int Fire_Puffs(void)
{
    int i, n = 0;
    for (i = 0; i < PUFF_MAX; i++) n += s_puff[i].life > 0.0f;
    return n;
}

int Fire_Wet(int x, int y, int z)
{
    return Weather_RainsAt(x, z) && Weather_Strength() > 0.3f &&
        Chunks_HighestBlock(x, z) < y;
}

/* Water that flowed up to it */
static int Flooded(int x, int y, int z)
{
    return is_water(Chunks_GetBlock(x - 1, y, z)) || is_water(Chunks_GetBlock(x + 1, y, z)) ||
        is_water(Chunks_GetBlock(x, y, z - 1)) || is_water(Chunks_GetBlock(x, y, z + 1)) ||
        is_water(Chunks_GetBlock(x, y + 1, z));
}

/* =========================================================================
   Burning
========================================================================= */

static void Check(Fire* f)
{
    int w, wet, low;

    if (!Chunks_IsLoaded(f->x, f->z)) return;       /* time stands still    */
    w = Chunks_GetBlock(f->x, f->y, f->z);
    if (!is_campfire(w)) { memset(f, 0, sizeof(*f)); return; }
    f->lit = is_burning(w);
    if (!f->lit) return;

    wet = Fire_Wet(f->x, f->y, f->z);
    f->fuel -= CHECK_SECONDS * (wet ? FIRE_RAIN_RATE : 1.0f);
    if (f->fuel < 0.0f) f->fuel = 0.0f;
    if (Flooded(f->x, f->y, f->z) || f->fuel <= 0.0f || (wet && f->fuel < FIRE_DROWNS))
    {
        int flooded = Flooded(f->x, f->y, f->z);
        if (!Chunks_SetBlockLater(f->x, f->y, f->z, CAMPFIRE_OUT)) return;
        Sound_PlayAt(SND_FIRE_OUT, 1, (float)f->x, (float)f->y, (float)f->z, 1.0f);
        Fire_Out(f->x, f->y, f->z, flooded || wet);
        return;
    }
    /* Each change lights the chunk again, and both causes last for a while */
    low = wet || f->fuel < FIRE_LOW;
    if (low != (w == CAMPFIRE_LOW))
        Chunks_SetBlockLater(f->x, f->y, f->z, low ? CAMPFIRE_LOW : CAMPFIRE);
}

/* =========================================================================
   Smoke
========================================================================= */

static void Emit(const Fire* f, float dark, float thick, float rise, float size)
{
    int i;
    for (i = 0; i < PUFF_MAX; i++)
    {
        Puff* p = &s_puff[i];
        if (p->life > 0.0f) continue;
        p->pos[0] = (float)f->x + Rnd(-0.18f, 0.18f);
        p->pos[1] = (float)f->y + (f->lit ? 0.25f : -0.1f);
        p->pos[2] = (float)f->z + Rnd(-0.18f, 0.18f);
        p->vel[0] = Rnd(-0.08f, 0.08f);
        p->vel[1] = rise * Rnd(0.8f, 1.2f);
        p->vel[2] = Rnd(-0.08f, 0.08f);
        p->age = 0.0f;
        p->life = Rnd(2.6f, 3.8f);
        p->size = size * Rnd(0.8f, 1.2f);
        p->dark = dark;
        p->thick = thick;
        return;
    }
}

static void Smoke(Fire* f, float dt)
{
    float left;
    f->puff -= dt;
    if (f->steam > 0.0f) f->steam -= dt;
    if (!f->lit && f->smoke > 0.0f) f->smoke -= dt;
    if (f->puff > 0.0f) return;
    if (f->lit)
    {
        if (f->fuel < FIRE_LOW || Fire_Wet(f->x, f->y, f->z))
        {
            Emit(f, 0.75f, 0.62f, 0.55f, 0.17f);
            f->puff = Rnd(0.16f, 0.28f);
        }
        else
        {
            Emit(f, 0.35f, 0.26f, 0.85f, 0.10f);
            f->puff = Rnd(0.6f, 1.0f);
        }
        return;
    }
    if (f->smoke <= 0.0f) { f->puff = 0.5f; return; }
    /* Thick at first, and then less and less                               */
    left = f->smoke / OUT_SECONDS;
    if (f->steam > 0.0f)
    {
        Emit(f, 0.0f, 0.60f, 1.1f, 0.20f);
        f->puff = 0.10f;
        return;
    }
    Emit(f, 0.55f, 0.10f + 0.55f * left, 0.5f, 0.10f + 0.09f * left);
    f->puff = 0.14f + (1.0f - left) * 0.9f;
}

void Fire_Update(float dt, float px, float py, float pz)
{
    float best = CRACKLE_RANGE * CRACKLE_RANGE;
    int   i, near_fire = -1, check;

    s_eye[0] = px; s_eye[1] = py; s_eye[2] = pz;
    s_time += dt;
    if (s_time > 1000.0f) s_time -= 1000.0f;
    s_crackle -= dt;
    s_check -= dt;
    check = s_check <= 0.0f;
    if (check) s_check = CHECK_SECONDS;
    for (i = 0; i < FIRE_MAX; i++)
    {
        Fire* f = &s_fire[i];
        float dx, dy, dz, d;
        if (!f->used) continue;
        if (check) Check(f);
        if (!f->used || (!f->lit && f->smoke <= 0.0f)) continue;
        dx = (float)f->x - px; dy = (float)f->y - py; dz = (float)f->z - pz;
        d = dx * dx + dy * dy + dz * dz;
        if (d < SMOKE_RANGE * SMOKE_RANGE) Smoke(f, dt);
        else if (!f->lit) f->smoke -= dt;
        if (f->lit && d < best) { best = d; near_fire = i; }
    }
    if (near_fire >= 0 && s_crackle <= 0.0f)
    {
        s_crackle = CRACKLE_SECONDS;
        Sound_PlayAt(SND_FIRE, 1, (float)s_fire[near_fire].x,
            (float)s_fire[near_fire].y, (float)s_fire[near_fire].z, 1.0f);
    }
    for (i = 0; i < PUFF_MAX; i++)
    {
        Puff* p = &s_puff[i];
        if (p->life <= 0.0f) continue;
        p->age += dt;
        if (p->age >= p->life) { p->life = 0.0f; continue; }
        /* A light wind takes over as it rises                              */
        p->pos[0] += (p->vel[0] + 0.10f * p->age) * dt;
        p->pos[1] += p->vel[1] * dt;
        p->pos[2] += (p->vel[2] + 0.04f * p->age) * dt;
        p->vel[1] *= 1.0f - 0.25f * dt;
    }
}

/* =========================================================================
   Drawing
========================================================================= */

static void Flush(int n)
{
    if (n) g_pd3dDevice->DrawPrimitiveUP(D3DPT_QUADLIST, (UINT)n / 4, s_vert, sizeof(FlameVert));
}

void Fire_Draw(void)
{
    static const signed char side[4] = { -1, -1, 1, 1 }, up[4] = { 0, 1, 1, 0 };
    int i, q, k, n = 0, started = 0;

    for (i = 0; i < FIRE_MAX; i++)
    {
        const Fire* f = &s_fire[i];
        float u0, v0, u1, v1, h, wide;
        int   w;
        if (!f->used || !f->lit || !Chunks_SphereVisible((float)f->x, (float)f->y, (float)f->z,
            0.9f, (float)(g_view_distance * CHUNK_SIZE))) continue;
        /* The block is the truth.  f may be half a second behind           */
        w = Chunks_GetBlock(f->x, f->y, f->z);
        if (!is_burning(w)) continue;
        if (!started)
        {
            g_pd3dDevice->SetVertexShader(CRAFT_FVF);
            g_pd3dDevice->SetTexture(0, Chunks_GetAtlas());
            g_pd3dDevice->SetRenderState(D3DRS_ALPHATESTENABLE, TRUE);
            g_pd3dDevice->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
            g_pd3dDevice->SetTextureStageState(0, D3DTSS_MAGFILTER, D3DTEXF_POINT);
            started = 1;
        }
        /* The two pictures take turns, and the flame breathes a little     */
        atlas_uv(TILE_FLAME + (((int)(s_time * FLAME_RATE) + f->x + f->z) & 1), &u0, &v0, &u1, &v1);
        h = 0.72f + 0.07f * sinf(s_time * 9.0f + (float)(f->x * 3 + f->z));
        wide = 0.27f;
        if (w == CAMPFIRE_LOW)
        {
            /* Small, and it flares up now and then                         */
            h = 0.36f + 0.10f * sinf(s_time * 13.0f) * sinf(s_time * 3.1f);
            wide = 0.17f;
        }
        for (q = 0; q < 2; q++)
            for (k = 0; k < 4; k++)
            {
                FlameVert* v = &s_vert[n++];
                float s = wide * (float)side[k];
                v->x = (float)f->x + s;
                v->z = (float)f->z + (q ? -s : s);
                v->y = (float)f->y - 0.38f + h * (float)up[k];
                v->c = 0xFFFFFFFF;
                v->u = side[k] < 0 ? u0 : u1;
                v->v = up[k] ? v1 : v0;
            }
        if (n == BATCH * 8) { Flush(n); n = 0; }
    }
    Flush(n);
    if (!started) return;
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
    g_pd3dDevice->SetRenderState(D3DRS_CULLMODE, D3DCULL_CW);
    g_pd3dDevice->SetTexture(0, NULL);
}

void Fire_DrawSmoke(float daylight)
{
    float sky = 0.28f + 0.72f * daylight;
    int   i, k, n = 0;

    for (i = 0; i < PUFF_MAX; i++)
    {
        const Puff* p = &s_puff[i];
        SmokeVert*  v = s_smoke + n * 4;
        float t, dx, dz, len, size, shade;
        int   a, c;
        if (p->life <= 0.0f) continue;
        dx = p->pos[0] - s_eye[0]; dz = p->pos[2] - s_eye[2];
        len = sqrtf(dx * dx + dz * dz);
        if (len < 0.4f) continue;
        t = p->age / p->life;
        /* Fades in quickly, and out slowly                                 */
        a = (int)(255.0f * p->thick * (t < 0.1f ? t * 10.0f : (1.0f - t) / 0.9f));
        if (a <= 2) continue;
        size = p->size * (1.0f + 1.8f * t);
        shade = (1.0f - 0.72f * p->dark) * sky;
        c = (int)(235.0f * shade);
        dx *= size / len; dz *= size / len;
        for (k = 0; k < 4; k++)
        {
            float s = (k == 1 || k == 2) ? 1.0f : -1.0f;
            v[k].x = p->pos[0] - dz * s;
            v[k].z = p->pos[2] + dx * s;
            v[k].y = p->pos[1] + (k >= 2 ? size : -size);
            v[k].c = D3DCOLOR_ARGB(a, c, c, c);
        }
        n++;
    }
    if (!n) return;
    g_pd3dDevice->SetTexture(0, NULL);
    g_pd3dDevice->SetVertexShader(D3DFVF_XYZ | D3DFVF_DIFFUSE);
    g_pd3dDevice->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG2);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG2);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
    g_pd3dDevice->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
    g_pd3dDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
    g_pd3dDevice->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
    g_pd3dDevice->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
    g_pd3dDevice->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
    g_pd3dDevice->DrawPrimitiveUP(D3DPT_QUADLIST, (UINT)n, s_smoke, sizeof(SmokeVert));
    g_pd3dDevice->SetRenderState(D3DRS_ZWRITEENABLE, TRUE);
    g_pd3dDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
    g_pd3dDevice->SetRenderState(D3DRS_CULLMODE, D3DCULL_CW);
}

/* =========================================================================
   Saving
========================================================================= */

#define FIRES_PATH     Slot_Path("fires.dat")
#define FIRES_MAGIC    0x46425843   /* "CXBF"                               */
#define FIRES_VERSION  1

typedef struct { int x, y, z; float fuel; } FireRecord;
typedef struct { int magic, version, seed, count; FireRecord fire[FIRE_MAX]; } FireFile;
static FireFile s_file;

void Fire_Save(int seed)
{
    int i;
    memset(&s_file, 0, sizeof(s_file));
    s_file.magic = FIRES_MAGIC;
    s_file.version = FIRES_VERSION;
    s_file.seed = seed;
    for (i = 0; i < FIRE_MAX; i++)
    {
        FireRecord* r = &s_file.fire[s_file.count];
        if (!s_fire[i].used) continue;
        r->x = s_fire[i].x; r->y = s_fire[i].y; r->z = s_fire[i].z;
        r->fuel = s_fire[i].fuel;
        s_file.count++;
    }
    Stream_SaveFile(FIRES_PATH, &s_file, (int)sizeof(s_file));
}

/* Without the file, every fire starts with fresh fuel                      */
void Fire_Load(int seed)
{
    int i, n;

    Fire_Clear();
    Stream_DrainWrites();
    if (Slot_ReadFile(FIRES_PATH, &s_file, sizeof(s_file), &n) <= 0) return;
    if (n != sizeof(s_file) || s_file.magic != FIRES_MAGIC || s_file.version != FIRES_VERSION ||
        s_file.seed != seed || s_file.count < 0 || s_file.count > FIRE_MAX) return;
    for (i = 0; i < s_file.count; i++)
    {
        const FireRecord* r = &s_file.fire[i];
        if (!(r->fuel >= 0.0f && r->fuel <= FIRE_FULL)) continue;
        s_fire[i].used = 1;
        s_fire[i].x = r->x; s_fire[i].y = r->y; s_fire[i].z = r->z;
        s_fire[i].fuel = r->fuel;
    }
}

void Fire_Lift(int dy)
{
    int i;
    for (i = 0; i < FIRE_MAX; i++) if (s_fire[i].used) s_fire[i].y += dy;
}

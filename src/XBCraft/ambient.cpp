/*---------------------------------------------------------------------------
    XbCraft - ambient.cpp
    See ambient.h.
---------------------------------------------------------------------------*/

#include <xtl.h>
#include <math.h>
#include <string.h>
#include "ambient.h"
#include "chunks.h"
#include "cube.h"
#include "item.h"
#include "render.h"
#include "util.h"
#include "weather.h"

#define FLIES          20
#define BUTTERFLIES    6
#define BIRDS          6
#define NEAR_RANGE     16           /* fireflies and butterflies            */
#define TILE_BUTTERFLY 129          /* orange, and then blue                */
#define CLOUD_BASE     62.0f
#define TILE_BIRD      131          /* wings up, and then down              */

typedef struct { float x, y, z; DWORD c; } DotVert;
typedef struct { float x, y, z; DWORD c; float u, v; } PicVert;
typedef struct { int on; float pos[3], phase, life; } Mote;

static Mote    s_fly[FLIES], s_butterfly[BUTTERFLIES];
static float   s_flock[3], s_flock_yaw = 0.0f, s_flock_wait = 20.0f;
static int     s_flock_on = 0;
static float   s_time = 0.0f;
static float   s_eye[3];
static DotVert s_dot[FLIES * 4];
static PicVert s_pic[(BUTTERFLIES * 2 + BIRDS) * 4];

static unsigned int s_rand = 99;
static int Rnd(int n)
{
    s_rand = s_rand * 1103515245u + 12345u;
    return (int)((s_rand >> 16) & 0x7FFF) % n;
}
static float RndF(float lo, float hi) { return lo + (hi - lo) * (float)Rnd(1001) * 0.001f; }

void Ambient_Clear(void)
{
    memset(s_fly, 0, sizeof(s_fly));
    memset(s_butterfly, 0, sizeof(s_butterfly));
    s_flock_on = 0;
    s_flock_wait = 20.0f;
}

/* Try one random place.  Fireflies like grass and water, and butterflies like
   flowers.                                                                 */
static void Hatch(Mote* m, int flower)
{
    int x = FastRound(s_eye[0]) + Rnd(NEAR_RANGE * 2 + 1) - NEAR_RANGE;
    int z = FastRound(s_eye[2]) + Rnd(NEAR_RANGE * 2 + 1) - NEAR_RANGE;
    int y, over;
    if (!Chunks_IsLoaded(x, z)) return;
    y = Chunks_HighestBlock(x, z);
    over = Chunks_GetBlock(x, y + 1, z);
    if (flower ? !(over >= YELLOW_FLOWER && over <= BLUE_FLOWER) :
        !(is_water(over) || is_wild(over))) return;
    m->on = 1;
    m->pos[0] = (float)x; m->pos[2] = (float)z;
    m->pos[1] = (float)y + (flower ? 1.3f : RndF(1.2f, 2.6f));
    m->phase = RndF(0.0f, 50.0f);
    m->life = RndF(12.0f, 30.0f);
}

static void UpdateMotes(Mote* m, int count, int flower, int season, float dt)
{
    int i;
    for (i = 0; i < count; i++, m++)
    {
        float dx, dz;
        if (!m->on)
        {
            /* Look up one column in four frames or so, not all at once      */
            if (season && Rnd(count * 2) == 0) Hatch(m, flower);
            continue;
        }
        m->life -= dt;
        m->phase += dt;
        dx = m->pos[0] - s_eye[0]; dz = m->pos[2] - s_eye[2];
        if (m->life <= 0.0f || !season || dx * dx + dz * dz > 600.0f) m->on = 0;
    }
}

void Ambient_Update(float dt, float x, float y, float z, float daylight)
{
    int dry = Weather_Strength() < 0.3f;

    s_eye[0] = x; s_eye[1] = y; s_eye[2] = z;
    s_time += dt;
    if (s_time > 1024.0f) s_time -= 1024.0f;
    UpdateMotes(s_fly, FLIES, 0, dry && daylight < 0.3f, dt);
    UpdateMotes(s_butterfly, BUTTERFLIES, 1, dry && daylight > 0.55f, dt);

    /* Now and then a flock passes over */
    if (s_flock_on)
    {
        float dx = s_flock[0] - x, dz = s_flock[2] - z;
        s_flock[0] += sinf(s_flock_yaw) * 6.0f * dt;
        s_flock[2] -= cosf(s_flock_yaw) * 6.0f * dt;
        if (dx * dx + dz * dz > 75.0f * 75.0f) s_flock_on = 0;
        return;
    }
    s_flock_wait -= dt;
    if (s_flock_wait > 0.0f) return;
    s_flock_wait = RndF(35.0f, 90.0f);
    /* Below the clouds, and well above the player */
    if (!dry || daylight < 0.5f || y > CLOUD_BASE - 10.0f) return;
    s_flock_on = 1;
    s_flock_yaw = RndF(-PI, PI);
    s_flock[0] = x - sinf(s_flock_yaw) * 60.0f + RndF(-15.0f, 15.0f);
    s_flock[1] = y + RndF(14.0f, 22.0f);
    if (s_flock[1] > CLOUD_BASE) s_flock[1] = CLOUD_BASE;
    s_flock[2] = z + cosf(s_flock_yaw) * 60.0f + RndF(-15.0f, 15.0f);
}

/* A flat picture from a centre and two half axes */
static PicVert* Picture(PicVert* v, const float* c, const float* a, const float* b,
    float u0, float v0, float u1, float v1, DWORD color)
{
    int k;
    for (k = 0; k < 4; k++)
    {
        float s = (k == 1 || k == 2) ? 1.0f : -1.0f, t = k >= 2 ? 1.0f : -1.0f;
        v[k].x = c[0] + a[0] * s + b[0] * t;
        v[k].y = c[1] + a[1] * s + b[1] * t;
        v[k].z = c[2] + a[2] * s + b[2] * t;
        v[k].c = color;
        v[k].u = s > 0.0f ? u1 : u0;
        v[k].v = t > 0.0f ? v1 : v0;
    }
    return v + 4;
}

static int DrawPictures(float daylight)
{
    PicVert* v = s_pic;
    float u0, v0, u1, v1, um;
    int   i, k, l = 110 + (int)(145.0f * daylight);
    DWORD color = D3DCOLOR_XRGB(l, l, l);

    for (i = 0; i < BUTTERFLIES; i++)
    {
        const Mote* m = &s_butterfly[i];
        float t = m->phase, c[3], yaw, flap, lift;
        if (!m->on) continue;
        /* Loops around its flower */
        c[0] = m->pos[0] + 1.1f * sinf(t * 0.9f) + 0.4f * sinf(t * 2.3f);
        c[1] = m->pos[1] + 0.45f * sinf(t * 1.7f);
        c[2] = m->pos[2] + 1.1f * cosf(t * 0.7f) + 0.4f * cosf(t * 2.9f);
        yaw = t * 0.9f;
        flap = 0.9f * fabsf(sinf(t * 11.0f));
        lift = sinf(flap) * 0.085f;
        atlas_uv(TILE_BUTTERFLY + (i & 1), &u0, &v0, &u1, &v1);
        um = (u0 + u1) * 0.5f;
        for (k = -1; k <= 1; k += 2)
        {
            /* Each wing turns around the body */
            float w = cosf(flap) * 0.085f, a[3], b[3], o[3];
            a[0] = cosf(yaw) * w; a[1] = (float)k * lift; a[2] = sinf(yaw) * w;
            b[0] = sinf(yaw) * 0.16f; b[1] = 0.0f; b[2] = -cosf(yaw) * 0.16f;
            o[0] = c[0] + a[0] * (float)k; o[1] = c[1] + lift; o[2] = c[2] + a[2] * (float)k;
            v = Picture(v, o, a, b, k < 0 ? u0 : um, v0, k < 0 ? um : u1, v1, color);
        }
    }
    if (s_flock_on)
        for (i = 0; i < BIRDS; i++)
        {
            /* A loose V behind the first one */
            float side = (float)((i + 1) / 2) * (i & 1 ? 2.1f : -2.1f), back = (float)((i + 1) / 2) * 1.8f;
            float c[3], a[3], b[3], sn = sinf(s_flock_yaw), cs = cosf(s_flock_yaw);
            c[0] = s_flock[0] + cs * side - sn * back;
            c[1] = s_flock[1] + 0.5f * sinf(s_time * 0.8f + (float)i);
            c[2] = s_flock[2] + sn * side + cs * back;
            a[0] = cs * 0.55f; a[1] = 0.0f; a[2] = sn * 0.55f;
            b[0] = sn * 0.55f; b[1] = 0.0f; b[2] = -cs * 0.55f;
            atlas_uv(TILE_BIRD + ((int)(s_time * 5.0f + (float)i * 0.7f) & 1), &u0, &v0, &u1, &v1);
            v = Picture(v, c, a, b, u0, v0, u1, v1, color);
        }
    return (int)(v - s_pic) / 4;
}

static int DrawDots(void)
{
    int i, k, n = 0;
    for (i = 0; i < FLIES; i++)
    {
        const Mote* m = &s_fly[i];
        DotVert* v = s_dot + n * 4;
        float t = m->phase, x, y, z, glow, dx, dz, len;
        DWORD color;
        if (!m->on) continue;
        glow = sinf(t * 1.4f) * 1.5f;
        if (glow <= 0.0f) continue;
        if (glow > 1.0f) glow = 1.0f;
        x = m->pos[0] + 1.3f * sinf(t * 0.37f) + 0.3f * sinf(t * 1.9f);
        y = m->pos[1] + 0.35f * sinf(t * 0.8f);
        z = m->pos[2] + 1.3f * cosf(t * 0.31f) + 0.3f * cosf(t * 1.6f);
        /* Turn towards the eye */
        dx = x - s_eye[0]; dz = z - s_eye[2];
        len = sqrtf(dx * dx + dz * dz);
        if (len < 0.5f) continue;
        dx *= 0.035f / len; dz *= 0.035f / len;
        color = D3DCOLOR_ARGB((int)(glow * 255.0f), 0xD8, 0xFF, 0x70);
        for (k = 0; k < 4; k++)
        {
            float s = (k == 1 || k == 2) ? 1.0f : -1.0f;
            v[k].x = x - dz * s;
            v[k].z = z + dx * s;
            v[k].y = y + (k >= 2 ? 0.035f : -0.035f);
            v[k].c = color;
        }
        n++;
    }
    return n;
}

void Ambient_Draw(float daylight)
{
    int n = DrawPictures(daylight);
    g_pd3dDevice->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
    if (n)
    {
        g_pd3dDevice->SetVertexShader(CRAFT_FVF);
        g_pd3dDevice->SetTexture(0, Chunks_GetAtlas());
        g_pd3dDevice->SetRenderState(D3DRS_ALPHATESTENABLE, TRUE);
        g_pd3dDevice->SetTextureStageState(0, D3DTSS_MAGFILTER, D3DTEXF_POINT);
        g_pd3dDevice->DrawPrimitiveUP(D3DPT_QUADLIST, (UINT)n, s_pic, sizeof(PicVert));
        g_pd3dDevice->SetTextureStageState(0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
        g_pd3dDevice->SetTexture(0, NULL);
    }
    n = DrawDots();
    if (n)
    {
        g_pd3dDevice->SetTexture(0, NULL);
        g_pd3dDevice->SetVertexShader(D3DFVF_XYZ | D3DFVF_DIFFUSE);
        g_pd3dDevice->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG2);
        g_pd3dDevice->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
        g_pd3dDevice->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG2);
        g_pd3dDevice->SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
        g_pd3dDevice->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
        g_pd3dDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
        g_pd3dDevice->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
        g_pd3dDevice->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
        g_pd3dDevice->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
        g_pd3dDevice->DrawPrimitiveUP(D3DPT_QUADLIST, (UINT)n, s_dot, sizeof(DotVert));
        g_pd3dDevice->SetRenderState(D3DRS_ZWRITEENABLE, TRUE);
        g_pd3dDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
        g_pd3dDevice->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
        g_pd3dDevice->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
    }
    g_pd3dDevice->SetRenderState(D3DRS_CULLMODE, D3DCULL_CW);
}

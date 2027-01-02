/*---------------------------------------------------------------------------
    XbCraft - weather.cpp
    See weather.h.
---------------------------------------------------------------------------*/

#include <xtl.h>
#include <math.h>
#include <string.h>
#include "chunks.h"
#include "config.h"
#include "item.h"
#include "render.h"
#include "sound.h"
#include "util.h"
#include "weather.h"
#include "world.h"

#define CLEAR_MIN      210          /* seconds                              */
#define CLEAR_RANGE    330
#define WET_MIN        80
#define WET_RANGE      130
#define FADE_SECONDS   8.0f

#define DROPS          384
#define BATCH          64           /* quads per draw call                  */
#define AREA           16           /* blocks across, a power of 2          */
#define HEIGHT         14.0f
#define BELOW          6.0f         /* how far the box reaches below the eye */
#define RAIN_SPEED     17.0f
#define SNOW_SPEED     1.7f
#define RAIN_LOOP      3.3f         /* the recording is 4 s with long fades */
#define HEAR_RAIN      7

typedef struct { float x, y, z; DWORD c; } WetVert;
typedef struct { int x, z, top, cold, dry, valid; } Column;

int g_weather = 1;

static int    s_kind = WEATHER_CLEAR;
static float  s_left = CLEAR_MIN;
static float  s_strength = 0.0f;
static float  s_time = 0.0f;
static float  s_eye[3];
static Column s_column[AREA][AREA];
static int    s_scan = 0;
static float  s_rain_wait = 0.0f;
static float  s_flash = 0.0f;
static float  s_bolt_wait = 10.0f;
static float  s_thunder_wait = 0.0f;
static int    s_covered = 0;
static WetVert s_vert[BATCH * 4];

static unsigned int s_rand = 4711;
static int Rnd(int n)
{
    s_rand = s_rand * 1103515245u + 12345u;
    return (int)((s_rand >> 16) & 0x7FFF) % n;
}

/* A fixed random number from 0 to 1 for each drop and fall                 */
static float Hash(int a, int b)
{
    unsigned int h = (unsigned int)a * 374761393u + (unsigned int)b * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return (float)((h ^ (h >> 16)) & 0xFFFF) / 65536.0f;
}

void Weather_Clear(void)
{
    s_rand ^= GetTickCount();
    s_kind = WEATHER_CLEAR;
    s_left = (float)(CLEAR_MIN + Rnd(CLEAR_RANGE));
    s_strength = s_flash = s_thunder_wait = 0.0f;
    memset(s_column, 0, sizeof(s_column));
}

void Weather_Set(int kind, int seconds)
{
    Weather_Clear();
    if (kind < 0 || kind >= WEATHER_KINDS || seconds <= 0) return;
    s_kind = kind;
    s_left = (float)seconds;
    s_strength = kind == WEATHER_CLEAR ? 0.0f : 1.0f;
}

int   Weather_Kind(void) { return s_kind; }
int   Weather_SecondsLeft(void) { return (int)s_left; }
float Weather_Strength(void) { return s_strength; }

int Weather_RainsAt(int x, int z)
{
    int biome;
    if (s_strength <= 0.5f) return 0;
    biome = world_biome(x, z);
    return biome != BIOME_COLD && biome != BIOME_DESERT;
}

float Weather_Daylight(float daylight)
{
    float d = daylight * (1.0f - 0.38f * s_strength);
    /* Lightning flickers twice */
    if (s_flash > 0.0f && (s_flash > 0.22f || s_flash < 0.14f)) d += s_flash * 2.0f;
    return d > 1.0f ? 1.0f : d;
}

D3DCOLOR Weather_SkyTint(D3DCOLOR c)
{
    int   r = (c >> 16) & 0xFF, g = (c >> 8) & 0xFF, b = c & 0xFF;
    float gray = (float)(r * 2 + g * 3 + b) * (0.82f / 6.0f);
    float k = 0.85f * s_strength;
    r = (int)((float)r + (gray * 0.96f - (float)r) * k);
    g = (int)((float)g + (gray - (float)g) * k);
    b = (int)((float)b + (gray * 1.07f - (float)b) * k);
    if (b > 255) b = 255;
    return D3DCOLOR_XRGB(r, g, b);
}

static void NextWeather(void)
{
    if (s_kind == WEATHER_CLEAR)
    {
        s_kind = Rnd(3) ? WEATHER_RAIN : WEATHER_STORM;
        s_left = (float)(WET_MIN + Rnd(WET_RANGE));
        s_bolt_wait = 12.0f;
    }
    else
    {
        s_kind = WEATHER_CLEAR;
        s_left = (float)(CLEAR_MIN + Rnd(CLEAR_RANGE));
    }
}

static Column* ColumnAt(int x, int z)
{
    return &s_column[z & (AREA - 1)][x & (AREA - 1)];
}

/* Look up the roof height of a few columns per frame */
static void ScanColumns(int cx, int cz)
{
    int i;
    for (i = 0; i < AREA; i++)
    {
        int x = cx - AREA / 2 + s_scan % AREA, z = cz - AREA / 2 + s_scan / AREA;
        Column* c = ColumnAt(x, z);
        s_scan = (s_scan + 1) % (AREA * AREA);
        if (!Chunks_IsLoaded(x, z)) { c->valid = 0; continue; }
        if (!c->valid || c->x != x || c->z != z)
        {
            int biome = world_biome(x, z);
            c->cold = biome == BIOME_COLD;
            c->dry = biome == BIOME_DESERT;
        }
        c->x = x; c->z = z;
        c->top = Chunks_HighestBlock(x, z);
        while (is_water(Chunks_GetBlock(x, c->top + 1, z))) c->top++;
        /* Nothing falls in a desert, as if there were a roof over it       */
        if (c->dry) c->top = WORLD_Y_MAX;
        c->valid = 1;
    }
}

/* Rain is as loud as its closest column without a roof */
static void RainSound(int under_water)
{
    int cx = FastRound(s_eye[0]), cz = FastRound(s_eye[2]);
    int x, z, best = HEAR_RAIN + 1;
    for (z = cz - HEAR_RAIN; z <= cz + HEAR_RAIN; z++)
        for (x = cx - HEAR_RAIN; x <= cx + HEAR_RAIN; x++)
        {
            const Column* c = ColumnAt(x, z);
            int d = ABS(x - cx) > ABS(z - cz) ? ABS(x - cx) : ABS(z - cz);
            if (!c->valid || c->x != x || c->z != z || c->cold) continue;
            if ((float)c->top > s_eye[1] + 2.0f) continue;
            if (d < best) best = d;
        }
    s_covered = best > 1;
    if (under_water || best > HEAR_RAIN) return;
    Sound_PlayVolume(SND_RAIN, -2.2f * (float)best - 10.0f * (1.0f - s_strength));
}

void Weather_Update(float dt, float x, float y, float z, int under_water)
{
    float want;

    s_eye[0] = x; s_eye[1] = y; s_eye[2] = z;
    s_time += dt;
    if (s_time > 2048.0f) s_time -= 2048.0f;
    if (g_weather)
    {
        s_left -= dt;
        if (s_left <= 0.0f) NextWeather();
    }
    want = (g_weather && s_kind != WEATHER_CLEAR) ? 1.0f : 0.0f;
    if (s_strength < want) { s_strength += dt / FADE_SECONDS; if (s_strength > 1.0f) s_strength = 1.0f; }
    if (s_strength > want) { s_strength -= dt / FADE_SECONDS; if (s_strength < 0.0f) s_strength = 0.0f; }
    s_flash -= dt;
    if (s_strength <= 0.0f) return;

    ScanColumns(FastRound(x), FastRound(z));
    s_rain_wait -= dt;
    if (s_rain_wait <= 0.0f)
    {
        s_rain_wait = RAIN_LOOP;
        if (s_strength > 0.15f) RainSound(under_water);
    }

    /* Lightning, and its thunder a little later */
    if (s_thunder_wait > 0.0f)
    {
        s_thunder_wait -= dt;
        if (s_thunder_wait <= 0.0f)
            Sound_PlayVolume(SND_THUNDER, (under_water || s_covered ? -9.0f : -1.0f) - (float)Rnd(6));
    }
    if (s_kind != WEATHER_STORM || s_strength < 1.0f) return;
    s_bolt_wait -= dt;
    if (s_bolt_wait > 0.0f) return;
    s_bolt_wait = 9.0f + (float)Rnd(17);
    s_flash = 0.34f;
    s_thunder_wait = 0.4f + (float)Rnd(20) * 0.1f;
}

/* Position of one drop.  It falls through the box around the eye, and comes
   back at the top in another place.                                        */
static void Fall(int i, float speed, float* p)
{
    float h = Hash(i, 1) * HEIGHT - s_time * speed * (0.85f + 0.3f * Hash(i, 2));
    float base = s_eye[1] - BELOW, x0, z0;
    int   turn = FastFloor((h - base) / HEIGHT);

    p[1] = h - (float)turn * HEIGHT;
    p[0] = Hash(i, turn * 2 + 3) * (float)AREA;
    p[2] = Hash(i, turn * 2 + 4) * (float)AREA;
    /* Repeat the box across the world, so that walking does not move rain   */
    x0 = s_eye[0] - (float)(AREA / 2); z0 = s_eye[2] - (float)(AREA / 2);
    p[0] -= (float)(FastFloor((p[0] - x0) / (float)AREA) * AREA);
    p[2] -= (float)(FastFloor((p[2] - z0) / (float)AREA) * AREA);
}

static const Column* ColumnUnder(const float* p)
{
    int x = FastRound(p[0]), z = FastRound(p[2]);
    const Column* c = ColumnAt(x, z);
    return (c->valid && c->x == x && c->z == z) ? c : NULL;
}

static void Flush(int quads)
{
    if (quads) g_pd3dDevice->DrawPrimitiveUP(D3DPT_QUADLIST, (UINT)quads, s_vert,
        sizeof(WetVert));
}

void Weather_Draw(float daylight, float rx)
{
    float rightx = cosf(rx), rightz = sinf(rx);
    int   i, k, n = 0, count = (int)((float)DROPS * s_strength);
    int   lum = 90 + (int)(165.0f * daylight);
    DWORD rain = D3DCOLOR_ARGB(0x78, lum * 180 / 255, lum * 200 / 255, lum * 235 / 255);
    DWORD snow = D3DCOLOR_ARGB(0xE6, lum, lum, lum);

    if (!count) return;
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
    g_pd3dDevice->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);

    for (i = 0; i < count; i++)
    {
        const Column* c;
        WetVert* v = s_vert + n * 4;
        float p[3], half, tall, floor_y;
        int   cold;

        Fall(i, RAIN_SPEED, p);
        c = ColumnUnder(p);
        if (!c) continue;
        cold = c->cold;
        if (cold)
        {
            Fall(i, SNOW_SPEED, p);
            p[0] += 0.25f * sinf(s_time * 1.3f + (float)i);
            p[2] += 0.25f * cosf(s_time * 1.1f + (float)i);
            c = ColumnUnder(p);
            if (!c) continue;
        }
        half = cold ? 0.035f : 0.012f;
        tall = cold ? 0.07f : 0.75f;
        floor_y = (float)c->top + 0.5f;
        if (p[1] + tall <= floor_y) continue;
        for (k = 0; k < 4; k++)
        {
            float s = (k == 0 || k == 3) ? -half : half;
            v[k].x = p[0] + rightx * s;
            v[k].z = p[2] + rightz * s;
            v[k].y = k >= 2 ? p[1] + tall : p[1] < floor_y ? floor_y : p[1];
            v[k].c = cold ? snow : rain;
        }
        if (++n == BATCH) { Flush(n); n = 0; }
    }
    Flush(n);

    g_pd3dDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
    g_pd3dDevice->SetRenderState(D3DRS_ZWRITEENABLE, TRUE);
    g_pd3dDevice->SetRenderState(D3DRS_CULLMODE, D3DCULL_CW);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
}

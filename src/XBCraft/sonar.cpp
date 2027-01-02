/*---------------------------------------------------------------------------
    XbCraft - sonar.cpp
    See sonar.h.
---------------------------------------------------------------------------*/

#include <xtl.h>
#include "chunks.h"
#include "config.h"
#include "hud.h"
#include "input.h"
#include "item.h"
#include "sonar.h"
#include "sound.h"
#include "util.h"

#define DEPTH        14
#define SIDE         2
#define STEPS        4              /* of a vibration                       */
#define STEP_SECONDS 0.13f          /* the motors accept 10 changes a second */

typedef struct {
    int   sound;
    DWORD color;
    const char* near_text;
    const char* far_text;
    unsigned char low[STEPS], high[STEPS];      /* motor speeds             */
} Echo;

static const Echo s_echo[ECHO_KINDS] =
{
    { SND_ECHO_DULL, 0xFF909090, "A dull thud: solid rock", "A dull thud: solid rock",
      { 90, 0, 0, 0 }, { 0, 0, 0, 0 } },
    { SND_ECHO_HOLLOW, 0xFF80C0FF, "A hollow echo, close by", "A hollow echo, farther in",
      { 200, 140, 80, 40 }, { 0, 0, 0, 0 } },
    { SND_ECHO_COAL, 0xFFE0A060, "A crackle: coal, close by", "A crackle: coal, farther in",
      { 160, 0, 160, 0 }, { 60, 0, 60, 0 } },
    { SND_ECHO_IRON, 0xFFFFD0A0, "A metallic ring: iron, close by", "A metallic ring: iron, farther in",
      { 0, 0, 0, 0 }, { 255, 180, 110, 50 } },
    { SND_ECHO_LUMINITE, 0xFF7CFF3A, "A clear chime: luminite, close by", "A clear chime: luminite, farther in",
      { 0, 0, 0, 0 }, { 120, 0, 190, 255 } }
};

static int   s_kind = 0, s_waiting = 0;
static float s_wait = 0.0f, s_distance = 0.0f;
static int   s_step = STEPS;
static float s_step_wait = 0.0f;

static int KindOf(int w)
{
    if (w == EMPTY || is_water(w) || w == LANTERN_HANGING) return ECHO_HOLLOW;
    if (w == COAL_ORE) return ECHO_COAL;
    if (w == IRON_ORE) return ECHO_IRON;
    if (w == LUMINITE_ORE) return ECHO_LUMINITE;
    return ECHO_DULL;
}

int Sonar_Listen(int x, int y, int z, const int* in, float* distance)
{
    /* One answer for each strike.  Rare things are heard over nearer ones  */
    static const float loud[ECHO_KINDS] = { 0.0f, 0.0f, 2.0f, 4.0f, 8.0f };
    int   d, a, b, kind = ECHO_DULL;
    float best = 1000.0f;

    *distance = 0.0f;
    for (d = 1; d <= DEPTH; d++)
        for (a = -SIDE; a <= SIDE; a++)
            for (b = -SIDE; b <= SIDE; b++)
            {
                int   cx = x + in[0] * d, cy = y + in[1] * d, cz = z + in[2] * d;
                int   k, off = ABS(a) > ABS(b) ? ABS(a) : ABS(b);
                float far_ = (float)d + 0.5f * (float)off;
                if (in[0]) { cy += a; cz += b; }
                else if (in[1]) { cx += a; cz += b; }
                else { cx += a; cy += b; }
                if (cy < WORLD_Y_MIN || !Chunks_IsLoaded(cx, cz)) continue;
                k = KindOf(Chunks_GetBlock(cx, cy, cz));
                /* An opening counts only straight ahead, or else the edge
                   of the tunnel that the player stands in would answer     */
                if (k == ECHO_DULL || (k == ECHO_HOLLOW && off > (d > 3 ? 1 : 0))) continue;
                if (far_ - loud[k] >= best) continue;
                best = far_ - loud[k];
                kind = k;
                *distance = far_;
            }
    return kind;
}

void Sonar_Strike(int x, int y, int z, const int* in)
{
    s_kind = Sonar_Listen(x, y, z, in, &s_distance);
    s_waiting = 1;
    s_wait = 0.16f + 0.03f * s_distance;
    Sound_Play(SND_HAMMER);
}

void Sonar_Update(float dt)
{
    const Echo* e = &s_echo[s_kind];
    if (s_waiting)
    {
        s_wait -= dt;
        if (s_wait <= 0.0f)
        {
            s_waiting = 0;
            s_step = 0;
            s_step_wait = 0.0f;
            Sound_PlayVolume(e->sound, -0.7f * s_distance);
            Hud_Message(s_distance <= 5.0f ? e->near_text : e->far_text);
            Hud_Pulse(e->color);
        }
    }
    if (s_step >= STEPS) { SetRumble(0, 0); return; }
    SetRumble((WORD)(e->low[s_step] * 257), (WORD)(e->high[s_step] * 257));
    s_step_wait += dt;
    if (s_step_wait >= STEP_SECONDS) { s_step_wait = 0.0f; s_step++; }
}

void Sonar_Stop(void)
{
    s_waiting = 0;
    s_step = STEPS;
    SetRumble(0, 0);
}

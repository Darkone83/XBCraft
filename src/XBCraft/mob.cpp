/*---------------------------------------------------------------------------
    XbCraft - mob.cpp
    Movement, behavior, combat, spawning, and saving.  See mob.h.

    Movement runs every frame.  Each mob decides what to do ten times a
    second, and the mobs take turns, so the cost per frame stays flat.
---------------------------------------------------------------------------*/

#include <xtl.h>
#include <math.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include "config.h"
#include "mob.h"
#include "mobdef.h"
#include "drops.h"
#include "chunks.h"
#include "item.h"
#include "shape.h"
#include "render.h"
#include "stream.h"
#include "slot.h"
#include "util.h"
#include "game.h"
#include "sound.h"
#include "weather.h"
#include "grow.h"
#include "survival.h"

#define MOB_MAX          MOB_SLOTS
#define STATUE_MAX       12
#define STATUE_RANGE     40.0f
#define WAKE_RANGE       3.4f
#define WAKE_CHEST       14.0f
#define LEAVE_RANGE      20.0f      /* from its base: then it goes back     */
#define OWN_MAX          32         /* own animals in one world            */
#define OWN_NEAR         14         /* of them, how many are about at once */
#define OWN_RETURN       72.0f      /* they come back at this distance     */
#define HOME_RANGE       12.0f      /* without a fence they stay this close */
#define GROW_SECONDS     600.0f     /* from young to grown: one day        */
#define WOOL_SECONDS     420.0f
#define MILK_SECONDS     300.0f
#define MATE_SECONDS     45.0f      /* how long a fed animal looks          */
#define MATE_REST        300.0f
#define YOUNG_SIZE       0.55f
#define FRIENDLY_CAP     8
#define HOSTILE_CAP      8
#define KNOCKER_CAP      2
#define CHIMEBACK_CAP    3
#define MOSSBACK_CAP     2          /* of the FRIENDLY_CAP animals         */
#define LURE_RANGE       9.0f
#define ANGER_SECONDS    12.0f
#define GOAL_SECONDS     22.0f
#define LOSE_HEIGHT      24.0f      /* other caves are out of reach        */
#define SHOT_MAX         12
#define ARROW            -1         /* Shot type: fired by the player      */
#define ARROW_SPEED      26.0f
#define ARROW_GRAVITY    9.0f
#define ARROW_DAMAGE     6

#define THINK_SECONDS    0.1f
#define ACTIVE_RANGE     40.0f      /* beyond this, mobs stand still       */
#define DRAW_RANGE       72.0f
#define FRIENDLY_LOSE    100.0f     /* beyond this, mobs are removed       */
#define HOSTILE_LOSE     56.0f

#define GRAVITY          25.0f
#define FALL_MAX         30.0f
#define JUMP_SPEED       8.2f
#define TURN_SPEED       7.0f
#define HURT_SECONDS     0.25f
#define BODY_SECONDS     1.0f       /* a body lies this long               */
#define HIT_POINT        0.6f       /* fraction of the attack clip         */
#define SUN_SECONDS      1.0f
#define SUN_DAMAGE       3
#define SHOT_SPEED       11.0f
#define SHOT_GRAVITY     8.0f
#define SHOT_SECONDS     4.0f

/* Knockers are blind */
#define FEEL_RANGE       2.3f       /* they notice anyone this close       */
#define HEAR_SECONDS     12.0f      /* how long they look for a noise      */
#define KNOCKER_LIGHT    10         /* too bright for them                 */
#define HAMMER_RANGE     26.0f
#define ROLL_SECONDS     5.0f

int g_mobs = MOBS_ALL;

typedef struct {
    int   active;
    int   type;
    int   hp;
    float pos[3], vel[3];
    float yaw, want_yaw;
    float walk;                     /* wanted speed, fraction of stat      */
    int   ground, blocked;
    /* Timers, in seconds */
    float think, plan, flee, hurt, dead, cool, sun, stuck, voice;
    float attack;                   /* time since the attack began, or -1  */
    int   landed;                   /* this attack has done its damage     */
    int   angry;
    float hear, heard[3];           /* time left to check a noise, and where */
    float roll;                     /* chimeback: time left rolled up.
                                       mossback: time left angry           */
    float shed;                     /* time to the next crystal, or to the
                                       next growth around a mossback       */
    int   going;                    /* animals: heard[] is where to go     */
    int   own;                      /* fed by the player: never removed    */
    float home[2];                  /* x and z that an own animal keeps to */
    float young;                    /* seconds until it is grown           */
    float wool;                     /* seconds until wool or milk is back  */
    float mate, rest;               /* looks for a mate, rests after that  */
    int   asleep;                   /* sentinels                           */
    int   base[3];                  /* their STATUE                        */
    float lost;                     /* seconds without a way to the player */
    int   clip;
    float clip_ms;
} Mob;

typedef struct {
    int   active, type, damage;
    float pos[3], vel[3], life;
} Shot;

static Mob   s_mob[MOB_MAX];
static Shot  s_shot[SHOT_MAX];

/* Own animals that are far away wait here, and come back with the player.
   This is also how they are saved.                                         */
typedef struct {
    unsigned char  type;            /* MOB_* + 1, or 0 for a free entry    */
    unsigned char  hp;
    unsigned short young, wool, rest;       /* seconds                     */
    float          x, y, z, yaw, home_x, home_z;
} HerdRecord;

static HerdRecord s_herd[OWN_MAX];
static float s_herd_wait = 0.0f;

typedef struct { int on, x, y, z; } Statue;
static Statue s_statue[STATUE_MAX];
static float  s_statue_wait = 0.0f;
static int   s_live[MOB_TYPES];
static float s_try = 0.0f;
static float s_wait_friendly = 0.0f, s_wait_hostile = 0.0f, s_wait_cave = 0.0f;

/* Three knocks from one knocker */
static int   s_knocks = 0, s_knock_from = 0;
static float s_knock_wait = 0.0f;
static float s_quiet = 1000.0f;     /* time since the player made a noise  */
static float s_ms = 0.0f;

/* Own generator, so that mobs do not change what blocks drop               */
static unsigned int s_rand = 1;
static int Rnd(int n)
{
    s_rand = s_rand * 1103515245u + 12345u;
    return (int)((s_rand >> 16) & 0x7FFF) % n;
}
static float RndF(float lo, float hi)
{
    return lo + (hi - lo) * (float)Rnd(10001) / 10000.0f;
}

static int IsHostile(int type)
{
    return (type >= MOB_GHOUL && type <= MOB_KNOCKER) || type == MOB_SENTINEL;
}
static int IsHerd(int type) { return type <= MOB_CHICKEN || type == MOB_MOSSBACK; }

static float WrapAngle(float a)
{
    while (a > PI) a -= PI * 2.0f;
    while (a < -PI) a += PI * 2.0f;
    return a;
}

/* Direction (x, z) as a yaw */
static float YawOf(float x, float z) { return atan2f(x, -z); }

/* =========================================================================
   World queries.  Blocks are centred on integer coordinates.
========================================================================= */

static int Cell(float v) { return FastFloor(v + 0.5f); }

static int Solid(int x, int y, int z)
{
    int w = Chunks_GetBlock(x, y, z);
    return w != EMPTY && is_obstacle(w) && !Chunks_IsHidden(w);
}

/* As Solid(), but for a box.  Slabs, stairs, and furniture fill only a part
   of their cell.                                                           */
static int SolidIn(int x, int y, int z, const float* lo, const float* hi)
{
    ShapeBox box[SHAPE_MAX];
    float    at[3];
    int      i, k, n, w = Chunks_GetBlock(x, y, z);
    if (w == EMPTY || !is_obstacle(w) || Chunks_IsHidden(w)) return 0;
    if (!is_partial(w)) return 1;
    at[0] = (float)x - 0.5f; at[1] = (float)y - 0.5f; at[2] = (float)z - 0.5f;
    n = Shape_Solid(w, box);
    for (i = 0; i < n; i++)
    {
        for (k = 0; k < 3; k++)
            if (hi[k] <= at[k] + (float)box[i].lo[k] / 16.0f ||
                lo[k] >= at[k] + (float)box[i].hi[k] / 16.0f) break;
        if (k == 3) return 1;
    }
    return 0;
}

static int SolidPoint(const float* p)
{
    return SolidIn(Cell(p[0]), Cell(p[1]), Cell(p[2]), p, p);
}

static int WaterAt(const float* p, float up)
{
    return is_water(Chunks_GetBlock(Cell(p[0]), Cell(p[1] + up), Cell(p[2])));
}

static int BoxHits(const float* p, float half, float height)
{
    const float e = 0.001f;
    int x0 = Cell(p[0] - half + e), x1 = Cell(p[0] + half - e);
    int y0 = Cell(p[1] + e), y1 = Cell(p[1] + height - e);
    int z0 = Cell(p[2] - half + e), z1 = Cell(p[2] + half - e);
    int x, y, z;
    float lo[3], hi[3];
    lo[0] = p[0] - half + e; lo[1] = p[1] + e; lo[2] = p[2] - half + e;
    hi[0] = p[0] + half - e; hi[1] = p[1] + height - e; hi[2] = p[2] + half - e;
    for (y = y0; y <= y1; y++)
        for (x = x0; x <= x1; x++)
            for (z = z0; z <= z1; z++)
                if (SolidIn(x, y, z, lo, hi)) return 1;
    return 0;
}

/* One axis at a time.  A move that ends inside a block stops at its face.
   Moves must be shorter than one block.                                   */
int Mob_MoveBox(float* p, const float* delta, float half, float height)
{
    static const int order[3] = { 1, 0, 2 };
    int i, result = 0;

    for (i = 0; i < 3; i++)
    {
        int   a = order[i];
        float d = delta[a], old = p[a];
        float lo = (a == 1) ? 0.0f : half, hi = (a == 1) ? height : half;
        if (d == 0.0f) continue;
        p[a] = old + d;
        if (!BoxHits(p, half, height)) continue;
        if (d > 0.0f) p[a] = (float)Cell(p[a] + hi - 0.001f) - 0.5f - hi;
        else          p[a] = (float)Cell(p[a] - lo + 0.001f) + 0.5f + lo;
        /* Already inside something: stay put                              */
        if ((p[a] - old) * d < 0.0f) p[a] = old;
        result |= (a != 1) ? MOVE_WALL : (d > 0.0f) ? MOVE_CEILING : MOVE_FLOOR;
    }
    return result;
}

/* Brightness of a cell, 0 to 15, at this time of day */
static int Brightness(int x, int y, int z, float daylight, int* sky)
{
    int sun, torch, s;
    Chunks_Light(x, y, z, &sun, &torch);
    if (sky) *sky = sun;
    s = (int)((float)sun * daylight + 0.5f);
    return s > torch ? s : torch;
}

/* 1 if nothing solid lies between two points */
static int ClearView(const float* a, const float* b)
{
    float d[3], len;
    int   i, n;
    for (i = 0; i < 3; i++) d[i] = b[i] - a[i];
    len = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    n = (int)(len * 2.0f) + 1;
    for (i = 1; i < n; i++)
    {
        float t = (float)i / (float)n, at[3];
        at[0] = a[0] + d[0] * t; at[1] = a[1] + d[1] * t; at[2] = a[2] + d[2] * t;
        if (SolidPoint(at)) return 0;
    }
    return 1;
}

/* 1 if a blow can pass between two points.  Finer than ClearView, and it
   does not slip through the seam between two blocks that touch at a corner */
static int ClearBlow(const float* a, const float* b)
{
    float d[3], t, at[3];
    int   i, n, x, y, z, px = Cell(a[0]), pz = Cell(a[2]);
    for (i = 0; i < 3; i++) d[i] = b[i] - a[i];
    n = (int)(sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]) * 8.0f) + 1;
    for (i = 1; i <= n; i++)
    {
        t = (float)i / (float)n;
        at[0] = a[0] + d[0] * t; at[1] = a[1] + d[1] * t; at[2] = a[2] + d[2] * t;
        x = Cell(at[0]); y = Cell(at[1]); z = Cell(at[2]);
        if (SolidPoint(at)) return 0;
        if (x != px && z != pz && Solid(x, y, pz) && Solid(px, y, z)) return 0;
        px = x; pz = z;
    }
    return 1;
}

/* 1 if nothing solid keeps a mob's blow from the player's head or legs    */
static int CanStrike(const Mob* m, const MobDef* d, const MobPlayer* p)
{
    float a[3], b[3];
    a[0] = m->pos[0]; a[1] = m->pos[1] + d->h.height * 0.85f; a[2] = m->pos[2];
    b[0] = p->x; b[1] = p->y + p->eye; b[2] = p->z;
    if (ClearBlow(a, b)) return 1;
    b[1] = p->y + 0.3f;
    return ClearBlow(a, b);
}

/* Blocks down to the floor ahead of a mob, up to 5 */
static int DropAhead(const Mob* m, float half)
{
    float r = half + 0.5f;
    int   x = Cell(m->pos[0] + sinf(m->want_yaw) * r);
    int   z = Cell(m->pos[2] - cosf(m->want_yaw) * r);
    int   y = Cell(m->pos[1] + 0.01f), n, w;
    if (!Chunks_IsLoaded(x, z)) return 5;
    for (n = 0; n < 5; n++)
    {
        w = Chunks_GetBlock(x, y - 1 - n, z);
        if (is_water(w)) return IsHostile(m->type) ? 0 : 5;     /* stay dry  */
        if (Solid(x, y - 1 - n, z)) break;
    }
    return n;
}

/* =========================================================================
   Pool
========================================================================= */


/* What each species sounds like: idle, then hurt */
typedef struct { unsigned char idle, idles, hurt, hurts; float hurt_pitch; } Voice;
static const Voice s_voice[MOB_TYPES] = {
    { SND_PIG1, 3,      SND_PIG1, 3,         1.25f },
    { SND_SHEEP1, 3,    SND_SHEEP1, 3,       1.2f },
    { SND_CHICKEN1, 3,  SND_CHICKEN2, 2,     1.25f },
    { SND_GHOUL1, 3,    SND_GHOUL_HURT, 1,   1.0f },
    { SND_CRAWLER1, 2,  SND_CRAWLER_HURT, 1, 1.0f },
    { SND_SPITTER1, 2,  SND_SPITTER_HURT, 1, 1.0f },
    { SND_KNOCKER, 1,   SND_KNOCKER_HURT, 1, 1.0f },
    { SND_CHIMEBACK1, 2, SND_CHIMEBACK_HURT, 1, 1.0f },
    { SND_MOSSBACK, 1,  SND_MOSSBACK, 1,     0.75f },
    { SND_BREAK_STONE, 1, SND_DIG_STONE1, 3, 0.70f }
};

static void Speak(const Mob* m, int hurt, float pitch)
{
    const Voice* v = &s_voice[m->type];
    if (hurt) Sound_PlayAt(v->hurt, v->hurts, m->pos[0], m->pos[1], m->pos[2],
        v->hurt_pitch * pitch);
    else Sound_PlayAt(v->idle, v->idles, m->pos[0], m->pos[1], m->pos[2], pitch);
}

static int CountKind(int hostile)
{
    int i, n = 0;
    for (i = 0; i < MOB_MAX; i++)
        if (s_mob[i].active && IsHostile(s_mob[i].type) == hostile) n++;
    return n;
}

static int CountType(int type)
{
    int i, n = 0;
    for (i = 0; i < MOB_MAX; i++) n += s_mob[i].active && s_mob[i].type == type;
    return n;
}

static int OwnNear(void)
{
    int i, n = 0;
    for (i = 0; i < MOB_MAX; i++) n += s_mob[i].active && s_mob[i].own;
    return n;
}

/* Wild animals on the surface */
static int CountHerd(void) { return CountKind(0) - CountType(MOB_CHIMEBACK) - OwnNear(); }

int Mob_Count(void) { return CountKind(0) + CountKind(1); }
float Mob_Milliseconds(void) { return s_ms; }

static Mob* Add(int type, int hp, float x, float y, float z)
{
    int i;
    for (i = 0; i < MOB_MAX; i++)
    {
        Mob* m = &s_mob[i];
        if (m->active) continue;
        memset(m, 0, sizeof(*m));
        m->active = 1;
        m->type = type;
        m->hp = hp;
        m->pos[0] = x; m->pos[1] = y; m->pos[2] = z;
        m->yaw = m->want_yaw = RndF(-PI, PI);
        m->attack = -1.0f;
        m->think = (float)i * (THINK_SECONDS / (float)MOB_MAX);
        m->clip_ms = RndF(0.0f, 2000.0f);
        m->voice = RndF(2.0f, 14.0f);
        /* A mossback helps plants from the start.  A crystal takes time    */
        m->shed = type == MOB_MOSSBACK ? RndF(2.0f, 6.0f) : RndF(120.0f, 400.0f);
        return m;
    }
    return NULL;
}

void Mob_Clear(void)
{
    memset(s_mob, 0, sizeof(s_mob));
    memset(s_shot, 0, sizeof(s_shot));
    memset(s_herd, 0, sizeof(s_herd));
    memset(s_statue, 0, sizeof(s_statue));
    s_statue_wait = 0.0f;
    s_herd_wait = 0.0f;
    s_wait_friendly = s_wait_hostile = s_wait_cave = 0.0f;
    s_knocks = 0;
    s_quiet = 1000.0f;
    s_rand = GetTickCount() | 1;
}

void Mob_ClearHostile(void)
{
    int i;
    for (i = 0; i < MOB_MAX; i++)
        if (s_mob[i].active && IsHostile(s_mob[i].type)) s_mob[i].active = 0;
    memset(s_shot, 0, sizeof(s_shot));
}

/* =========================================================================
   Spawning
========================================================================= */

static float Dist2(float x, float z, const MobPlayer* p)
{
    return (x - p->x) * (x - p->x) + (z - p->z) * (z - p->z);
}

/* 1 if the player is looking towards (x, z) */
static int InView(float x, float z, const MobPlayer* p)
{
    return fabsf(WrapAngle(YawOf(x - p->x, z - p->z) - p->rx)) < 1.0f;
}

/* The kind of animal that there is least of, so that herds stay mixed      */
static int Rarest(void)
{
    int i, n[3] = { 0, 0, 0 }, best = Rnd(3);
    for (i = 0; i < MOB_MAX; i++)
        if (s_mob[i].active && s_mob[i].type <= MOB_CHICKEN) n[s_mob[i].type - MOB_PIG]++;
    if (Rnd(4) == 0 && CountType(MOB_MOSSBACK) < MOSSBACK_CAP) return MOB_MOSSBACK;
    for (i = 0; i < 3; i++) if (n[i] < n[best]) best = i;
    return MOB_PIG + best;
}

/* Animals stand on grass, in daylight.  The distance keeps them inside the
   chunks that have light data.                                            */
static int SpawnFriendly(const MobPlayer* p, float daylight, int anywhere)
{
    int x = Cell(p->x) + Rnd(65) - 32, z = Cell(p->z) + Rnd(65) - 32;
    int type = Rarest();
    int i, n, y, made = 0;
    const MobDef* d;

    if (Dist2((float)x, (float)z, p) < (anywhere ? 36.0f : 400.0f)) return 0;
    if (!anywhere && InView((float)x, (float)z, p)) return 0;
    d = Mobdef_Get(type);
    if (!d) return 0;
    n = 1 + Rnd(d->h.group_max ? d->h.group_max : 1);
    for (i = 0; i < n && CountHerd() < FRIENDLY_CAP; i++)
    {
        int   mx = x + (i ? Rnd(7) - 3 : 0), mz = z + (i ? Rnd(7) - 3 : 0);
        float pos[3];
        if (!Chunks_IsLoaded(mx, mz)) continue;
        y = Chunks_HighestBlock(mx, mz);
        if (Chunks_GetBlock(mx, y, mz) != GRASS) continue;
        if (Brightness(mx, y + 1, mz, daylight, NULL) < d->h.light_min) continue;
        pos[0] = (float)mx; pos[1] = (float)y + 0.5f; pos[2] = (float)mz;
        if (BoxHits(pos, d->h.half_width, d->h.height)) continue;
        if (Add(type, d->h.health, pos[0], pos[1], pos[2])) made++;
    }
    return made;
}

/* 1 if no daylight ever reaches this place, well below the ground          */
static int Underground(int x, int y, int z)
{
    int sun, torch;
    Chunks_Light(x, y, z, &sun, &torch);
    return sun == 0 && y + 4 < Chunks_HighestBlock(x, z);
}

static int PlayerUnderground(const MobPlayer* p)
{
    return Underground(Cell(p->x), Cell(p->y + 1.0f), Cell(p->z));
}

/* Find a floor near a random place around the player.  Returns 0 if there is
   none that a mob could stand on.                                          */
static int FindFloor(const MobPlayer* p, int* cell, float* pos, float nearest)
{
    int   x = Cell(p->x) + Rnd(73) - 36, z = Cell(p->z) + Rnd(73) - 36;
    int   y = Cell(p->y) + Rnd(25) - 12, i, w;
    float dy;

    if (y < 2) y = 2;
    if (!Chunks_IsLoaded(x, z)) return 0;
    for (i = 0; i < 16 && Solid(x, y, z); i++) y++;
    for (i = 0; i < 24 && y > 1 && !Solid(x, y - 1, z); i++) y--;
    w = Chunks_GetBlock(x, y - 1, z);
    if (Solid(x, y, z) || !Solid(x, y - 1, z) || w == LEAVES || w == CLOUD) return 0;
    if (w == FENCE || is_gate(w) || is_water(Chunks_GetBlock(x, y, z))) return 0;
    pos[0] = (float)x; pos[1] = (float)y - 0.5f; pos[2] = (float)z;
    dy = pos[1] - p->y;
    cell[0] = x; cell[1] = y; cell[2] = z;
    return Dist2(pos[0], pos[2], p) + dy * dy >= nearest * nearest;
}

/* Enemies stand anywhere dark: the surface at night, and caves and unlit
   mines at any time.  Caves stay empty while the player is on the surface,
   so that they do not use up the limit.                                    */
static int SpawnHostile(const MobPlayer* p, float daylight)
{
    int   roll, type, c[3];
    float pos[3];
    const MobDef* d;

    if (!FindFloor(p, c, pos, 16.0f)) return 0;
    /* Crawlers are wide, so more of their places are refused.  This gives
       about 45, 35, and 20 percent.                                       */
    roll = Rnd(100);
    type = roll < 31 ? MOB_GHOUL : roll < 86 ? MOB_CRAWLER : MOB_SPITTER;
    if (Underground(c[0], c[1], c[2]))
    {
        if (!PlayerUnderground(p)) return 0;
        if (Rnd(100) < 35 && CountType(MOB_KNOCKER) < KNOCKER_CAP) type = MOB_KNOCKER;
    }
    d = Mobdef_Get(type);
    if (!d || Brightness(c[0], c[1], c[2], daylight, NULL) > d->h.light_max) return 0;
    if (BoxHits(pos, d->h.half_width, d->h.height)) return 0;
    return Add(type, d->h.health, pos[0], pos[1], pos[2]) != NULL;
}

/* Chimebacks live in caves */
static int SpawnChimeback(const MobPlayer* p, float daylight)
{
    int   c[3];
    float pos[3];
    const MobDef* d;

    if (!PlayerUnderground(p) || !FindFloor(p, c, pos, 12.0f) ||
        !Underground(c[0], c[1], c[2])) return 0;
    d = Mobdef_Get(MOB_CHIMEBACK);
    if (!d || Brightness(c[0], c[1], c[2], daylight, NULL) > d->h.light_max) return 0;
    if (BoxHits(pos, d->h.half_width, d->h.height)) return 0;
    return Add(MOB_CHIMEBACK, d->h.health, pos[0], pos[1], pos[2]) != NULL;
}

void Mob_Populate(const MobPlayer* p)
{
    int i;
    if (g_mobs == MOBS_OFF) return;
    for (i = MOB_PIG; i <= MOB_CHICKEN; i++) Mobdef_LoadNow(i);
    Mobdef_LoadNow(MOB_MOSSBACK);
    for (i = 0; i < 400 && CountHerd() < FRIENDLY_CAP; i++)
        SpawnFriendly(p, 1.0f, 1);
}

static void Spawning(float dt, const MobPlayer* p, float daylight)
{
    s_wait_friendly -= dt;
    s_wait_hostile -= dt;
    s_try -= dt;
    if (s_try > 0.0f) return;
    s_try = 0.2f;

    if (g_mobs >= MOBS_FRIENDLY && s_wait_friendly <= 0.0f &&
        CountHerd() < FRIENDLY_CAP && daylight > 0.6f)
        if (SpawnFriendly(p, daylight, 0)) s_wait_friendly = 20.0f;

    s_wait_cave -= 0.2f;
    if (g_mobs >= MOBS_FRIENDLY && s_wait_cave <= 0.0f &&
        CountType(MOB_CHIMEBACK) < CHIMEBACK_CAP && SpawnChimeback(p, daylight))
        s_wait_cave = 25.0f;

    if (g_mobs == MOBS_ALL && p->prey && s_wait_hostile <= 0.0f &&
        CountKind(1) - CountType(MOB_SENTINEL) < HOSTILE_CAP)
        if (SpawnHostile(p, daylight)) s_wait_hostile = 3.0f;
}

/* =========================================================================
   Sentinels
========================================================================= */

void Mob_Statue(int x, int y, int z)
{
    Statue* s = NULL;
    int     i;
    for (i = 0; i < STATUE_MAX; i++)
    {
        if (!s_statue[i].on) { if (!s) s = &s_statue[i]; continue; }
        if (s_statue[i].x == x && s_statue[i].y == y && s_statue[i].z == z) return;
    }
    if (!s) return;
    s->on = 1;
    s->x = x; s->y = y; s->z = z;
}

static void Rouse(Mob* m)
{
    if (!m->asleep) return;
    m->asleep = 0;
    m->angry = 1;
    m->lost = 0.0f;
    m->cool = 0.8f;
    m->clip_ms = 0.0f;
    Sound_PlayAt(SND_ROLL, 1, m->pos[0], m->pos[1], m->pos[2], 0.45f);
    Speak(m, 0, 0.55f);
}

void Mob_Wake(float x, float y, float z)
{
    int i;
    for (i = 0; i < MOB_MAX; i++)
    {
        Mob* m = &s_mob[i];
        if (m->active && m->type == MOB_SENTINEL && m->dead <= 0.0f &&
            fabsf(m->pos[0] - x) < WAKE_CHEST && fabsf(m->pos[1] - y) < 6.0f &&
            fabsf(m->pos[2] - z) < WAKE_CHEST) Rouse(m);
    }
}

int Mob_IsSentinel(int i)
{
    return i >= 0 && i < MOB_MAX && s_mob[i].active && s_mob[i].type == MOB_SENTINEL;
}

/* Put a sleeping one on each base near the player that has none            */
static void UpdateStatues(float dt, const MobPlayer* p)
{
    int i, k;
    s_statue_wait -= dt;
    if (s_statue_wait > 0.0f || !p->prey || g_mobs != MOBS_ALL) return;
    s_statue_wait = 0.5f;
    for (i = 0; i < STATUE_MAX; i++)
    {
        Statue*       s = &s_statue[i];
        const MobDef* d;
        Mob*          m;
        if (!s->on) continue;
        if (!Chunks_IsLoaded(s->x, s->z) || Chunks_GetBlock(s->x, s->y, s->z) != STATUE)
        {
            s->on = 0;
            continue;
        }
        if (Dist2((float)s->x, (float)s->z, p) > STATUE_RANGE * STATUE_RANGE ||
            fabsf((float)s->y - p->y) > LOSE_HEIGHT - 4.0f) continue;
        for (k = 0; k < MOB_MAX; k++)
            if (s_mob[k].active && s_mob[k].type == MOB_SENTINEL && s_mob[k].base[0] == s->x &&
                s_mob[k].base[1] == s->y && s_mob[k].base[2] == s->z) break;
        if (k < MOB_MAX) continue;
        d = Mobdef_Get(MOB_SENTINEL);
        if (!d) return;                     /* still loading                */
        m = Add(MOB_SENTINEL, d->h.health, (float)s->x, (float)s->y + 0.5f, (float)s->z);
        if (!m) return;
        m->base[0] = s->x; m->base[1] = s->y; m->base[2] = s->z;
        m->asleep = 1;
        m->yaw = m->want_yaw = PI;
        m->clip_ms = 0.0f;
    }
}

static void Hunt(Mob* m, const MobDef* d, const MobPlayer* p, float dist, float dy);

static void Retire(Mob* m, const MobDef* d)
{
    m->pos[0] = (float)m->base[0]; m->pos[1] = (float)m->base[1] + 0.5f; m->pos[2] = (float)m->base[2];
    m->vel[0] = m->vel[1] = m->vel[2] = 0.0f;
    m->yaw = m->want_yaw = PI;
    m->walk = 0.0f;
    m->hp = d->h.health;
    m->attack = -1.0f;
    m->angry = 0;
    m->asleep = 1;
}

/* Returns 1 while it is after the player */
static int ThinkSentinel(Mob* m, const MobDef* d, const MobPlayer* p, float dist, float dy)
{
    float a[3], b[3], bx, bz;
    int   sees;

    a[0] = m->pos[0]; a[1] = m->pos[1] + d->h.height * 0.85f; a[2] = m->pos[2];
    b[0] = p->x; b[1] = p->y + p->eye; b[2] = p->z;
    sees = p->prey && fabsf(dy) < 6.0f && ClearView(a, b);
    if (m->asleep)
    {
        m->walk = 0.0f;
        if (!sees || dist > WAKE_RANGE || fabsf(dy) > 3.0f) return 0;
        Rouse(m);
        return 1;
    }
    bx = (float)m->base[0] - p->x; bz = (float)m->base[2] - p->z;
    if (sees) m->lost = 0.0f; else m->lost += THINK_SECONDS;
    m->angry = p->prey && m->lost < 8.0f && bx * bx + bz * bz < LEAVE_RANGE * LEAVE_RANGE;
    if (m->angry) { Hunt(m, d, p, dist, dy); return 1; }

    /* Back to its base, where it heals and sleeps                          */
    bx = (float)m->base[0] - m->pos[0]; bz = (float)m->base[2] - m->pos[2];
    if (bx * bx + bz * bz < 0.5f || m->lost > 60.0f) { Retire(m, d); return 0; }
    if (m->stuck <= 0.0f) m->want_yaw = YawOf(bx, bz);
    m->walk = 1.0f;
    return 0;
}

/* A relic that the player has not had yet, and then luminite               */
static void DropRelic(const Mob* m)
{
    int i, first = Rnd(3), id = ITEM_LUMINITE, n = 3;
    for (i = 0; i < 3; i++)
        if (!Surv_Had(ITEM_FEATHER_CHARM + (first + i) % 3))
        {
            id = ITEM_FEATHER_CHARM + (first + i) % 3;
            n = 1;
            break;
        }
    Drop_Add(id, n, m->pos[0], m->pos[1] + 0.6f, m->pos[2]);
    if (Chunks_GetBlock(m->base[0], m->base[1], m->base[2]) == STATUE)
        Chunks_SetBlock(m->base[0], m->base[1], m->base[2], CARVED_SANDSTONE);
}

/* =========================================================================
   Own animals
========================================================================= */

int Mob_OwnCount(void)
{
    int i, n = OwnNear();
    for (i = 0; i < OWN_MAX; i++) n += s_herd[i].type != 0;
    return n;
}

int Mob_Food(int id)
{
    return id == ITEM_GRAIN || id == ITEM_SEEDS || id == ITEM_CARROT || id == ITEM_POTATO ||
        id == HAY;
}

static void ToRecord(const Mob* m, HerdRecord* r)
{
    memset(r, 0, sizeof(*r));
    r->type = (unsigned char)(m->type + 1);
    r->hp = (unsigned char)m->hp;
    r->young = (unsigned short)(m->young > 0.0f ? m->young + 1.0f : 0.0f);
    r->wool = (unsigned short)(m->wool > 0.0f ? m->wool + 1.0f : 0.0f);
    r->rest = (unsigned short)(m->rest > 0.0f ? m->rest + 1.0f : 0.0f);
    r->x = m->pos[0]; r->y = m->pos[1]; r->z = m->pos[2];
    r->yaw = m->yaw;
    r->home_x = m->home[0]; r->home_z = m->home[1];
}

/* Put an own animal away until the player is back.  There is always room:
   no more than OWN_MAX of them exist.                                      */
static void Park(Mob* m)
{
    int i;
    m->active = 0;
    if (m->dead > 0.0f || m->hp <= 0) return;
    for (i = 0; i < OWN_MAX; i++)
        if (!s_herd[i].type) { ToRecord(m, &s_herd[i]); return; }
}

static void Surface(float* pos);
static void UpdateHerd(float dt, const MobPlayer* p)
{
    int i;
    s_herd_wait -= dt;
    if (s_herd_wait > 0.0f || g_mobs < MOBS_FRIENDLY) return;
    s_herd_wait = 0.4f;
    for (i = 0; i < OWN_MAX; i++)
    {
        HerdRecord* r = &s_herd[i];
        Mob* m;
        if (!r->type || Dist2(r->x, r->z, p) > OWN_RETURN * OWN_RETURN ||
            !Chunks_IsLoaded(Cell(r->x), Cell(r->z)) || OwnNear() >= OWN_NEAR) continue;
        {
            float at[3];
            at[0] = r->x; at[1] = r->y; at[2] = r->z;
            Surface(at);
            m = Add(r->type - 1, r->hp, at[0], at[1], at[2]);
        }
        if (!m) return;
        m->own = 1;
        m->yaw = m->want_yaw = WrapAngle(r->yaw);
        m->young = (float)r->young; m->wool = (float)r->wool; m->rest = (float)r->rest;
        m->home[0] = r->home_x; m->home[1] = r->home_z;
        r->type = 0;
    }
}

int Mob_Use(int i, int held, int* made)
{
    Mob* m = &s_mob[i];
    const MobDef* d;
    if (i < 0 || i >= MOB_MAX || !m->active || m->dead > 0.0f || !IsHerd(m->type)) return MOB_USE_NONE;
    d = Mobdef_Get(m->type);
    if (!d) return MOB_USE_NONE;
    if (held == ITEM_SHEARS && m->type == MOB_SHEEP && m->young <= 0.0f)
    {
        if (m->wool > 0.0f) return MOB_USE_WAIT;
        m->wool = WOOL_SECONDS;
        *made = 2 + Rnd(2);
        return MOB_USE_WOOL;
    }
    if (held == ITEM_BUCKET && m->type == MOB_MOSSBACK && m->young <= 0.0f && !m->angry)
    {
        if (m->wool > 0.0f) return MOB_USE_WAIT;
        m->wool = MILK_SECONDS;
        Speak(m, 0, 1.1f);
        return MOB_USE_MILK;
    }
    if (!Mob_Food(held) || m->angry) return MOB_USE_NONE;
    if (!m->own)
    {
        if (Mob_OwnCount() >= OWN_MAX || OwnNear() >= OWN_NEAR) return MOB_USE_MANY;
        m->own = 1;
        m->home[0] = m->pos[0]; m->home[1] = m->pos[2];
        m->flee = 0.0f;
        /* The next animal of its herd may come in its place                */
        Speak(m, 0, 1.1f);
        return MOB_USE_TAMED;
    }
    if (m->hp < d->h.health)
    {
        m->hp += 6;
        if (m->hp > d->h.health) m->hp = d->h.health;
        Speak(m, 0, 1.1f);
        return MOB_USE_FED;
    }
    if (m->young > 0.0f)
    {
        m->young -= GROW_SECONDS * 0.15f;
        Speak(m, 0, 1.4f);
        return MOB_USE_FED;
    }
    if (m->rest > 0.0f || m->mate > 0.0f) return MOB_USE_FULL;
    if (Mob_OwnCount() >= OWN_MAX || OwnNear() >= OWN_NEAR) return MOB_USE_MANY;
    m->mate = MATE_SECONDS;
    Speak(m, 0, 1.1f);
    return MOB_USE_READY;
}

/* Returns 1 if an own animal has decided what to do */
static int ThinkOwn(Mob* m, const MobPlayer* p, float dist)
{
    float dx, dz, d2, best = 144.0f;
    int   i, k = -1;
    const MobDef* d = Mobdef_Get(m->type);

    if (m->type == MOB_CHICKEN && m->young <= 0.0f)
    {
        m->shed -= THINK_SECONDS;
        if (m->shed <= 0.0f)
        {
            m->shed = RndF(240.0f, 420.0f);
            if (g_game_mode == MODE_SURVIVAL)
                Drop_Add(ITEM_EGG, 1, m->pos[0], m->pos[1] + 0.3f, m->pos[2]);
            Speak(m, 0, 1.2f);
        }
    }
    /* Where the player leads it is its new home                            */
    if (p->lure && dist < LURE_RANGE) { m->home[0] = m->pos[0]; m->home[1] = m->pos[2]; }
    if (m->mate > 0.0f)
    {
        for (i = 0; i < MOB_MAX; i++)
        {
            const Mob* o = &s_mob[i];
            if (o == m || !o->active || !o->own || o->type != m->type || o->mate <= 0.0f ||
                o->dead > 0.0f || fabsf(o->pos[1] - m->pos[1]) > 3.0f) continue;
            dx = o->pos[0] - m->pos[0]; dz = o->pos[2] - m->pos[2];
            d2 = dx * dx + dz * dz;
            if (d2 < best) { best = d2; k = i; }
        }
        if (k >= 0)
        {
            Mob*  o = &s_mob[k];
            float close = d ? d->h.half_width * 2.0f + 0.9f : 2.0f;
            if (best < close * close)
            {
                Mob* y = OwnNear() < OWN_NEAR && Mob_OwnCount() < OWN_MAX && d ?
                    Add(m->type, d->h.health, (m->pos[0] + o->pos[0]) * 0.5f, m->pos[1],
                        (m->pos[2] + o->pos[2]) * 0.5f) : NULL;
                m->mate = o->mate = 0.0f;
                if (!y) return 0;
                m->rest = o->rest = MATE_REST;
                y->own = 1;
                y->young = GROW_SECONDS;
                y->home[0] = m->home[0]; y->home[1] = m->home[1];
                Speak(y, 0, 1.5f);
                return 0;
            }
            if (m->stuck <= 0.0f)
                m->want_yaw = YawOf(o->pos[0] - m->pos[0], o->pos[2] - m->pos[2]);
            m->walk = 1.0f;
            m->plan = 0.5f;
            return 1;
        }
    }
    if (p->lure && dist < LURE_RANGE) return 0;
    /* Back to where it belongs */
    dx = m->home[0] - m->pos[0]; dz = m->home[1] - m->pos[2];
    if (dx * dx + dz * dz > HOME_RANGE * HOME_RANGE)
    {
        if (m->stuck <= 0.0f) m->want_yaw = YawOf(dx, dz);
        m->walk = 0.8f;
        m->plan = 1.0f;
        m->going = 0;
        return 1;
    }
    return 0;
}

/* =========================================================================
   Combat
========================================================================= */

static void Hurt(Mob* m, int damage)
{
    if (m->dead > 0.0f || damage <= 0) return;
    if (m->type == MOB_CHIMEBACK)
    {
        /* The first hit gets through, and then the shell is closed        */
        if (m->roll > 0.0f) damage = (damage + 4) / 5;
        else Sound_PlayAt(SND_ROLL, 1, m->pos[0], m->pos[1], m->pos[2], 1.0f);
        m->roll = ROLL_SECONDS;
    }
    Rouse(m);
    m->hp -= damage;
    m->hurt = HURT_SECONDS;
    Speak(m, 1, m->hp > 0 ? 1.0f : 0.8f);
    if (m->hp > 0) return;
    m->dead = 0.001f;
    m->attack = -1.0f;
}

void Mob_Hit(int i, int damage, float dir_x, float dir_z)
{
    Mob*  m = &s_mob[i];
    float len = sqrtf(dir_x * dir_x + dir_z * dir_z);
    if (!m->active || m->dead > 0.0f) return;
    Hurt(m, damage);
    if (m->type == MOB_SENTINEL) return;    /* too heavy to push            */
    if (len > 0.001f)
    {
        m->vel[0] = dir_x / len * 6.0f;
        m->vel[2] = dir_z / len * 6.0f;
    }
    if (m->ground) { m->vel[1] = 4.0f; m->ground = 0; }
    if (IsHostile(m->type)) m->angry = 1;
    if (m->type == MOB_KNOCKER)
    {
        /* It knows where the blow came from                               */
        m->hear = HEAR_SECONDS;
        m->heard[0] = m->pos[0] - dir_x * 2.0f;
        m->heard[1] = m->pos[1];
        m->heard[2] = m->pos[2] - dir_z * 2.0f;
    }
    else if (m->type == MOB_MOSSBACK) m->roll = ANGER_SECONDS;     /* charge   */
    else if (!IsHostile(m->type) && m->type != MOB_CHIMEBACK)
    {
        m->flee = 5.0f;
        m->plan = 0.0f;
    }
}

static void Blow(MobBlow* b, int damage, float dx, float dz)
{
    if (damage <= b->damage) return;        /* only the worst one counts   */
    b->damage = damage;
    b->push_x = dx;
    b->push_z = dz;
}

static void Shoot(const Mob* m, const MobDef* d, const MobPlayer* p)
{
    int i;
    for (i = 0; i < SHOT_MAX; i++)
    {
        Shot* s = &s_shot[i];
        float dx, dy, dz, len, t;
        if (s->active) continue;
        memset(s, 0, sizeof(*s));
        s->active = 1;
        s->type = m->type;
        s->damage = d->h.damage;
        s->life = SHOT_SECONDS;
        s->pos[0] = m->pos[0] + sinf(m->yaw) * (d->h.half_width + 0.2f);
        s->pos[1] = m->pos[1] + d->h.height * 0.7f;
        s->pos[2] = m->pos[2] - cosf(m->yaw) * (d->h.half_width + 0.2f);
        dx = p->x - s->pos[0];
        dy = p->y + p->eye * 0.6f - s->pos[1];
        dz = p->z - s->pos[2];
        len = sqrtf(dx * dx + dz * dz);
        if (len < 0.1f) len = 0.1f;
        /* Aim high enough that gravity brings it down on the player       */
        t = len / SHOT_SPEED;
        s->vel[0] = dx / t;
        s->vel[1] = (dy + 0.5f * SHOT_GRAVITY * t * t) / t;
        s->vel[2] = dz / t;
        return;
    }
}

void Mob_Arrow(const float* o, const float* d)
{
    int i, k;
    for (i = 0; i < SHOT_MAX; i++)
    {
        Shot* s = &s_shot[i];
        if (s->active) continue;
        memset(s, 0, sizeof(*s));
        s->active = 1;
        s->type = ARROW;
        s->damage = ARROW_DAMAGE;
        s->life = SHOT_SECONDS;
        for (k = 0; k < 3; k++)
        {
            s->pos[k] = o[k] + d[k] * 0.4f;
            s->vel[k] = d[k] * ARROW_SPEED;
        }
        return;
    }
}

int Mob_EnemyNear(float x, float y, float z, float range)
{
    int i;
    for (i = 0; i < MOB_MAX; i++)
    {
        const Mob* m = &s_mob[i];
        if (m->active && IsHostile(m->type) && !m->asleep && fabsf(m->pos[0] - x) < range &&
            fabsf(m->pos[1] - y) < range && fabsf(m->pos[2] - z) < range) return 1;
    }
    return 0;
}

/* One short step of a shot.  Clears active when it hits something.         */
static void StepShot(Shot* s, float t, const MobPlayer* p, MobBlow* blow)
{
    float gravity = s->type == ARROW ? ARROW_GRAVITY : SHOT_GRAVITY;
    float len, dir[3], d, dy;
    int   k, hit;

    if (s->type == ARROW)
    {
        len = sqrtf(s->vel[0] * s->vel[0] + s->vel[1] * s->vel[1] + s->vel[2] * s->vel[2]);
        for (k = 0; k < 3; k++) dir[k] = s->vel[k] / len;
        hit = Mob_Cast(s->pos, dir, len * t, &d);
        if (hit >= 0)
        {
            /* Arrows do little against stone                               */
            Mob_Hit(hit, s_mob[hit].type == MOB_SENTINEL ? s->damage / 3 : s->damage,
                s->vel[0], s->vel[2]);
            s->active = 0;
            Sound_PlayAt(SND_ARROW_HIT, 1, s->pos[0], s->pos[1], s->pos[2], 1.0f);
            return;
        }
    }
    s->vel[1] -= gravity * t;
    for (k = 0; k < 3; k++) s->pos[k] += s->vel[k] * t;

    dy = s->pos[1] - p->y;
    if (s->type != ARROW && p->prey && Dist2(s->pos[0], s->pos[2], p) < 0.45f * 0.45f &&
        dy > -0.1f && dy < p->eye + 0.3f)
    {
        Blow(blow, s->damage, s->vel[0], s->vel[2]);
        s->active = 0;
    }
    else if (SolidPoint(s->pos))
    {
        s->active = 0;
        /* Most arrows can be picked up again */
        if (s->type == ARROW && Rnd(4))
            Drop_Add(ITEM_ARROW, 1, s->pos[0] - s->vel[0] * t * 2.0f,
                s->pos[1] - s->vel[1] * t * 2.0f, s->pos[2] - s->vel[2] * t * 2.0f);
    }
    if (!s->active)
        Sound_PlayAt(s->type == ARROW ? SND_ARROW_HIT : SND_SPLAT, 1,
            s->pos[0], s->pos[1], s->pos[2], 1.0f);
}

static void UpdateShots(float dt, const MobPlayer* p, MobBlow* blow)
{
    int i, k, step;
    for (i = 0; i < SHOT_MAX; i++)
    {
        Shot* s = &s_shot[i];
        if (!s->active) continue;
        s->life -= dt;
        if (s->life <= 0.0f) { s->active = 0; continue; }
        /* Short steps, so that a shot cannot pass through a wall          */
        step = (int)(dt * (s->type == ARROW ? ARROW_SPEED : SHOT_SPEED) * 4.0f) + 1;
        for (k = 0; k < step && s->active; k++) StepShot(s, dt / (float)step, p, blow);
    }
}

/* =========================================================================
   Behavior
========================================================================= */

/* Walk a little, stand a little.  Animals drift back to their own kind.    */
static void Wander(Mob* m)
{
    int i;
    if (m->plan > 0.0f) return;
    if (m->walk > 0.0f)
    {
        m->walk = 0.0f;
        m->plan = RndF(2.0f, 7.0f);
        return;
    }
    m->walk = IsHostile(m->type) ? 0.5f : 0.6f;
    m->plan = RndF(1.5f, 4.0f);
    m->want_yaw = RndF(-PI, PI);
    if (IsHostile(m->type) || Rnd(2)) return;
    for (i = 0; i < MOB_MAX; i++)
    {
        const Mob* o = &s_mob[i];
        float dx = o->pos[0] - m->pos[0], dz = o->pos[2] - m->pos[2];
        float d2 = dx * dx + dz * dz;
        if (!o->active || o == m || o->type != m->type) continue;
        if (d2 < 25.0f || d2 > 900.0f) continue;
        m->want_yaw = YawOf(dx, dz) + RndF(-0.4f, 0.4f);
        return;
    }
}

static void StartAttack(Mob* m, const MobDef* d)
{
    m->attack = 0.0f;
    m->landed = 0;
    m->cool = (float)d->h.attack_ms * 0.001f;
}

static void Hunt(Mob* m, const MobDef* d, const MobPlayer* p, float dist, float dy)
{
    unsigned ai = d->h.ai;
    float    to = YawOf(p->x - m->pos[0], p->z - m->pos[2]);

    if (m->stuck > 0.0f) return;            /* walking around something    */
    m->want_yaw = to;
    m->walk = 1.0f;

    if (ai & MOB_AI_SHOOT)
    {
        m->walk = dist > d->h.reach * 0.8f ? 1.0f : 0.0f;
        if ((ai & MOB_AI_KEEPAWAY) && dist < d->h.reach * 0.4f && m->cool > 0.3f)
        {
            m->want_yaw = to + PI;
            m->walk = 1.0f;
            return;
        }
        if (dist < d->h.reach && m->cool <= 0.0f &&
            fabsf(WrapAngle(to - m->yaw)) < 0.5f)
        {
            StartAttack(m, d);
            m->walk = 0.0f;
        }
        return;
    }
    if (dist < d->h.half_width + 0.7f) m->walk = 0.0f;
    if (m->cool > 0.0f) return;
    if (dist < d->h.reach && fabsf(dy) < 1.6f && CanStrike(m, d, p))
    {
        StartAttack(m, d);
        return;
    }
    if ((ai & MOB_AI_LEAP) && m->ground && dist > 2.0f && dist < 5.0f &&
        fabsf(WrapAngle(to - m->yaw)) < 0.4f)
    {
        StartAttack(m, d);
        m->vel[0] = sinf(to) * 7.0f;
        m->vel[1] = 6.0f;
        m->vel[2] = -cosf(to) * 7.0f;
        m->ground = 0;
    }
}

/* =========================================================================
   Noise
========================================================================= */

static float Dist3(const float* a, float x, float y, float z)
{
    float dx = a[0] - x, dy = a[1] - y, dz = a[2] - z;
    return sqrtf(dx * dx + dy * dy + dz * dz);
}

static int Alert(float x, float y, float z, float radius)
{
    int i, heard = -1;
    if (Weather_Kind() == WEATHER_STORM) radius *= 1.0f - 0.6f * Weather_Strength();
    for (i = 0; i < MOB_MAX; i++)
    {
        Mob* m = &s_mob[i];
        if (!m->active || m->type != MOB_KNOCKER || m->dead > 0.0f) continue;
        if (Dist3(m->pos, x, y, z) > radius) continue;
        if (m->hear <= 0.0f && m->voice > 1.0f)
        {
            Sound_PlayAt(SND_KNOCKER_ALERT, 1, m->pos[0], m->pos[1], m->pos[2], 1.0f);
            m->voice = RndF(5.0f, 9.0f);
        }
        m->hear = HEAR_SECONDS;
        m->heard[0] = x; m->heard[1] = y; m->heard[2] = z;
        m->stuck = 0.0f;
        heard = i;
    }
    return heard;
}

void Mob_Noise(float x, float y, float z, float radius)
{
    s_quiet = 0.0f;
    Alert(x, y, z, radius);
}

static void StartKnocks(int i, float wait)
{
    s_knocks = 3;
    s_knock_from = i;
    s_knock_wait = wait;
}

int Mob_Strike(float x, float y, float z)
{
    int i, heard = Alert(x, y, z, HAMMER_RANGE);
    s_quiet = 0.0f;
    for (i = 0; i < MOB_MAX; i++)
    {
        Mob* m = &s_mob[i];
        if (!m->active || m->type != MOB_CHIMEBACK || m->roll > 0.0f ||
            Dist3(m->pos, x, y, z) > HAMMER_RANGE) continue;
        m->hear = HEAR_SECONDS;
        m->heard[0] = x; m->heard[1] = y; m->heard[2] = z;
    }
    if (heard >= 0) StartKnocks(heard, 1.5f);
    return heard >= 0;
}

/* The knocks are always real: they come from a knocker that is there.
   Sometimes one answers when the player stops working.                     */
static void UpdateKnocks(float dt, const MobPlayer* p)
{
    float was = s_quiet;
    int   i;

    s_quiet += dt;
    if (was < 2.5f && s_quiet >= 2.5f && !s_knocks && Rnd(100) < 30)
        for (i = 0; i < MOB_MAX; i++)
        {
            const Mob* m = &s_mob[i];
            float d;
            if (!m->active || m->type != MOB_KNOCKER || m->dead > 0.0f) continue;
            d = Dist3(m->pos, p->x, p->y, p->z);
            if (d < 6.0f || d > 22.0f) continue;
            StartKnocks(i, 0.1f);
            break;
        }
    if (!s_knocks) return;
    s_knock_wait -= dt;
    if (s_knock_wait > 0.0f) return;
    if (!s_mob[s_knock_from].active || s_mob[s_knock_from].type != MOB_KNOCKER ||
        s_mob[s_knock_from].dead > 0.0f) { s_knocks = 0; return; }
    Sound_PlayAt(SND_KNOCK, 1, s_mob[s_knock_from].pos[0], s_mob[s_knock_from].pos[1],
        s_mob[s_knock_from].pos[2], 1.0f);
    s_knocks--;
    s_knock_wait = s_knocks == 2 ? RndF(0.3f, 0.45f) : RndF(0.65f, 0.95f);
}

/* =========================================================================
   Cave dwellers
========================================================================= */

/* Light from torches, lanterns, and the sky, as it bothers a knocker       */
static int Glare(float x, float y, float z, float daylight)
{
    return Brightness(Cell(x), Cell(y + 0.5f), Cell(z), daylight, NULL);
}

/* Returns 1 while it is after something */
static int ThinkKnocker(Mob* m, const MobDef* d, const MobPlayer* p, float dist,
    float dy, float daylight)
{
    float tx, tz, td, here = (float)Glare(m->pos[0], m->pos[1], m->pos[2], daylight);
    float ax = m->pos[0] + sinf(m->yaw) * 1.6f, az = m->pos[2] - cosf(m->yaw) * 1.6f;

    m->hear -= THINK_SECONDS;
    if (p->prey && dist < FEEL_RANGE && fabsf(dy) < 2.0f)
    {
        m->heard[0] = p->x; m->heard[1] = p->y; m->heard[2] = p->z;
        if (m->hear < 3.0f) m->hear = 3.0f;
    }
    m->angry = m->hear > 0.0f;

    /* Strong light hurts.  Turn back from it, even in the middle of a hunt */
    if (here >= (float)KNOCKER_LIGHT || Glare(ax, m->pos[1], az, daylight) >= KNOCKER_LIGHT)
    {
        if (p->prey && dist < d->h.reach && fabsf(dy) < 1.6f && here < (float)KNOCKER_LIGHT &&
            m->cool <= 0.0f && CanStrike(m, d, p)) { StartAttack(m, d); return 1; }
        if (m->stuck <= 0.0f)
        {
            m->want_yaw = m->yaw + PI + RndF(-0.8f, 0.8f);
            m->stuck = m->plan = 1.2f;
        }
        m->walk = 1.0f;
        return 0;
    }
    if (m->hear <= 0.0f)
    {
        if (m->stuck <= 0.0f) Wander(m);
        return 0;
    }
    if (p->prey && dist < d->h.reach && fabsf(dy) < 1.6f && CanStrike(m, d, p))
    {
        m->want_yaw = YawOf(p->x - m->pos[0], p->z - m->pos[2]);
        m->walk = 0.0f;
        if (m->cool <= 0.0f) StartAttack(m, d);
        return 1;
    }
    if (m->stuck > 0.0f) return 1;
    tx = m->heard[0] - m->pos[0];
    tz = m->heard[2] - m->pos[2];
    td = sqrtf(tx * tx + tz * tz);
    if (td < 1.3f)
    {
        /* Nothing here.  Stand still and listen                            */
        m->hear = 0.0f;
        m->walk = 0.0f;
        m->plan = RndF(2.5f, 5.0f);
        return 0;
    }
    m->want_yaw = YawOf(tx, tz);
    m->walk = 1.0f;
    return 1;
}

static void ThinkChimeback(Mob* m)
{
    int   i;
    float dx, dz;

    m->roll -= THINK_SECONDS;
    m->hear -= THINK_SECONDS;
    for (i = 0; i < MOB_MAX && m->roll < 1.0f; i++)
    {
        const Mob* o = &s_mob[i];
        if (!o->active || !IsHostile(o->type) || o->asleep || o->dead > 0.0f ||
            Dist3(o->pos, m->pos[0], m->pos[1], m->pos[2]) > 4.0f) continue;
        if (m->roll <= 0.0f)
            Sound_PlayAt(SND_ROLL, 1, m->pos[0], m->pos[1], m->pos[2], 1.0f);
        m->roll = 2.0f;
    }
    if (m->roll > 0.0f) { m->walk = 0.0f; return; }

    m->shed -= THINK_SECONDS;
    if (m->shed <= 0.0f)
    {
        m->shed = RndF(240.0f, 480.0f);
        if (g_game_mode == MODE_SURVIVAL)
            Drop_Add(ITEM_LUMINITE, 1, m->pos[0], m->pos[1] + 0.5f, m->pos[2]);
        Speak(m, 0, 1.3f);
    }
    if (m->hear > 0.0f)
    {
        dx = m->heard[0] - m->pos[0];
        dz = m->heard[2] - m->pos[2];
        if (dx * dx + dz * dz > 4.0f)
        {
            if (m->stuck <= 0.0f) m->want_yaw = YawOf(dx, dz);
            m->walk = 1.4f;
            return;
        }
        /* It found the place, and is pleased                               */
        m->hear = 0.0f;
        m->shed -= 60.0f;
        m->walk = 0.0f;
        m->plan = 3.0f;
        Speak(m, 0, 1.1f);
    }
    if (m->stuck <= 0.0f) Wander(m);
}

/* =========================================================================
   Herds.  Each animal looks around about twice a second, at a few places
   only, so eight of them cost next to nothing.
========================================================================= */

static int Roofed(int x, int y, int z) { return Chunks_HighestBlock(x, z) > y + 1; }

/* Look for a dry place, or for water to graze by, at a few random spots     */
static void FindGoal(Mob* m, int shelter)
{
    int i, x, y, z, top;
    for (i = 0; i < 10; i++)
    {
        x = Cell(m->pos[0]) + Rnd(33) - 16;
        z = Cell(m->pos[2]) + Rnd(33) - 16;
        if (!Chunks_IsLoaded(x, z)) continue;
        if (shelter)
        {
            /* A floor at about this height, with something above it        */
            y = Cell(m->pos[1] + 0.5f);
            if (Solid(x, y, z)) y++;
            if (Solid(x, y, z) || Solid(x, y + 1, z) || !Solid(x, y - 1, z) ||
                !Roofed(x, y, z)) continue;
        }
        else
        {
            top = Chunks_HighestBlock(x, z);
            if (!is_water(Chunks_GetBlock(x, top + 1, z))) continue;
        }
        m->heard[0] = (float)x; m->heard[2] = (float)z;
        m->hear = GOAL_SECONDS;
        m->going = 1;
        return;
    }
}

/* Returns 1 if the animal has decided what to do */
static int ThinkHerd(Mob* m, const MobDef* d, const MobPlayer* p, float dist,
    float dy, float daylight)
{
    int   i, storm = Weather_Strength() > 0.5f;
    int   x = Cell(m->pos[0]), y = Cell(m->pos[1] + 0.5f), z = Cell(m->pos[2]);
    float dx, dz, d2;

    m->hear -= THINK_SECONDS;
    if (m->hear <= 0.0f) m->going = 0;

    if (m->type == MOB_MOSSBACK)
    {
        m->shed -= THINK_SECONDS;
        if (m->shed <= 0.0f)
        {
            m->shed = 6.0f;
            Grow_Around(m->pos[0], m->pos[1], m->pos[2]);
        }
        m->roll -= THINK_SECONDS;
        m->angry = m->roll > 0.0f && p->prey;
        if (m->angry) { Hunt(m, d, p, dist, dy); return 1; }
    }

    /* Run from enemies */
    if (Rnd(5) == 0)
        for (i = 0; i < MOB_MAX; i++)
        {
            const Mob* o = &s_mob[i];
            if (!o->active || !IsHostile(o->type) || o->asleep || o->dead > 0.0f) continue;
            dx = m->pos[0] - o->pos[0]; dz = m->pos[2] - o->pos[2];
            if (dx * dx + dz * dz > 36.0f || fabsf(m->pos[1] - o->pos[1]) > 4.0f) continue;
            m->want_yaw = YawOf(dx, dz) + RndF(-0.4f, 0.4f);
            m->walk = 1.8f;
            m->plan = 1.5f;
            m->going = 0;
            return 1;
        }
    if (m->walk > 1.5f && m->plan > 0.0f) return 1;
    if (m->own && ThinkOwn(m, p, dist)) return 1;

    if (p->lure && dist < LURE_RANGE && fabsf(dy) < 3.0f)
    {
        if (m->stuck <= 0.0f) m->want_yaw = YawOf(p->x - m->pos[0], p->z - m->pos[2]);
        m->walk = dist > 2.2f + d->h.half_width ? 1.0f : 0.0f;
        m->plan = 1.0f;
        return 1;
    }

    /* Wait out a storm under a tree or a roof */
    if (storm && Roofed(x, y, z))
    {
        m->walk = 0.0f;
        m->going = 0;
        return 1;
    }
    if (!m->going && m->plan <= 0.0f)
    {
        if (storm) FindGoal(m, 1);
        else if (m->type == MOB_MOSSBACK && Rnd(3)) FindGoal(m, 0);
    }
    if (m->going)
    {
        dx = m->heard[0] - m->pos[0]; dz = m->heard[2] - m->pos[2];
        d2 = dx * dx + dz * dz;
        if (d2 < (storm ? 0.3f : 9.0f)) { m->going = 0; m->walk = 0.0f; m->plan = 4.0f; return 1; }
        if (m->stuck <= 0.0f) m->want_yaw = YawOf(dx, dz);
        m->walk = storm ? 1.3f : 0.7f;
        return 1;
    }

    /* At night they stand together and rest */
    if (daylight < 0.25f && m->plan <= 0.0f)
    {
        float best = 1600.0f;
        m->walk = 0.0f;
        m->plan = RndF(4.0f, 9.0f);
        for (i = 0; i < MOB_MAX; i++)
        {
            const Mob* o = &s_mob[i];
            if (!o->active || o == m || !IsHerd(o->type)) continue;
            dx = o->pos[0] - m->pos[0]; dz = o->pos[2] - m->pos[2];
            d2 = dx * dx + dz * dz;
            if (d2 >= best) continue;
            best = d2;
            m->want_yaw = YawOf(dx, dz);
        }
        if (best > 9.0f && best < 1600.0f) { m->walk = 0.7f; m->plan = 3.0f; }
        return 1;
    }
    return daylight < 0.25f;
}

static void Think(Mob* m, const MobDef* d, const MobPlayer* p, float daylight)
{
    float dx = p->x - m->pos[0], dy = p->y - m->pos[1], dz = p->z - m->pos[2];
    float dist = sqrtf(dx * dx + dz * dz);
    int   sky, hunting = 0, fall;

    if (d->h.flags & MOB_SUN_DIES)
    {
        Brightness(Cell(m->pos[0]), Cell(m->pos[1] + 0.5f), Cell(m->pos[2]),
            daylight, &sky);
        if (daylight > 0.6f && sky >= 14)
        {
            m->sun += THINK_SECONDS;
            if (m->sun >= SUN_SECONDS) { m->sun = 0.0f; Hurt(m, SUN_DAMAGE); }
            if (m->dead > 0.0f) return;
        }
    }

    if (m->type == MOB_SENTINEL) hunting = ThinkSentinel(m, d, p, dist, dy);
    else if (m->type == MOB_KNOCKER) hunting = ThinkKnocker(m, d, p, dist, dy, daylight);
    else if (m->type == MOB_CHIMEBACK) ThinkChimeback(m);
    else if (m->flee > 0.0f)
    {
        if (m->plan <= 0.0f)
        {
            m->want_yaw = YawOf(-dx, -dz) + RndF(-0.7f, 0.7f);
            m->plan = 0.8f;
        }
        m->walk = 2.0f;
    }
    else if (IsHerd(m->type))
    {
        if (!ThinkHerd(m, d, p, dist, dy, daylight) && m->stuck <= 0.0f) Wander(m);
        hunting = m->angry;
    }
    else
    {
        if ((d->h.ai & MOB_AI_CHASE || d->h.ai & MOB_AI_SHOOT) && p->prey &&
            dist < (m->angry ? d->h.sight * 1.5f : d->h.sight))
        {
            float a[3], b[3];
            a[0] = m->pos[0]; a[1] = m->pos[1] + d->h.height * 0.85f; a[2] = m->pos[2];
            b[0] = p->x; b[1] = p->y + p->eye; b[2] = p->z;
            if (ClearView(a, b))
            {
                if (!m->angry) { Speak(m, 0, 0.9f); m->voice = RndF(4.0f, 9.0f); }
                m->angry = 1;
                hunting = 1;
            }
            /* Keep following for a while after losing sight               */
            else if (m->angry) { hunting = Rnd(100) != 0; m->angry = hunting; }
        }
        else m->angry = 0;
        if (hunting) Hunt(m, d, p, dist, dy);
        else if (m->stuck <= 0.0f) Wander(m);
    }

    /* Do not walk off cliffs.  A hunter accepts a three block drop.        */
    if (m->walk > 0.0f && m->ground)
    {
        fall = DropAhead(m, d->h.half_width);
        if (fall > (hunting ? 3 : 2))
        {
            if (hunting) m->walk = 0.0f;
            else { m->want_yaw = m->yaw + PI + RndF(-0.8f, 0.8f); m->plan = 1.5f; }
        }
    }

    /* Blocked by something too high to jump: try another way              */
    if (m->blocked && m->ground && m->walk > 0.0f && m->stuck <= 0.0f)
    {
        m->want_yaw = m->yaw + (Rnd(2) ? 1.0f : -1.0f) * RndF(1.0f, 2.0f);
        m->stuck = RndF(0.5f, 1.2f);
        m->plan = m->stuck;
    }
}

/* =========================================================================
   Update
========================================================================= */

static void SetClip(Mob* m, int clip)
{
    if (m->clip == clip) return;
    m->clip = clip;
    m->clip_ms = 0.0f;
}

/* 1 if jumping one block up would clear what blocks the way */
static int CanStepUp(const Mob* m, const MobDef* d, float dx, float dz)
{
    float p[3], reach = d->h.half_width + 0.15f;
    int   w, y = Cell(m->pos[1] + 0.01f);

    /* Fences and gates are too high to jump */
    w = Chunks_GetBlock(Cell(m->pos[0] + (dx > 0.0f ? reach : dx < 0.0f ? -reach : 0.0f)),
        y, Cell(m->pos[2]));
    if (w == FENCE || is_gate(w)) return 0;
    w = Chunks_GetBlock(Cell(m->pos[0]), y,
        Cell(m->pos[2] + (dz > 0.0f ? reach : dz < 0.0f ? -reach : 0.0f)));
    if (w == FENCE || is_gate(w)) return 0;
    p[0] = m->pos[0]; p[1] = m->pos[1] + 1.05f; p[2] = m->pos[2];
    if (BoxHits(p, d->h.half_width, d->h.height)) return 0;
    p[0] += dx > 0.0f ? 0.3f : dx < 0.0f ? -0.3f : 0.0f;
    p[2] += dz > 0.0f ? 0.3f : dz < 0.0f ? -0.3f : 0.0f;
    return !BoxHits(p, d->h.half_width, d->h.height);
}

static void MoveMob(Mob* m, const MobDef* d, float dt)
{
    float speed = d->h.speed * m->walk, turn, want[2], k, delta[3];
    int   hits, n, i, swim = WaterAt(m->pos, 0.45f);

    if (swim) speed *= 0.6f;

    if (m->dead > 0.0f || m->hurt > 0.0f) speed = 0.0f;

    turn = WrapAngle(m->want_yaw - m->yaw);
    k = TURN_SPEED * dt;
    if (m->dead <= 0.0f)
        m->yaw = WrapAngle(m->yaw + (turn > k ? k : turn < -k ? -k : turn));
    /* Turn first, then walk                                               */
    if (fabsf(turn) > 1.2f) speed *= 0.3f;

    want[0] = sinf(m->yaw) * speed;
    want[1] = -cosf(m->yaw) * speed;
    k = dt * (m->ground || swim ? 10.0f : 1.5f);
    if (k > 1.0f) k = 1.0f;
    if (m->hurt <= 0.0f || m->ground)
    {
        m->vel[0] += (want[0] - m->vel[0]) * k;
        m->vel[2] += (want[1] - m->vel[2]) * k;
    }

    n = (int)(dt / 0.025f) + 1;
    m->blocked = 0;
    for (i = 0; i < n; i++)
    {
        float t = dt / (float)n;
        if (swim)
        {
            /* Float to the surface */
            m->vel[1] += 18.0f * t;
            if (m->vel[1] > 1.8f) m->vel[1] = 1.8f;
        }
        else m->vel[1] -= GRAVITY * t;
        if (m->vel[1] < -FALL_MAX) m->vel[1] = -FALL_MAX;
        if ((d->h.flags & MOB_SLOW_FALL) && m->vel[1] < -2.5f) m->vel[1] = -2.5f;
        delta[0] = m->vel[0] * t;
        delta[1] = m->vel[1] * t;
        delta[2] = m->vel[2] * t;
        hits = Mob_MoveBox(m->pos, delta, d->h.half_width, d->h.height);
        m->ground = (hits & MOVE_FLOOR) != 0;
        if (hits & (MOVE_FLOOR | MOVE_CEILING)) m->vel[1] = 0.0f;
        if ((hits & MOVE_WALL) && (m->ground || swim) && speed > 0.0f)
        {
            if (CanStepUp(m, d, delta[0], delta[2]))
            {
                m->vel[1] = JUMP_SPEED;
                m->ground = 0;
            }
            else m->blocked = 1;
        }
    }
}

/* Keep mobs from standing inside each other */
static void Separate(float dt)
{
    int i, j;
    for (i = 0; i < MOB_MAX; i++)
    {
        Mob* a = &s_mob[i];
        if (!a->active || a->dead > 0.0f || a->asleep) continue;
        for (j = i + 1; j < MOB_MAX; j++)
        {
            Mob*  b = &s_mob[j];
            float dx, dz, d2, push;
            if (!b->active || b->dead > 0.0f || b->asleep) continue;
            dx = b->pos[0] - a->pos[0];
            dz = b->pos[2] - a->pos[2];
            d2 = dx * dx + dz * dz;
            if (d2 > 0.8f || fabsf(b->pos[1] - a->pos[1]) > 1.5f) continue;
            if (d2 < 0.0001f) { dx = 0.01f; d2 = 0.0001f; }
            push = 8.0f * dt / sqrtf(d2);
            a->vel[0] -= dx * push; a->vel[2] -= dz * push;
            b->vel[0] += dx * push; b->vel[2] += dz * push;
        }
    }
}

static void Die(Mob* m, const MobDef* d)
{
    int i;
    if (m->type == MOB_SENTINEL && g_game_mode == MODE_SURVIVAL) DropRelic(m);
    if (g_game_mode == MODE_SURVIVAL && m->young <= 0.0f)
        for (i = 0; i < d->h.drop_count; i++)
        {
            const MobDrop* r = &d->h.drop[i];
            int n = r->min + Rnd(r->max - r->min + 1);
            if (r->id == ITEM_WOOL && m->wool > 0.0f) continue;     /* shorn */
            if (Rnd(100) >= r->chance) n = 0;
            if (n) Drop_Add(r->id, n, m->pos[0], m->pos[1] + 0.3f, m->pos[2]);
        }
    m->active = 0;
}

static void UpdateOne(Mob* m, float dt, const MobPlayer* p, float daylight, MobBlow* blow)
{
    const MobDef* d = Mobdef_Get(m->type);
    float dist, ms, dx, dz;

    dx = p->x - m->pos[0];
    dz = p->z - m->pos[2];
    dist = sqrtf(dx * dx + dz * dz);
    if (IsHostile(m->type))
    {
        if (g_mobs != MOBS_ALL || !p->prey || dist > HOSTILE_LOSE ||
            fabsf(p->y - m->pos[1]) > LOSE_HEIGHT)
        {
            m->active = 0;
            return;
        }
    }
    else if (g_mobs == MOBS_OFF || dist > FRIENDLY_LOSE)
    {
        if (m->own) Park(m);
        m->active = 0;
        return;
    }
    /* Nobody is there to see it walk home */
    if (d && m->type == MOB_SENTINEL && !m->asleep && m->dead <= 0.0f && dist > ACTIVE_RANGE)
        Retire(m, d);
    if (!d || dist > ACTIVE_RANGE ||
        !Chunks_IsLoaded(Cell(m->pos[0]), Cell(m->pos[2])))
        return;

    m->plan -= dt;
    m->flee -= dt;
    m->hurt -= dt;
    m->cool -= dt;
    m->stuck -= dt;
    m->voice -= dt;
    m->young -= dt;
    m->wool -= dt;
    m->mate -= dt;
    m->rest -= dt;
    if (m->voice <= 0.0f && m->dead <= 0.0f && !m->asleep)
    {
        m->voice = IsHostile(m->type) ? RndF(5.0f, 12.0f) : RndF(8.0f, 24.0f);
        Speak(m, 0, 1.0f);
    }
    if (m->dead > 0.0f)
    {
        m->dead += dt;
        if (m->dead >= BODY_SECONDS) { Die(m, d); return; }
    }
    else
    {
        m->think -= dt;
        if (m->think <= 0.0f)
        {
            m->think += THINK_SECONDS;
            if (m->think < 0.0f) m->think = 0.0f;
            /* Enemies far away leave after a while                        */
            if (IsHostile(m->type) && m->type != MOB_SENTINEL && dist > 30.0f && Rnd(400) == 0)
            {
                m->active = 0;
                return;
            }
            Think(m, d, p, daylight);
        }
    }
    /* Stay out of the player */
    if (m->asleep) { m->clip = MOB_IDLE; m->clip_ms = 0.0f; return; }
    if (m->dead <= 0.0f && dist < d->h.half_width + 0.4f && dist > 0.01f &&
        fabsf(p->y - m->pos[1]) < 1.5f)
    {
        m->vel[0] -= dx / dist * 30.0f * dt;
        m->vel[2] -= dz / dist * 30.0f * dt;
    }
    MoveMob(m, d, dt);
    if (m->pos[1] < -4.0f) { m->active = 0; return; }

    if (m->attack >= 0.0f)
    {
        float len = (float)d->clip[MOB_ATTACK].ms * 0.001f;
        m->attack += dt;
        if (!m->landed && m->attack >= len * HIT_POINT)
        {
            m->landed = 1;
            if (d->h.ai & MOB_AI_SHOOT)
            {
                Shoot(m, d, p);
                Sound_PlayAt(SND_SPIT, 1, m->pos[0], m->pos[1], m->pos[2], 1.0f);
            }
            else if (p->prey && dist < d->h.reach + 0.4f &&
                fabsf(p->y - m->pos[1]) < 1.6f && CanStrike(m, d, p))
                Blow(blow, d->h.damage, dx, dz);
        }
        if (m->attack >= len) m->attack = -1.0f;
    }

    /* Animation */
    ms = dt * 1000.0f;
    if (m->dead > 0.0f) SetClip(m, MOB_DIE);
    else if (m->attack >= 0.0f) SetClip(m, MOB_ATTACK);
    else if (m->type == MOB_CHIMEBACK && m->roll > 0.0f) SetClip(m, MOB_ATTACK);
    else if (m->hurt > 0.0f) SetClip(m, MOB_HURT);
    else if ((d->h.flags & MOB_SLOW_FALL) && !m->ground && m->vel[1] < -1.0f)
        SetClip(m, MOB_ATTACK);             /* flap                        */
    else
    {
        float v = sqrtf(m->vel[0] * m->vel[0] + m->vel[2] * m->vel[2]);
        if (v > 0.25f)
        {
            SetClip(m, MOB_WALK);
            ms *= v / d->h.speed;           /* feet match the ground speed */
        }
        else SetClip(m, MOB_IDLE);
    }
    m->clip_ms += ms;
    if (d->clip[m->clip].loop)
        while (m->clip_ms >= (float)d->clip[m->clip].ms)
            m->clip_ms -= (float)d->clip[m->clip].ms;
}

void Mob_Update(float dt, const MobPlayer* p, float daylight, MobBlow* blow)
{
    LARGE_INTEGER t0, t1, f;
    int i;

    QueryPerformanceCounter(&t0);
    memset(blow, 0, sizeof(*blow));
    memset(s_live, 0, sizeof(s_live));
    for (i = 0; i < MOB_MAX; i++)
        if (s_mob[i].active) s_live[s_mob[i].type]++;
    for (i = 0; i < SHOT_MAX; i++)
        if (s_shot[i].active && s_shot[i].type != ARROW) s_live[s_shot[i].type]++;
    Mobdef_Update(s_live);

    UpdateHerd(dt, p);
    UpdateStatues(dt, p);
    Spawning(dt, p, daylight);
    Separate(dt);
    for (i = 0; i < MOB_MAX; i++)
        if (s_mob[i].active) UpdateOne(&s_mob[i], dt, p, daylight, blow);
    UpdateShots(dt, p, blow);
    UpdateKnocks(dt, p);

    QueryPerformanceCounter(&t1);
    QueryPerformanceFrequency(&f);
    s_ms = (float)(t1.QuadPart - t0.QuadPart) * 1000.0f / (float)f.QuadPart;
}

/* =========================================================================
   Queries
========================================================================= */

int Mob_Cast(const float* o, const float* d, float reach, float* t)
{
    int   i, k, best = -1;
    float best_t = reach;

    for (i = 0; i < MOB_MAX; i++)
    {
        const Mob*    m = &s_mob[i];
        const MobDef* def;
        float lo[3], hi[3], t0 = 0.0f, t1 = best_t;
        /* A little larger than the mob, to make aiming forgiving          */
        float pad = 0.12f;

        if (!m->active || m->dead > 0.0f) continue;
        if (fabsf(m->pos[0] - o[0]) > reach + 1.0f ||
            fabsf(m->pos[2] - o[2]) > reach + 1.0f) continue;
        def = Mobdef_Get(m->type);
        if (!def) continue;
        for (k = 0; k < 3; k++)
        {
            float h = (k == 1) ? 0.0f : def->h.half_width;
            lo[k] = m->pos[k] - h - pad;
            hi[k] = m->pos[k] + (k == 1 ? def->h.height : h) + pad;
        }
        for (k = 0; k < 3; k++)
        {
            float a, b, c;
            if (fabsf(d[k]) < 1.0e-6f)
            {
                if (o[k] < lo[k] || o[k] > hi[k]) break;
                continue;
            }
            a = (lo[k] - o[k]) / d[k];
            b = (hi[k] - o[k]) / d[k];
            if (a > b) { c = a; a = b; b = c; }
            if (a > t0) t0 = a;
            if (b < t1) t1 = b;
            if (t0 > t1) break;
        }
        if (k < 3) continue;
        best = i;
        best_t = t0;
    }
    *t = best_t;
    return best;
}

int Mob_Dot(int i, float* pos)
{
    const Mob* m = &s_mob[i];
    if (!m->active || m->dead > 0.0f) return 0;
    memcpy(pos, m->pos, sizeof(m->pos));
    return m->own ? 1 : IsHostile(m->type) && !m->asleep ? 2 : 3;
}

/* New land may stand higher than the old, or an animal may have dug in      */
static void Surface(float* pos)
{
    int x = Cell(pos[0]), y = Cell(pos[1] + 0.5f), z = Cell(pos[2]), top;
    if (!Chunks_IsLoaded(x, z) || (!Solid(x, y, z) && !Solid(x, y + 1, z))) return;
    top = Chunks_HighestBlock(x, z);
    if (top >= y) pos[1] = (float)top + 0.5f;
}

void Mob_Lift(float dy)
{
    int i;
    for (i = 0; i < MOB_MAX; i++)
    {
        Mob* m = &s_mob[i];
        if (!m->active) continue;
        m->pos[1] += dy;
        Surface(m->pos);
    }
    for (i = 0; i < OWN_MAX; i++) s_herd[i].y += dy;
}

int Mob_InCell(int x, int y, int z)
{
    int i;
    for (i = 0; i < MOB_MAX; i++)
    {
        const Mob*    m = &s_mob[i];
        const MobDef* d;
        if (!m->active || m->dead > 0.0f) continue;
        if (fabsf(m->pos[0] - (float)x) > 2.0f || fabsf(m->pos[2] - (float)z) > 2.0f)
            continue;
        d = Mobdef_Get(m->type);
        if (d && fabsf(m->pos[0] - (float)x) < 0.5f + d->h.half_width &&
            fabsf(m->pos[2] - (float)z) < 0.5f + d->h.half_width &&
            m->pos[1] < (float)y + 0.5f &&
            m->pos[1] + d->h.height > (float)y - 0.5f) return 1;
    }
    return 0;
}

/* =========================================================================
   Drawing
========================================================================= */

/* Column-major matrices, as in matrix.h */
static void Mul34(float* out, const float* a, const float* b)
{
    int c, r;
    for (c = 0; c < 4; c++)
        for (r = 0; r < 3; r++)
            out[c * 4 + r] = a[r] * b[c * 4] + a[4 + r] * b[c * 4 + 1] +
                a[8 + r] * b[c * 4 + 2] + (c == 3 ? a[12 + r] : 0.0f);
    out[3] = out[7] = out[11] = 0.0f;
    out[15] = 1.0f;
}

/* Ry * Rx * Rz, then the translation */
static void EulerMatrix(float* m, float x, float y, float z,
    float tx, float ty, float tz)
{
    float sx = sinf(x), cx = cosf(x), sy = sinf(y), cy = cosf(y);
    float sz = sinf(z), cz = cosf(z);
    m[0] = cy * cz + sy * sx * sz;  m[4] = sy * sx * cz - cy * sz;  m[8] = sy * cx;
    m[1] = cx * sz;                 m[5] = cx * cz;                 m[9] = -sx;
    m[2] = cy * sx * sz - sy * cz;  m[6] = sy * sz + cy * sx * cz;  m[10] = cy * cx;
    m[3] = m[7] = m[11] = 0.0f;
    m[12] = tx; m[13] = ty; m[14] = tz; m[15] = 1.0f;
}

/* Blend the keys of one part.  v is rotation (radians), then position.     */
static void Sample(const MobDef* d, int clip, int part, float ms, float* v)
{
    const unsigned short* t = d->track[clip][part];
    const MobKey* k = d->key + t[0];
    const MobKey* a;
    const MobKey* b;
    float f;
    int   i, n = t[1];

    for (i = 0; i < 6; i++) v[i] = 0.0f;
    if (!n) return;
    for (i = 0; i + 1 < n && (float)k[i + 1].ms <= ms; i++) {}
    a = b = k + i;
    f = 0.0f;
    if (i + 1 < n && ms > (float)a->ms)
    {
        b = a + 1;
        f = (ms - (float)a->ms) / (float)(b->ms - a->ms);
    }
    for (i = 0; i < 3; i++)
    {
        v[i] = ((float)a->rot[i] + (float)(b->rot[i] - a->rot[i]) * f) *
            (PI / 1800.0f);
        v[i + 3] = ((float)a->pos[i] + (float)(b->pos[i] - a->pos[i]) * f) *
            (1.0f / 256.0f);
    }
}

static int SetSpecies(int type)
{
    const MobDef* d = Mobdef_Get(type);
    if (!d) return 0;
    g_pd3dDevice->SetTexture(0, d->tex);
#if MOB_P8
    g_pd3dDevice->SetPalette(0, d->pal);
#endif
    g_pd3dDevice->SetStreamSource(0, d->vb, sizeof(MobVertex));
    return 1;
}

static void DrawPart(const MobPart* p, const float* world)
{
    D3DMATRIX m;
    if (!p->vert_count) return;
    memcpy(&m, world, sizeof(m));
    g_pd3dDevice->SetTransform(D3DTS_WORLD, &m);
    g_pd3dDevice->DrawPrimitive(D3DPT_QUADLIST, p->first_vert, p->vert_count / 4);
}

static void DrawMob(const Mob* m, const MobDef* d, float daylight)
{
    float mat[MOB_MAX_PARTS][16], root[16], local[16], v[6];
    DWORD c = Chunks_LightColor(Cell(m->pos[0]), Cell(m->pos[1] + 0.5f),
        Cell(m->pos[2]), daylight);
    int   i;

    /* Red while hurt */
    if (m->hurt > 0.0f || m->dead > 0.0f)
    {
        DWORD r = ((c >> 16) & 0xFF) + 60;
        c = 0xFF000000 | ((r > 255 ? 255 : r) << 16) | ((c >> 1) & 0x007F7F);
    }
    g_pd3dDevice->SetRenderState(D3DRS_TEXTUREFACTOR, c);

    EulerMatrix(root, 0.0f, -m->yaw, 0.0f, m->pos[0], m->pos[1], m->pos[2]);
    if (m->young > 0.0f || (m->type == MOB_SHEEP && m->wool > 0.0f))
    {
        /* The young are small, and shorn sheep are thin                    */
        float s = m->young > 0.0f ? 1.0f - (1.0f - YOUNG_SIZE) * (0.4f + 0.6f * m->young / GROW_SECONDS) : 1.0f;
        float w = m->young > 0.0f ? s : 0.80f;
        for (i = 0; i < 3; i++) { root[i] *= w; root[4 + i] *= s; root[8 + i] *= s; }
    }
    for (i = 0; i < d->h.part_count; i++)
    {
        const MobPart* p = &d->part[i];
        if (p->flags & MOB_PART_SHOT) continue;
        Sample(d, m->clip, i, m->clip_ms, v);
        EulerMatrix(local, v[0], v[1], v[2], p->pivot[0] + v[3],
            p->pivot[1] + v[4], p->pivot[2] + v[5]);
        Mul34(mat[i], p->parent < 0 ? root : mat[p->parent], local);
        DrawPart(p, mat[i]);
    }
}

void Mob_Draw(float daylight)
{
    D3DMATRIX id;
    int type, i, k, set;

    for (i = 0; i < SHOT_MAX; i++)
        if (s_shot[i].active && s_shot[i].type == ARROW)
            Drop_Arrow(s_shot[i].pos, s_shot[i].vel);

    /* texture * face shade * light */
    g_pd3dDevice->SetVertexShader(D3DFVF_XYZ | D3DFVF_DIFFUSE | D3DFVF_TEX1);
    g_pd3dDevice->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
    g_pd3dDevice->SetRenderState(D3DRS_CULLMODE, D3DCULL_CW);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_MAGFILTER, D3DTEXF_POINT);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);
    g_pd3dDevice->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_MODULATE);
    g_pd3dDevice->SetTextureStageState(1, D3DTSS_COLORARG1, D3DTA_CURRENT);
    g_pd3dDevice->SetTextureStageState(1, D3DTSS_COLORARG2, D3DTA_TFACTOR);
    g_pd3dDevice->SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
    g_pd3dDevice->SetTextureStageState(1, D3DTSS_ALPHAARG1, D3DTA_CURRENT);

    /* One species at a time, to change texture and buffer rarely          */
    for (type = 0; type < MOB_TYPES; type++)
    {
        set = 0;
        for (i = 0; i < MOB_MAX; i++)
        {
            const Mob*    m = &s_mob[i];
            const MobDef* d;
            if (!m->active || m->type != type) continue;
            if (!Chunks_SphereVisible(m->pos[0], m->pos[1] + 0.7f, m->pos[2],
                1.6f, DRAW_RANGE)) continue;
            d = Mobdef_Get(type);
            if (!d || (!set && !SetSpecies(type))) break;
            set = 1;
            DrawMob(m, d, daylight);
        }
        for (i = 0; i < SHOT_MAX; i++)
        {
            const Shot*   s = &s_shot[i];
            const MobDef* d;
            float w[16];
            if (!s->active || s->type != type) continue;
            d = Mobdef_Get(type);
            if (!d || (!set && !SetSpecies(type))) break;
            set = 1;
            /* Shots glow */
            g_pd3dDevice->SetRenderState(D3DRS_TEXTUREFACTOR, 0xFFFFFFFF);
            EulerMatrix(w, s->life * 7.0f, s->life * 5.0f, 0.0f,
                s->pos[0], s->pos[1], s->pos[2]);
            for (k = 0; k < d->h.part_count; k++)
                if (d->part[k].flags & MOB_PART_SHOT) DrawPart(&d->part[k], w);
        }
    }

    memset(&id, 0, sizeof(id));
    id._11 = id._22 = id._33 = id._44 = 1.0f;
    g_pd3dDevice->SetTransform(D3DTS_WORLD, &id);
    g_pd3dDevice->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
    g_pd3dDevice->SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
    g_pd3dDevice->SetTextureStageState(0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
    g_pd3dDevice->SetTexture(0, NULL);
}

/* =========================================================================
   Saving
========================================================================= */

#define MOBS_PATH     Slot_Path("mobs.dat")
#define MOBS_MAGIC    0x42425843        /* "CXBB"                          */
#define MOBS_VERSION  2
#define WILD_MAX      24            /* version 1 had no herd after the drops */

typedef struct { int type, hp; float x, y, z, yaw; } MobRecord;

typedef struct {
    int        magic, version, seed, mobs, drops;
    MobRecord  mob[WILD_MAX];
    DropRecord drop[DROP_MAX];
    HerdRecord herd[OWN_MAX];
} MobFile;
#define MOBS_SIZE_1  offsetof(MobFile, herd)

/* File scope: the main thread stack is only 64 KB */
static MobFile s_file;

void Mob_Save(int seed)
{
    int i, n = 0;
    memset(&s_file, 0, sizeof(s_file));
    s_file.magic = MOBS_MAGIC;
    s_file.version = MOBS_VERSION;
    s_file.seed = seed;
    for (i = 0; i < OWN_MAX; i++)
        if (s_herd[i].type) s_file.herd[n++] = s_herd[i];
    for (i = 0; i < MOB_MAX; i++)
    {
        const Mob* m = &s_mob[i];
        MobRecord* r = &s_file.mob[s_file.mobs];
        if (!m->active || m->dead > 0.0f || IsHostile(m->type)) continue;
        if (m->own)
        {
            if (n < OWN_MAX) ToRecord(m, &s_file.herd[n++]);
            continue;
        }
        if (s_file.mobs >= WILD_MAX) continue;
        r->type = m->type; r->hp = m->hp; r->yaw = m->yaw;
        r->x = m->pos[0]; r->y = m->pos[1]; r->z = m->pos[2];
        s_file.mobs++;
    }
    s_file.drops = Drop_Store(s_file.drop);
    Stream_SaveFile(MOBS_PATH, &s_file, (int)sizeof(s_file));
}

int Mob_Load(int seed)
{
    int i, n;

    Stream_DrainWrites();
    memset(&s_file, 0, sizeof(s_file));
    if (Slot_ReadFile(MOBS_PATH, &s_file, sizeof(s_file), &n) <= 0) return 0;
    if (n != (int)(s_file.version == 1 ? MOBS_SIZE_1 : sizeof(s_file)) || s_file.magic != MOBS_MAGIC ||
        s_file.version < 1 || s_file.version > MOBS_VERSION || s_file.seed != seed ||
        s_file.mobs < 0 || s_file.mobs > WILD_MAX ||
        s_file.drops < 0 || s_file.drops > DROP_MAX)
    {
        Slot_SetAside(MOBS_PATH);
        return 0;
    }
    for (i = 0; i < s_file.mobs; i++)
    {
        const MobRecord* r = &s_file.mob[i];
        Mob* m;
        if (r->type < 0 || r->type >= MOB_TYPES || IsHostile(r->type) || r->hp <= 0)
            continue;
        m = Add(r->type, r->hp, r->x, r->y, r->z);
        if (m) m->yaw = m->want_yaw = WrapAngle(r->yaw);
    }
    for (i = 0; i < OWN_MAX; i++)
    {
        const HerdRecord* r = &s_file.herd[i];
        if (r->type && r->type <= MOB_TYPES && IsHerd(r->type - 1) && r->hp) s_herd[i] = *r;
    }
    s_herd_wait = 0.0f;
    Drop_Restore(s_file.drop, s_file.drops);
    return 1;
}

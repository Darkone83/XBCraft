/*---------------------------------------------------------------------------
    XbCraft - mob.cpp
    Movement, behavior, combat, spawning, and saving.  See mob.h.

    Movement runs every frame.  Each mob decides what to do ten times a
    second, and the mobs take turns, so the cost per frame stays flat.
---------------------------------------------------------------------------*/

#include <xtl.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "config.h"
#include "mob.h"
#include "mobdef.h"
#include "drops.h"
#include "chunks.h"
#include "item.h"
#include "render.h"
#include "stream.h"
#include "util.h"
#include "game.h"
#include "sound.h"

#define MOB_MAX          24
#define FRIENDLY_CAP     8
#define HOSTILE_CAP      8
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
    int   clip;
    float clip_ms;
} Mob;

typedef struct {
    int   active, type, damage;
    float pos[3], vel[3], life;
} Shot;

static Mob   s_mob[MOB_MAX];
static Shot  s_shot[SHOT_MAX];
static int   s_live[MOB_TYPES];
static float s_try = 0.0f;
static float s_wait_friendly = 0.0f, s_wait_hostile = 0.0f;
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

static int IsHostile(int type) { return type >= MOB_GHOUL; }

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
    for (y = y0; y <= y1; y++)
        for (x = x0; x <= x1; x++)
            for (z = z0; z <= z1; z++)
                if (Solid(x, y, z)) return 1;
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
        float t = (float)i / (float)n;
        if (Solid(Cell(a[0] + d[0] * t), Cell(a[1] + d[1] * t),
            Cell(a[2] + d[2] * t))) return 0;
    }
    return 1;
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
    { SND_SPITTER1, 2,  SND_SPITTER_HURT, 1, 1.0f }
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
        return m;
    }
    return NULL;
}

void Mob_Clear(void)
{
    memset(s_mob, 0, sizeof(s_mob));
    memset(s_shot, 0, sizeof(s_shot));
    s_wait_friendly = s_wait_hostile = 0.0f;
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
        if (s_mob[i].active && !IsHostile(s_mob[i].type)) n[s_mob[i].type - MOB_PIG]++;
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
    for (i = 0; i < n && CountKind(0) < FRIENDLY_CAP; i++)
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

/* Enemies stand anywhere dark: the surface at night, and unlit mines at any
   time.                                                                   */
static int SpawnHostile(const MobPlayer* p, float daylight)
{
    int   x = Cell(p->x) + Rnd(73) - 36, z = Cell(p->z) + Rnd(73) - 36;
    int   y = Cell(p->y) + Rnd(25) - 12;
    int   roll = Rnd(100), i, w;
    /* Crawlers are wide, so more of their places are refused.  This gives
       about 45, 35, and 20 percent.                                       */
    int   type = roll < 31 ? MOB_GHOUL : roll < 86 ? MOB_CRAWLER : MOB_SPITTER;
    float pos[3], dy;
    const MobDef* d;

    if (y < 2) y = 2;
    if (!Chunks_IsLoaded(x, z)) return 0;
    /* Find a floor near the height that was picked                        */
    for (i = 0; i < 16 && Solid(x, y, z); i++) y++;
    for (i = 0; i < 24 && y > 1 && !Solid(x, y - 1, z); i++) y--;
    w = Chunks_GetBlock(x, y - 1, z);
    if (Solid(x, y, z) || !Solid(x, y - 1, z) || w == LEAVES || w == CLOUD) return 0;
    if (w == FENCE || is_gate(w) || is_water(Chunks_GetBlock(x, y, z))) return 0;

    pos[0] = (float)x; pos[1] = (float)y - 0.5f; pos[2] = (float)z;
    dy = pos[1] - p->y;
    if (Dist2(pos[0], pos[2], p) + dy * dy < 16.0f * 16.0f) return 0;
    d = Mobdef_Get(type);
    if (!d || Brightness(x, y, z, daylight, NULL) > d->h.light_max) return 0;
    if (BoxHits(pos, d->h.half_width, d->h.height)) return 0;
    return Add(type, d->h.health, pos[0], pos[1], pos[2]) != NULL;
}

void Mob_Populate(const MobPlayer* p)
{
    int i;
    if (g_mobs == MOBS_OFF) return;
    for (i = MOB_PIG; i <= MOB_CHICKEN; i++) Mobdef_LoadNow(i);
    for (i = 0; i < 400 && CountKind(0) < FRIENDLY_CAP; i++)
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
        CountKind(0) < FRIENDLY_CAP && daylight > 0.6f)
        if (SpawnFriendly(p, daylight, 0)) s_wait_friendly = 20.0f;

    if (g_mobs == MOBS_ALL && p->prey && s_wait_hostile <= 0.0f &&
        CountKind(1) < HOSTILE_CAP)
        if (SpawnHostile(p, daylight)) s_wait_hostile = 3.0f;
}

/* =========================================================================
   Combat
========================================================================= */

static void Hurt(Mob* m, int damage)
{
    if (m->dead > 0.0f || damage <= 0) return;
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
    if (len > 0.001f)
    {
        m->vel[0] = dir_x / len * 6.0f;
        m->vel[2] = dir_z / len * 6.0f;
    }
    if (m->ground) { m->vel[1] = 4.0f; m->ground = 0; }
    if (IsHostile(m->type)) m->angry = 1;
    else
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
        if (m->active && IsHostile(m->type) && fabsf(m->pos[0] - x) < range &&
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
            Mob_Hit(hit, s->damage, s->vel[0], s->vel[2]);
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
    else if (Solid(Cell(s->pos[0]), Cell(s->pos[1]), Cell(s->pos[2])))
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
    if (dist < d->h.reach && fabsf(dy) < 1.6f)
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

    if (m->flee > 0.0f)
    {
        if (m->plan <= 0.0f)
        {
            m->want_yaw = YawOf(-dx, -dz) + RndF(-0.7f, 0.7f);
            m->plan = 0.8f;
        }
        m->walk = 2.0f;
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
        if (!a->active || a->dead > 0.0f) continue;
        for (j = i + 1; j < MOB_MAX; j++)
        {
            Mob*  b = &s_mob[j];
            float dx, dz, d2, push;
            if (!b->active || b->dead > 0.0f) continue;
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
    if (g_game_mode == MODE_SURVIVAL)
        for (i = 0; i < d->h.drop_count; i++)
        {
            const MobDrop* r = &d->h.drop[i];
            int n = r->min + Rnd(r->max - r->min + 1);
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
        if (g_mobs != MOBS_ALL || !p->prey || dist > HOSTILE_LOSE)
        {
            m->active = 0;
            return;
        }
    }
    else if (g_mobs == MOBS_OFF || dist > FRIENDLY_LOSE)
    {
        m->active = 0;
        return;
    }
    if (!d || dist > ACTIVE_RANGE ||
        !Chunks_IsLoaded(Cell(m->pos[0]), Cell(m->pos[2])))
        return;

    m->plan -= dt;
    m->flee -= dt;
    m->hurt -= dt;
    m->cool -= dt;
    m->stuck -= dt;
    m->voice -= dt;
    if (m->voice <= 0.0f && m->dead <= 0.0f)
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
            if (IsHostile(m->type) && dist > 30.0f && Rnd(400) == 0)
            {
                m->active = 0;
                return;
            }
            Think(m, d, p, daylight);
        }
    }
    /* Stay out of the player */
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
                fabsf(p->y - m->pos[1]) < 1.6f)
                Blow(blow, d->h.damage, dx, dz);
        }
        if (m->attack >= len) m->attack = -1.0f;
    }

    /* Animation */
    ms = dt * 1000.0f;
    if (m->dead > 0.0f) SetClip(m, MOB_DIE);
    else if (m->attack >= 0.0f) SetClip(m, MOB_ATTACK);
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

    Spawning(dt, p, daylight);
    Separate(dt);
    for (i = 0; i < MOB_MAX; i++)
        if (s_mob[i].active) UpdateOne(&s_mob[i], dt, p, daylight, blow);
    UpdateShots(dt, p, blow);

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

#define MOBS_PATH     "D:\\mobs.dat"
#define MOBS_MAGIC    0x42425843        /* "CXBB"                          */
#define MOBS_VERSION  1

typedef struct { int type, hp; float x, y, z, yaw; } MobRecord;

typedef struct {
    int        magic, version, seed, mobs, drops;
    MobRecord  mob[MOB_MAX];
    DropRecord drop[DROP_MAX];
} MobFile;

/* File scope: the main thread stack is only 64 KB */
static MobFile s_file;

void Mob_Save(int seed)
{
    int i;
    memset(&s_file, 0, sizeof(s_file));
    s_file.magic = MOBS_MAGIC;
    s_file.version = MOBS_VERSION;
    s_file.seed = seed;
    for (i = 0; i < MOB_MAX; i++)
    {
        const Mob* m = &s_mob[i];
        MobRecord* r = &s_file.mob[s_file.mobs];
        if (!m->active || m->dead > 0.0f || IsHostile(m->type)) continue;
        r->type = m->type; r->hp = m->hp; r->yaw = m->yaw;
        r->x = m->pos[0]; r->y = m->pos[1]; r->z = m->pos[2];
        s_file.mobs++;
    }
    s_file.drops = Drop_Store(s_file.drop);
    Stream_SaveFile(MOBS_PATH, &s_file, (int)sizeof(s_file));
}

int Mob_Load(int seed)
{
    HANDLE hf;
    DWORD  n = 0;
    int    i;

    Stream_DrainWrites();
    hf = CreateFileA(MOBS_PATH, GENERIC_READ, FILE_SHARE_READ, NULL,
        OPEN_EXISTING, 0, NULL);
    if (hf == INVALID_HANDLE_VALUE) return 0;
    if (!ReadFile(hf, &s_file, sizeof(s_file), &n, NULL)) n = 0;
    CloseHandle(hf);
    if (n != sizeof(s_file) || s_file.magic != MOBS_MAGIC ||
        s_file.version != MOBS_VERSION || s_file.seed != seed ||
        s_file.mobs < 0 || s_file.mobs > MOB_MAX ||
        s_file.drops < 0 || s_file.drops > DROP_MAX)
        return 0;
    for (i = 0; i < s_file.mobs; i++)
    {
        const MobRecord* r = &s_file.mob[i];
        Mob* m;
        if (r->type < 0 || r->type >= MOB_TYPES || IsHostile(r->type) || r->hp <= 0)
            continue;
        m = Add(r->type, r->hp, r->x, r->y, r->z);
        if (m) m->yaw = m->want_yaw = WrapAngle(r->yaw);
    }
    Drop_Restore(s_file.drop, s_file.drops);
    return 1;
}

void Mob_DeleteSave(void)
{
    Stream_DrainWrites();
    DeleteFileA(MOBS_PATH);
}

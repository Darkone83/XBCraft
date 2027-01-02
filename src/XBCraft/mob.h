#ifndef _mob_h_
#define _mob_h_

/*---------------------------------------------------------------------------
    XbCraft - mob.h
    Live mobs: movement, behavior, combat, spawning, and saving.

    Positions are the centre of the feet.  Mobs face (sin yaw, -cos yaw),
    the same as the player.
---------------------------------------------------------------------------*/

#include <xtl.h>

/* g_mobs: the MOBS entry in the settings menu */
#define MOBS_OFF       0
#define MOBS_FRIENDLY  1
#define MOBS_ALL       2
extern int g_mobs;

typedef struct {
    float x, y, z;              /* feet                                    */
    float eye;                  /* height of the eyes above the feet       */
    float rx;                   /* view direction                          */
    int   prey;                 /* 1 if enemies may attack                 */
    int   lure;                 /* 1 if the player holds food for animals  */
} MobPlayer;

/* What the mobs did to the player this frame */
typedef struct {
    int   damage;               /* half hearts                             */
    float push_x, push_z;       /* direction of the blow                   */
} MobBlow;

void Mob_Clear(void);
void Mob_ClearHostile(void);
void Mob_Populate(const MobPlayer* p);      /* animals for a new world     */
void Mob_Update(float dt, const MobPlayer* p, float daylight, MobBlow* blow);
void Mob_Draw(float daylight);

/* Nearest mob along a ray, or -1 */
int  Mob_Cast(const float* o, const float* d, float reach, float* t);
void Mob_Hit(int i, int damage, float dir_x, float dir_z);

/* An arrow from the player.  o is the eye, and d the unit direction.      */
void Mob_Arrow(const float* o, const float* d);
/* Something loud happened.  Knockers within radius blocks come to look.
   Thunder drowns out part of it.                                           */
void Mob_Noise(float x, float y, float z, float radius);

/* A strike of the sounding hammer: loud, and chimebacks like it.  Returns 1
   if a knocker heard it.  It answers with three knocks.                    */
int  Mob_Strike(float x, float y, float z);

int  Mob_EnemyNear(float x, float y, float z, float range);

int  Mob_InCell(int x, int y, int z);       /* 1 if a mob is in the way    */
/* Press RT on an animal with an item in hand.  Feeding an animal makes it
   the player's own.  Own animals stay, can be parted from only by death, and
   have young when two of a kind are fed.                                   */
#define MOB_USE_NONE   0
#define MOB_USE_TAMED  1            /* the first meal                       */
#define MOB_USE_FED    2
#define MOB_USE_READY  3            /* wants a mate                         */
#define MOB_USE_FULL   4            /* took nothing                         */
#define MOB_USE_MANY   5            /* took nothing: too many own animals   */
#define MOB_USE_WAIT   6            /* no wool or milk yet                  */
#define MOB_USE_WOOL   7            /* made holds how much                  */
#define MOB_USE_MILK   8
int  Mob_Use(int i, int held, int* made);
int  Mob_Food(int id);              /* 1 if animals eat it                  */
int  Mob_OwnCount(void);            /* near and far                         */

/* Sentinels.  A STATUE block is the base of one: it stands there asleep until
   someone comes close, hits it, or opens a chest that it guards.  The mesher
   reports the blocks.                                                      */
void Mob_Statue(int x, int y, int z);
void Mob_Wake(float x, float y, float z);   /* the ones close by            */
int  Mob_IsSentinel(int i);

/* For the map.  Returns 0 for a free slot, 1 for an own animal, 2 for an enemy
   that is awake, or 3 for anything else.                                   */
#define MOB_SLOTS 36
int  Mob_Dot(int i, float* pos);

void Mob_Lift(float dy);            /* after a world was raised             */

int  Mob_Count(void);
float Mob_Milliseconds(void);               /* time spent last frame       */

/* D:\mobs.dat: animals, dropped items, and the player's own animals.  Enemies are not saved.          */
void Mob_Save(int seed);
int  Mob_Load(int seed);

/* Box movement against the world, shared with dropped items.  Returns
   MOVE_* bits.                                                            */
#define MOVE_FLOOR    1
#define MOVE_CEILING  2
#define MOVE_WALL     4
int  Mob_MoveBox(float* pos, const float* delta, float half, float height);

#endif /* _mob_h_ */

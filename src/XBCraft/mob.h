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
int  Mob_EnemyNear(float x, float y, float z, float range);

int  Mob_InCell(int x, int y, int z);       /* 1 if a mob is in the way    */
int  Mob_Count(void);
float Mob_Milliseconds(void);               /* time spent last frame       */

/* D:\mobs.dat: animals and dropped items.  Enemies are not saved.          */
void Mob_Save(int seed);
int  Mob_Load(int seed);
void Mob_DeleteSave(void);

/* Box movement against the world, shared with dropped items.  Returns
   MOVE_* bits.                                                            */
#define MOVE_FLOOR    1
#define MOVE_CEILING  2
#define MOVE_WALL     4
int  Mob_MoveBox(float* pos, const float* delta, float half, float height);

#endif /* _mob_h_ */

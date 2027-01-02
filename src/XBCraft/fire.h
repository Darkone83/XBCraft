#ifndef _fire_h_
#define _fire_h_

/*---------------------------------------------------------------------------
    XbCraft - fire.h
    Campfires: fuel, flames, smoke, sound, and what rain and water do to them.

    A fire burns its fuel while its chunk is loaded.  In the rain it burns
    three times as fast and struggles: CAMPFIRE_LOW, with half the light and
    thick smoke.  With little fuel left it goes out.  A roof keeps it dry.

    The mesher reports each fire as it builds a chunk, so there is no search
    through the world.
---------------------------------------------------------------------------*/

#define FIRE_MAX        64          /* fires with their own fuel           */
#define FIRE_NEW        600.0f      /* seconds of fuel in a new campfire    */
#define FIRE_FULL       1800.0f
#define FIRE_LOW        60.0f       /* struggles below this                 */
#define FIRE_DROWNS     150.0f      /* rain puts it out below this          */
#define FIRE_RAIN_RATE  3.0f

void  Fire_Clear(void);
void  Fire_Add(int x, int y, int z);        /* from the mesher              */
void  Fire_Placed(int x, int y, int z);     /* a new one, with fresh fuel   */
void  Fire_Removed(int x, int y, int z);
int   Fire_Wet(int x, int y, int z);        /* 1 if rain falls on it        */

float Fire_Fuel(int x, int y, int z);       /* seconds                      */
float Fire_FuelValue(int id);               /* seconds, or 0: does not burn */
int   Fire_Feed(int x, int y, int z, int id);   /* 0 if it is full          */
/* Smoke, or steam if water did it, after a fire went out                   */
void  Fire_Out(int x, int y, int z, int steam);

void  Fire_Update(float dt, float px, float py, float pz);
void  Fire_Draw(void);                      /* flames                       */
void  Fire_DrawSmoke(float daylight);       /* blended: after the water     */
int   Fire_Count(void);                     /* burning                      */
int   Fire_Puffs(void);
int   Fire_Spot(int i, float* x, float* z);     /* for the map: 1 if fire i burns */

void  Fire_Save(int seed);                  /* D:\fires.dat                 */
void  Fire_Load(int seed);
void  Fire_Lift(int dy);                    /* after a world was raised     */

#endif /* _fire_h_ */

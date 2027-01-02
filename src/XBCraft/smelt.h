#ifndef _smelt_h_
#define _smelt_h_

/*---------------------------------------------------------------------------
    XbCraft - smelt.h
    Furnaces at work.  What goes in, burns, and comes out is kept by position
    and saved in furnaces.dat.  Furnaces go on working wherever the player is.
    What smelts into what is in survival.cpp, with the other recipes.
---------------------------------------------------------------------------*/

#include "survival.h"

#define FURNACE_MAX   48            /* furnaces with something in them      */
#define SMELT_IN      0
#define SMELT_FUEL    1
#define SMELT_OUT     2
#define SMELT_SLOTS   3

typedef struct {
    int       used, x, y, z;
    ItemStack slot[SMELT_SLOTS];
    float     burn, burn_full;      /* seconds left of the fuel that burns  */
    float     done;                 /* seconds of work on the next item     */
} Furnace;

void Smelt_Clear(void);
/* Creates an empty one if needed.  NULL if the table is full.              */
Furnace* Smelt_Open(int x, int y, int z);
int  Smelt_IsEmpty(int x, int y, int z);
void Smelt_Update(float dt);
void Smelt_Skip(float seconds);     /* the same, for a night of sleep       */

/* 1 if the furnace can make the next item, as far as room goes             */
int  Smelt_Ready(const Furnace* f);

void Smelt_Save(int seed);
int  Smelt_Load(int seed);

#endif /* _smelt_h_ */

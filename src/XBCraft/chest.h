#ifndef _chest_h_
#define _chest_h_

/*---------------------------------------------------------------------------
    XbCraft - chest.h
    Contents of chests, kept by position and saved in D:\chests.dat.
---------------------------------------------------------------------------*/

#include "survival.h"

#define CHEST_SLOTS  27
#define CHEST_MAX    64             /* chests with something in them        */

void Chest_Clear(void);
/* Slots of the chest at this position.  Creates an empty one if needed, and
   returns NULL if the table is full.                                       */
ItemStack* Chest_Open(int x, int y, int z);
void Chest_Lift(int dy);            /* after a world was raised             */
int  Chest_IsEmpty(int x, int y, int z);
void Chest_Save(int seed);
int  Chest_Load(int seed);

#endif /* _chest_h_ */

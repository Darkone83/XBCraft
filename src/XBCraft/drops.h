#ifndef _drops_h_
#define _drops_h_

/*---------------------------------------------------------------------------
    XbCraft - drops.h
    Items on the ground.  The player picks them up by walking close.
---------------------------------------------------------------------------*/

#define DROP_MAX  32

typedef struct { int id, count; float x, y, z; } DropRecord;

void Drop_Clear(void);
void Drop_Lift(float dy);
void Drop_Add(int id, int count, float x, float y, float z);

/* Player position is the feet.  Returns the id of an item that was picked up
   this frame, 0 for none, or -1 if the inventory has no room for one.      */
int  Drop_Update(float dt, float px, float py, float pz);
void Drop_Draw(float daylight);             /* small turning models (voxel.h) */

/* One arrow in flight, in the next Drop_Draw()                             */
void Drop_Arrow(const float* pos, const float* vel);

int  Drop_Store(DropRecord* out);           /* for mob.cpp; returns count   */
void Drop_Restore(const DropRecord* in, int count);

#endif /* _drops_h_ */

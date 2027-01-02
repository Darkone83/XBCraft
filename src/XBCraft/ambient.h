#ifndef _ambient_h_
#define _ambient_h_

/*---------------------------------------------------------------------------
    XbCraft - ambient.h
    Fireflies, butterflies, and birds.

    They are decoration, not mobs: nothing collides with them, they are not
    saved, and together they use about 3 KB.  Two small draw calls.
---------------------------------------------------------------------------*/

void Ambient_Clear(void);
void Ambient_Update(float dt, float x, float y, float z, float daylight);
void Ambient_Draw(float daylight);

#endif /* _ambient_h_ */

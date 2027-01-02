#ifndef _sonar_h_
#define _sonar_h_

/*---------------------------------------------------------------------------
    XbCraft - sonar.h
    What the sounding hammer hears behind a wall.

    A strike looks through at most 14 x 5 x 5 blocks, once.  The echo comes
    back after a moment, later for things that are farther away, as a sound,
    a line of text, a colour around the crosshair, and a vibration.
---------------------------------------------------------------------------*/

enum { ECHO_DULL, ECHO_HOLLOW, ECHO_COAL, ECHO_IRON, ECHO_LUMINITE, ECHO_KINDS };

/* x, y, z is the block that was hit, and in the direction into the wall.    */
void Sonar_Strike(int x, int y, int z, const int* in);

/* The same search, without the echo.  Returns ECHO_*.                      */
int  Sonar_Listen(int x, int y, int z, const int* in, float* distance);

void Sonar_Update(float dt);
void Sonar_Stop(void);              /* no vibration outside of the game     */

#endif /* _sonar_h_ */

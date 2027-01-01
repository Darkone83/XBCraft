#ifndef _weather_h_
#define _weather_h_

/*---------------------------------------------------------------------------
    XbCraft - weather.h
    Clear sky, rain, and thunderstorms take turns.  In cold regions, rain
    falls as snow.  Crops under the open sky grow faster in the rain.

    Rain and snow fall around the player only, and stop at the highest block
    of each column, so roofs and caves stay dry.
---------------------------------------------------------------------------*/

#include <xtl.h>

enum { WEATHER_CLEAR, WEATHER_RAIN, WEATHER_STORM, WEATHER_KINDS };

extern int g_weather;               /* settings menu: 1 = on                */

void  Weather_Clear(void);          /* clear sky for several minutes        */
void  Weather_Set(int kind, int seconds);           /* from the save file   */
int   Weather_Kind(void);
int   Weather_SecondsLeft(void);

/* Position is the player's eye.  under_water silences the rain.            */
void  Weather_Update(float dt, float x, float y, float z, int under_water);
void  Weather_Draw(float daylight, float rx);

float Weather_Strength(void);                       /* 0 to 1, fades        */
float Weather_Daylight(float daylight);             /* with clouds and lightning */
D3DCOLOR Weather_SkyTint(D3DCOLOR c);               /* gray sky             */

/* 1 if it is raining, and not snowing, on this column                      */
int   Weather_RainsAt(int x, int z);

#endif /* _weather_h_ */

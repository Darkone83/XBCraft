#ifndef _water_h_
#define _water_h_

/*---------------------------------------------------------------------------
    XbCraft - water.h
    Water that flows.

    Still water (WATER) never runs dry.  It falls into any space below it, and
    spreads up to 5 blocks sideways over solid ground.  Flowing water dries up
    when it is cut off.  A gap between two blocks of still water fills up
    again, so a lake or a 2x2 pool is an endless supply.
---------------------------------------------------------------------------*/

void Water_Clear(void);                     /* forget all pending flow      */
void Water_Changed(int x, int y, int z);    /* a block here was changed     */
void Water_Update(float dt);

#endif /* _water_h_ */

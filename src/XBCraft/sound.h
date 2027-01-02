#ifndef _sound_h_
#define _sound_h_

/*---------------------------------------------------------------------------
    XbCraft - sound.h
    Which sound to play when.  audio.h does the playing.

    The names must be in the order of tools\sfx\sounds.txt, which builds
    D:\sfx\sfx.bin.
---------------------------------------------------------------------------*/

enum {
    SND_STEP_GRASS1,
    SND_STEP_GRASS2,
    SND_STEP_GRASS3,
    SND_STEP_SOFT1,
    SND_STEP_SOFT2,
    SND_STEP_SOFT3,
    SND_STEP_STONE1,
    SND_STEP_STONE2,
    SND_STEP_STONE3,
    SND_STEP_WOOD1,
    SND_STEP_WOOD2,
    SND_STEP_WOOD3,
    SND_DIG_DIRT1,
    SND_DIG_DIRT2,
    SND_DIG_STONE1,
    SND_DIG_STONE2,
    SND_DIG_STONE3,
    SND_DIG_WOOD1,
    SND_DIG_WOOD2,
    SND_DIG_WOOD3,
    SND_BREAK_DIRT,
    SND_BREAK_STONE,
    SND_BREAK_WOOD,
    SND_BREAK_GLASS,
    SND_PLACE_DIRT,
    SND_PLACE_STONE,
    SND_PLACE_WOOD,
    SND_SWING1,
    SND_SWING2,
    SND_HIT1,
    SND_HIT2,
    SND_HURT,
    SND_GASP1,
    SND_GASP2,
    SND_LAND,
    SND_TOOL_BREAK,
    SND_EAT1,
    SND_EAT2,
    SND_PICKUP,
    SND_UI_MOVE,
    SND_UI_SELECT,
    SND_UI_BACK,
    SND_UI_OPEN,
    SND_CRAFT,
    SND_UI_ERROR,
    SND_GOAL,
    SND_PIG1,
    SND_PIG2,
    SND_PIG3,
    SND_SHEEP1,
    SND_SHEEP2,
    SND_SHEEP3,
    SND_CHICKEN1,
    SND_CHICKEN2,
    SND_CHICKEN3,
    SND_GHOUL1,
    SND_GHOUL2,
    SND_GHOUL3,
    SND_GHOUL_HURT,
    SND_CRAWLER1,
    SND_CRAWLER2,
    SND_CRAWLER_HURT,
    SND_SPITTER1,
    SND_SPITTER2,
    SND_SPITTER_HURT,
    SND_SPIT,
    SND_SPLAT,
    SND_BIRD1,
    SND_BIRD2,
    SND_CRICKET,
    SND_DOOR_OPEN,
    SND_DOOR_CLOSE,
    SND_CHEST_OPEN,
    SND_SPLASH,
    SND_SWIM,
    SND_BUCKET,
    SND_BOW,
    SND_ARROW_HIT,
    SND_PLANT,
    SND_HEAL,
    SND_SLEEP,
    SND_RAIN,
    SND_THUNDER,
    SND_HAMMER,
    SND_ECHO_DULL,
    SND_ECHO_HOLLOW,
    SND_ECHO_COAL,
    SND_ECHO_IRON,
    SND_ECHO_LUMINITE,
    SND_KNOCK,
    SND_KNOCKER,
    SND_KNOCKER_ALERT,
    SND_KNOCKER_HURT,
    SND_CHIMEBACK1,
    SND_CHIMEBACK2,
    SND_CHIMEBACK_HURT,
    SND_ROLL,
    SND_DRIP1,
    SND_DRIP2,
    SND_MOSSBACK,
    SND_FIRE,
    SND_FIRE_OUT,
    SND_SHEAR,
    SND_COUNT
};

/* Volumes from the settings menu, 0 to 10 */
#define VOLUME_MAX  10
extern int g_sound_volume;
extern int g_music_volume;

void Sound_Init(void);              /* loads the sounds; call once         */
void Sound_ApplyVolume(void);       /* after g_music_volume changed        */

void Sound_Play(int id);
void Sound_PlayVolume(int id, float db);            /* 0 is full volume    */
void Sound_PlayAny(int first, int count);           /* one of several      */

/* Quieter with distance from the listener.  pitch: 1.0 is normal.          */
void Sound_Listener(float x, float y, float z);
void Sound_PlayAt(int first, int count, float x, float y, float z, float pitch);

/* Sounds of a block's material */
void Sound_Step(int block);
void Sound_Dig(int block);
void Sound_Break(int block);
void Sound_Place(int block);

#endif /* _sound_h_ */

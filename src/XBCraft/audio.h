#ifndef CRAFTXB_AUDIO_H
#define CRAFTXB_AUDIO_H

/*---------------------------------------------------------------------------
    CraftXB - audio.h
    DirectSound SFX pool + MP3 music streaming.

    Two looping music tracks, both on D: (XBE root):
        D:\track0.mp3   title / menu theme
        D:\track1.mp3   overworld theme

    Streaming design: 256KB ring buffer split into two 128KB halves.
    Background thread fills the dead half; both tracks loop indefinitely.
---------------------------------------------------------------------------*/

#define AUDIO_SFX_MAX   128

void  Audio_Init(void);
void  Audio_Update(void);               /* call every frame                 */
void  Audio_Shutdown(void);

/* --- music -------------------------------------------------------------- */
void  Audio_MusicPlayTitle(void);       /* track0 -- title / menu, loops    */
void  Audio_MusicPlayOverworld(void);   /* track1 -- overworld theme, loops */
void  Audio_MusicStop(void);
void  Audio_MusicVolume(float db);      /* 0 is full, -100 is silent        */
int   Audio_MusicIsPlaying(void);

/* --- sound effects ------------------------------------------------------
   sfx.bin holds every sound (tools\sfx\sfxpack.py).  Playing a sound only
   puts it in a queue.  The music thread makes the DirectSound calls, so a
   sound can never stall the game.                                          */
int   Audio_SfxLoad(const char* pszPath, int nExpected);   /* sounds loaded */
void  Audio_SfxPlay(int id, float db, float pitch);

#endif /* CRAFTXB_AUDIO_H */
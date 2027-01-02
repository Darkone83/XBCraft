/*---------------------------------------------------------------------------
    CraftXB - audio.cpp
    Sound effects and MP3 music streaming.

    Two looping tracks on D: (XBE root):
        D:\track0.mp3   title / menu
        D:\track1.mp3   overworld

    Streaming design:
        The MP3 stays on the HDD.  The background loader (stream.h) keeps
        about 64 KB of it in RAM.
        The music thread decodes one MP3 frame (26 ms of audio) per pass into
        a 256 KB DirectSound ring buffer, and keeps the ring nearly full.
        Decoding in single frames keeps each burst short.  v1.1 decoded half
        the ring at once, at the highest thread priority.
        Both tracks loop.

    DirectSound rules, learned on hardware in DarkDash:
        - Every DirectSound call is made under s_dsLock.  DirectSoundDoWork
          runs deferred work on the same structures that the other calls use.
        - The ring is locked once, before playback.  After that the music
          thread writes through the saved pointer.  A Lock on a playing
          buffer can wedge and never return.
        - The main thread never waits for the music thread without a limit.
        - Sound effects are queued, and the music thread plays them.

    minimp3 intrin.h conflict fix:
        Hiding _M_IX86 before the include prevents minimp3 from pulling in
        <intrin.h>, which re-declares Interlocked functions without volatile
        and conflicts with RXDK WinBase.h (C2733).
---------------------------------------------------------------------------*/

#include <xtl.h>

#pragma push_macro("_M_IX86")
#pragma push_macro("__i386__")
#undef _M_IX86
#undef __i386__
#define MINIMP3_IMPLEMENTATION
#define MINIMP3_ONLY_MP3
#include "minimp3.h"
#pragma pop_macro("__i386__")
#pragma pop_macro("_M_IX86")

#include "audio.h"
#include "render.h"   /* g_pDS */
#include "stream.h"
#include "trace.h"

/* =========================================================================\
   Constants
========================================================================= */

#define AUDIO_STREAM_BUFSIZE  ( 256 * 1024 )

/* Compressed data: a read is queued when one block of room is free, so 32 KB
   or more stays buffered.  That is over a second at up to 256 kbps.        */
#define MP3_WINDOW      ( 64 * 1024 )
#define MP3_BLOCK       ( 32 * 1024 )
#define MP3_MIN_DECODE  ( 16 * 1024 )   /* what minimp3 wants to see ahead   */
#define PCM_FRAME_MAX   ( MINIMP3_MAX_SAMPLES_PER_FRAME * (int)sizeof(short) )

static const char* s_szTracks[2] =
{
    "D:\\tracks\\track0.mp3",   /* TRACK_TITLE    */
    "D:\\tracks\\track1.mp3"    /* TRACK_OVERWORLD */
};

/* =========================================================================
   Helpers
========================================================================= */

/* DirectSound volumes are in hundredths of a decibel */
static long VolumeOf(float db)
{
    if (db <= -90.0f) return DSBVOLUME_MIN;
    return db >= 0.0f ? 0L : (long)(db * 100.0f);
}

/* =========================================================================
   Sound effects
========================================================================= */

#define SFX_QUEUE  16

typedef struct { int id; long volume; DWORD rate; } SfxCall;

static IDirectSoundBuffer* s_sfx[AUDIO_SFX_MAX];
static DWORD               s_sfxRate[AUDIO_SFX_MAX];
static SfxCall             s_queue[SFX_QUEUE];
static int                 s_queued = 0;
static CRITICAL_SECTION    s_queueLock;     /* never held during a DS call  */

/* =========================================================================
   Music streaming state
========================================================================= */

static IDirectSoundBuffer* s_pMusicBuf = NULL;
static HANDLE              s_hMusicThread = NULL;
static LONG                s_bMusicStop = 0;
static LONG                s_bPlaying = 0;
static long                s_nMusicVolume = 0;
static LONG                s_bNewVolume = 0;
static int                 s_bDead = 0;     /* music thread wedged: leave all
                                               music state alone for good   */
static CRITICAL_SECTION    s_dsLock;
static BYTE*               s_pRing = NULL;  /* AUDIO_STREAM_BUFSIZE bytes     */
static mp3dec_t            s_mp3Dec;
static short               s_pcm[MINIMP3_MAX_SAMPLES_PER_FRAME];

/* Ring write position, used by the music thread only */
static DWORD  s_dwRingWrite = 0;

/* Compressed window: s_pWindow[s_nWinPos .. s_nWinLen) is not decoded yet */
static BYTE*  s_pWindow = NULL;         /* MP3_WINDOW + MP3_BLOCK bytes     */
static BYTE*  s_pBlock = NULL;          /* filled by the loader             */
static int    s_nWinPos = 0;
static int    s_nWinLen = 0;

/* Loader side.  The music thread may touch these only while no read is in
   flight.                                                                  */
static StreamJob s_readJob;
static HANDLE    s_hMusicFile = INVALID_HANDLE_VALUE;
static DWORD     s_dwBlockLen = 0;
static int       s_bReading = 0;

/* =========================================================================
   Streaming internals
========================================================================= */

/* Loader thread: read the next block, and wrap at the end of the file      */
static int RunMusicRead(StreamJob* job)
{
    DWORD got = 0;
    (void)job;
    s_dwBlockLen = 0;
    if (!ReadFile(s_hMusicFile, s_pBlock, MP3_BLOCK, &got, NULL)) return 0;
    if (got < MP3_BLOCK)
    {
        DWORD more = 0;
        SetFilePointer(s_hMusicFile, 0, NULL, FILE_BEGIN);
        if (!ReadFile(s_hMusicFile, s_pBlock + got, MP3_BLOCK - got, &more, NULL))
            more = 0;
        got += more;
    }
    s_dwBlockLen = got;
    return got > 0;
}

static void QueueRead(void)
{
    s_readJob.run = RunMusicRead;
    s_readJob.priority = STREAM_PRI_MUSIC;
    s_bReading = 1;
    Stream_Submit(&s_readJob);
}

/* Take a finished block and queue the next one when there is room          */
static void PumpInput_MP3(void)
{
    if (s_bReading)
    {
        int r = Stream_Result(&s_readJob);
        if (r == 0) return;
        s_bReading = 0;
        if (r > 0)
        {
            int left = s_nWinLen - s_nWinPos;
            memmove(s_pWindow, s_pWindow + s_nWinPos, (size_t)left);
            memcpy(s_pWindow + left, s_pBlock, s_dwBlockLen);
            s_nWinPos = 0;
            s_nWinLen = left + (int)s_dwBlockLen;
        }
    }
    if (s_nWinLen - s_nWinPos <= MP3_WINDOW - MP3_BLOCK) QueueRead();
}

/* Decode one frame into s_pcm.  Returns its size in bytes, or 0.           */
static int DecodeFrame(mp3dec_frame_info_t* info)
{
    int tries, n;
    for (tries = 0; tries < 8; tries++)
    {
        int avail = s_nWinLen - s_nWinPos;
        if (avail < MP3_MIN_DECODE) return 0;   /* wait for the loader      */
        n = mp3dec_decode_frame(&s_mp3Dec, s_pWindow + s_nWinPos, avail,
            s_pcm, info);
        /* Always move on, even through data that is not MP3                */
        s_nWinPos += info->frame_bytes > 0 ? info->frame_bytes : 1;
        if (n > 0) return n * info->channels * (int)sizeof(short);
    }
    return 0;
}

static void WriteRing(const void* data, int bytes)
{
    DWORD first = AUDIO_STREAM_BUFSIZE - s_dwRingWrite;
    if (first > (DWORD)bytes) first = (DWORD)bytes;
    memcpy(s_pRing + s_dwRingWrite, data, first);
    memcpy(s_pRing, (const BYTE*)data + first, (DWORD)bytes - first);
    s_dwRingWrite = (s_dwRingWrite + (DWORD)bytes) % AUDIO_STREAM_BUFSIZE;
}

/* Play what the game queued.  The caller holds s_dsLock.                   */
static void ServiceSfx(void)
{
    SfxCall call[SFX_QUEUE];
    int i, n;

    EnterCriticalSection(&s_queueLock);
    n = s_queued;
    memcpy(call, s_queue, sizeof(SfxCall) * (size_t)n);
    s_queued = 0;
    LeaveCriticalSection(&s_queueLock);

    for (i = 0; i < n; i++)
    {
        IDirectSoundBuffer* b = s_sfx[call[i].id];
        b->SetVolume(call[i].volume);
        b->SetFrequency(call[i].rate);
        b->SetCurrentPosition(0);
        b->Play(0, 0, 0);
    }
    if (InterlockedExchange(&s_bNewVolume, 0) && s_pMusicBuf)
        s_pMusicBuf->SetVolume(s_nMusicVolume);
}

static DWORD WINAPI MusicThreadProc(LPVOID pParam)
{
    DWORD dwLastPlay = 0;
    int   nQueued = (int)s_dwRingWrite;     /* decoded and not yet played   */
    (void)pParam;

    while (!InterlockedCompareExchange(&s_bMusicStop, 0, 0))
    {
        mp3dec_frame_info_t info;
        DWORD dwPlay = dwLastPlay, dwWrite = dwLastPlay;
        int   bytes;

        /* Service the Xbox DS mixer every loop */
        Trace_Phase(TRACE_MUSIC, "waiting for the DirectSound lock");
        EnterCriticalSection(&s_dsLock);
        Trace_Phase(TRACE_MUSIC, "DirectSoundDoWork");
        DirectSoundDoWork();
        Trace_Phase(TRACE_MUSIC, "GetCurrentPosition");
        s_pMusicBuf->GetCurrentPosition(&dwPlay, &dwWrite);
        Trace_Phase(TRACE_MUSIC, "playing sound effects");
        ServiceSfx();
        LeaveCriticalSection(&s_dsLock);

        Trace_Phase(TRACE_MUSIC, "reading MP3 data");
        PumpInput_MP3();
        nQueued -= (int)((dwPlay + AUDIO_STREAM_BUFSIZE - dwLastPlay) %
            AUDIO_STREAM_BUFSIZE);
        dwLastPlay = dwPlay;
        if (nQueued < 8192)
        {
            /* The disk fell far behind.  Play silence, not stale audio.    */
            DWORD dwStart = (dwWrite + 4096) & ~3u;
            s_dwRingWrite = dwStart % AUDIO_STREAM_BUFSIZE;
            memset(s_pcm, 0, sizeof(s_pcm));
            nQueued = (int)((s_dwRingWrite + AUDIO_STREAM_BUFSIZE - dwPlay) %
                AUDIO_STREAM_BUFSIZE);
            while (nQueued < 32768)
            {
                WriteRing(s_pcm, 4096);
                nQueued += 4096;
            }
        }

        if (nQueued + PCM_FRAME_MAX + 8192 < AUDIO_STREAM_BUFSIZE)
        {
            Trace_Phase(TRACE_MUSIC, "decoding");
            bytes = DecodeFrame(&info);
            if (bytes > 0)
            {
                WriteRing(s_pcm, bytes);
                nQueued += bytes;
            }
        }
        Trace_Phase(TRACE_MUSIC, "sleeping");
        Sleep(4);
    }
    Trace_Phase(TRACE_MUSIC, "stopped");
    return 0;
}

static void FreeMusicInput(void)
{
    if (s_hMusicFile != INVALID_HANDLE_VALUE) CloseHandle(s_hMusicFile);
    if (s_pWindow) free(s_pWindow);
    if (s_pBlock) free(s_pBlock);
    s_hMusicFile = INVALID_HANDLE_VALUE;
    s_pWindow = NULL;
    s_pBlock = NULL;
}

static void StartStream(int nTrack)
{
    mp3dec_frame_info_t info;
    WAVEFORMATEX        wfx;
    DSBUFFERDESC        desc;
    void*               p1;
    DWORD               n1;
    int                 i, bytes;

    Audio_MusicStop();
    if (s_bDead || !g_pDS) return;
    Trace("music: open");

    s_hMusicFile = CreateFile(s_szTracks[nTrack], GENERIC_READ,
        FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (s_hMusicFile == INVALID_HANDLE_VALUE) return;
    s_pWindow = (BYTE*)malloc(MP3_WINDOW + MP3_BLOCK);
    s_pBlock = (BYTE*)malloc(MP3_BLOCK);
    if (!s_pWindow || !s_pBlock) { FreeMusicInput(); return; }
    s_nWinPos = 0;
    s_nWinLen = 0;

    /* First blocks and first frame, to learn the format                    */
    QueueRead();
    for (i = 0; i < 2; i++)
    {
        Stream_Wait(&s_readJob);
        PumpInput_MP3();                /* takes the block, queues the next */
    }
    mp3dec_init(&s_mp3Dec);
    bytes = DecodeFrame(&info);
    if (bytes <= 0)
    {
        if (s_bReading) Stream_Cancel(&s_readJob);
        s_bReading = 0;
        FreeMusicInput();
        return;
    }

    ZeroMemory(&wfx, sizeof(wfx));
    wfx.wFormatTag = WAVE_FORMAT_PCM;
    wfx.nChannels = (WORD)info.channels;
    wfx.nSamplesPerSec = (DWORD)info.hz;
    wfx.wBitsPerSample = 16;
    wfx.nBlockAlign = wfx.nChannels * 2;
    wfx.nAvgBytesPerSec = wfx.nSamplesPerSec * wfx.nBlockAlign;

    ZeroMemory(&desc, sizeof(desc));
    desc.dwSize = sizeof(desc);
    desc.dwFlags = DSBCAPS_CTRLVOLUME;
    desc.dwBufferBytes = AUDIO_STREAM_BUFSIZE;
    desc.lpwfxFormat = &wfx;

    Trace("music: create buffer");
    p1 = NULL;
    n1 = 0;
    EnterCriticalSection(&s_dsLock);
    if (FAILED(g_pDS->CreateSoundBuffer(&desc, &s_pMusicBuf, NULL)))
        s_pMusicBuf = NULL;
    else if (SUCCEEDED(s_pMusicBuf->Lock(0, AUDIO_STREAM_BUFSIZE,
        &p1, &n1, NULL, NULL, 0)))
        s_pMusicBuf->Unlock(p1, n1, NULL, 0);
    LeaveCriticalSection(&s_dsLock);

    if (!s_pMusicBuf || !p1 || n1 < AUDIO_STREAM_BUFSIZE)
    {
        EnterCriticalSection(&s_dsLock);
        if (s_pMusicBuf) { s_pMusicBuf->Release(); s_pMusicBuf = NULL; }
        LeaveCriticalSection(&s_dsLock);
        if (s_bReading) Stream_Cancel(&s_readJob);
        s_bReading = 0;
        FreeMusicInput();
        return;
    }
    s_pRing = (BYTE*)p1;
    memset(s_pRing, 0, AUDIO_STREAM_BUFSIZE);

    /* A quarter of a second up front; the thread fills the rest            */
    s_dwRingWrite = 0;
    for (i = 0; bytes > 0 && i < 10; i++)
    {
        WriteRing(s_pcm, bytes);
        bytes = (i < 9) ? DecodeFrame(&info) : 0;
    }

    Trace("music: play");
    EnterCriticalSection(&s_dsLock);
    s_pMusicBuf->SetVolume(s_nMusicVolume);
    s_pMusicBuf->Play(0, 0, DSBPLAY_LOOPING);
    LeaveCriticalSection(&s_dsLock);
    InterlockedExchange(&s_bPlaying, 1);

    InterlockedExchange(&s_bMusicStop, 0);
    s_hMusicThread = CreateThread(NULL, 0, MusicThreadProc, NULL, 0, NULL);
    if (s_hMusicThread)
        SetThreadPriority(s_hMusicThread, THREAD_PRIORITY_HIGHEST);
}

/* =========================================================================
   Public API
========================================================================= */

void Audio_Init(void)
{
    ZeroMemory(s_sfx, sizeof(s_sfx));
    InitializeCriticalSection(&s_queueLock);
    InitializeCriticalSection(&s_dsLock);
    s_pMusicBuf = NULL;
    s_hMusicThread = NULL;
    s_bMusicStop = 0;
}

void Audio_Update(void)
{
    /* Without music there is no music thread to do this                    */
    if (s_hMusicThread || s_bDead || !g_pDS) return;
    EnterCriticalSection(&s_dsLock);
    DirectSoundDoWork();
    ServiceSfx();
    LeaveCriticalSection(&s_dsLock);
}

void Audio_Shutdown(void)
{
    int i;
    Audio_MusicStop();
    if (s_bDead) return;
    for (i = 0; i < AUDIO_SFX_MAX; i++)
    {
        if (!s_sfx[i]) continue;
        s_sfx[i]->Stop();
        s_sfx[i]->Release();
        s_sfx[i] = NULL;
    }
}

/* --- music -------------------------------------------------------------- */

void Audio_MusicPlayTitle(void)
{
    StartStream(0);
}

void Audio_MusicPlayOverworld(void)
{
    StartStream(1);
}

void Audio_MusicStop(void)
{
    int i;

    if (s_bDead) return;
    InterlockedExchange(&s_bPlaying, 0);
    if (s_hMusicThread)
    {
        Trace("music: stopping the thread");
        InterlockedExchange(&s_bMusicStop, 1);
        for (i = 0; WaitForSingleObject(s_hMusicThread, 250) != WAIT_OBJECT_0; i++)
        {
            Trace_Beat();
            if (i < 12) continue;
            /* Stuck inside DirectSound.  Releasing the buffer under a live
               thread would lock the console, so play on without music.     */
            Trace("*** music thread is wedged, music is off");
            s_bDead = 1;
            return;
        }
        CloseHandle(s_hMusicThread);
        s_hMusicThread = NULL;
    }
    InterlockedExchange(&s_bMusicStop, 0);

    if (s_pMusicBuf)
    {
        Trace("music: release buffer");
        EnterCriticalSection(&s_dsLock);
        s_pMusicBuf->Stop();
        DirectSoundDoWork();
        s_pMusicBuf->Release();
        s_pMusicBuf = NULL;
        LeaveCriticalSection(&s_dsLock);
        s_pRing = NULL;
    }

    if (s_bReading)
    {
        Trace("music: cancel read");
        Stream_Cancel(&s_readJob);
        s_bReading = 0;
    }
    FreeMusicInput();
    Trace("music: stopped");
}

void Audio_MusicVolume(float db)
{
    s_nMusicVolume = VolumeOf(db);
    InterlockedExchange(&s_bNewVolume, 1);
}

/* Does not call DirectSound, so it cannot block */
int Audio_MusicIsPlaying(void)
{
    return s_bDead || InterlockedCompareExchange(&s_bPlaying, 0, 0) != 0;
}

/* --- sound effects ------------------------------------------------------ */

int Audio_SfxLoad(const char* pszPath, int nExpected)
{
    typedef struct { char magic[4]; DWORD version, rate, count; } Head;
    HANDLE       hf;
    BYTE*        file = NULL;
    DWORD        size, got = 0;
    const Head*  h;
    const DWORD* table;
    WAVEFORMATEX wfx;
    DSBUFFERDESC desc;
    int          i, loaded = 0;

    if (!g_pDS) return 0;
    hf = CreateFile(pszPath, GENERIC_READ, FILE_SHARE_READ, NULL,
        OPEN_EXISTING, 0, NULL);
    if (hf == INVALID_HANDLE_VALUE) { Trace("no sfx.bin"); return 0; }
    size = GetFileSize(hf, NULL);
    if (size >= sizeof(Head) && size < 8 * 1024 * 1024) file = (BYTE*)malloc(size);
    if (file && !ReadFile(hf, file, size, &got, NULL)) got = 0;
    CloseHandle(hf);
    if (!file) return 0;

    h = (const Head*)file;
    if (got != size || memcmp(h->magic, "XSFX", 4) || h->version != 2 ||
        (int)h->count != nExpected || h->count > AUDIO_SFX_MAX ||
        h->rate < 8000 || h->rate > 48000 || size < sizeof(Head) + h->count * 12)
    {
        Trace("sfx.bin does not match this build");
        free(file);
        return 0;
    }
    table = (const DWORD*)(file + sizeof(Head));

    ZeroMemory(&wfx, sizeof(wfx));
    wfx.wFormatTag = WAVE_FORMAT_PCM;
    wfx.nChannels = 1;
    wfx.nSamplesPerSec = h->rate;
    wfx.wBitsPerSample = 16;
    wfx.nBlockAlign = 2;
    wfx.nAvgBytesPerSec = h->rate * 2;

    EnterCriticalSection(&s_dsLock);
    for (i = 0; i < nExpected; i++)
    {
        DWORD ofs = table[i * 3], bytes = table[i * 3 + 1], n = 0;
        void* p = NULL;
        /* Dull sounds are stored at a lower rate                          */
        s_sfxRate[i] = table[i * 3 + 2];
        if (s_sfxRate[i] < 4000 || s_sfxRate[i] > 48000) continue;
        wfx.nSamplesPerSec = s_sfxRate[i];
        wfx.nAvgBytesPerSec = s_sfxRate[i] * 2;
        if (!bytes || ofs > size || bytes > size - ofs) continue;
        ZeroMemory(&desc, sizeof(desc));
        desc.dwSize = sizeof(desc);
        desc.dwFlags = DSBCAPS_CTRLVOLUME;
        desc.dwBufferBytes = bytes;
        desc.lpwfxFormat = &wfx;
        if (FAILED(g_pDS->CreateSoundBuffer(&desc, &s_sfx[i], NULL)))
        {
            s_sfx[i] = NULL;
            continue;
        }
        if (SUCCEEDED(s_sfx[i]->Lock(0, bytes, &p, &n, NULL, NULL, 0)) && n >= bytes)
        {
            memcpy(p, file + ofs, bytes);
            s_sfx[i]->Unlock(p, n, NULL, 0);
            loaded++;
        }
        else
        {
            s_sfx[i]->Release();
            s_sfx[i] = NULL;
        }
    }
    LeaveCriticalSection(&s_dsLock);
    free(file);
    TraceN("sounds loaded", loaded);
    return loaded;
}

void Audio_SfxPlay(int id, float db, float pitch)
{
    SfxCall* c;
    int i;

    if (id < 0 || id >= AUDIO_SFX_MAX || !s_sfx[id] || s_bDead) return;
    EnterCriticalSection(&s_queueLock);
    /* The same sound twice in a few milliseconds is one sound              */
    for (i = 0; i < s_queued && s_queue[i].id != id; i++) {}
    if (i < SFX_QUEUE)
    {
        c = &s_queue[i];
        if (i == s_queued || VolumeOf(db) > c->volume) c->volume = VolumeOf(db);
        c->id = id;
        c->rate = (DWORD)((float)s_sfxRate[id] * pitch);
        if (i == s_queued) s_queued++;
    }
    LeaveCriticalSection(&s_queueLock);
}

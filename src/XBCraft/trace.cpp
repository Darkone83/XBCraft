/*---------------------------------------------------------------------------
    XbCraft - trace.cpp
    Hang diagnostics.  See trace.h.
---------------------------------------------------------------------------*/

#include <xtl.h>
#include "trace.h"
#include "menu.h"       /* XBCRAFT_VERSION */

#if TRACE_ON

#define TRACE_FILE      "D:\\xbcraft.log"
#define TRACE_STALL_MS  4000

#ifndef FILE_FLAG_WRITE_THROUGH
#define FILE_FLAG_WRITE_THROUGH 0x80000000
#endif

static CRITICAL_SECTION s_lock;
static int   s_ready = 0;
static LONG  s_beat = 0;                /* tick of the last beat, 0 = unarmed */
static const char* volatile s_phase[3] = { "start", "none", "none" };

static char* Put(char* p, char* end, const char* s)
{
    while (*s && p < end) *p++ = *s++;
    return p;
}

static char* PutN(char* p, char* end, DWORD v)
{
    char t[12];
    int  n = 0;
    do { t[n++] = (char)('0' + v % 10); v /= 10; } while (v && n < 11);
    while (n > 0 && p < end) *p++ = t[--n];
    return p;
}

static void Emit(const char* text, const int* value)
{
    char   line[240];
    char*  p = line;
    char*  end = line + sizeof(line) - 2;
    HANDLE hf;
    DWORD  n;

    if (!s_ready) return;
    p = PutN(p, end, GetTickCount());
    p = Put(p, end, " ");
    p = Put(p, end, text);
    if (value)
    {
        p = Put(p, end, *value < 0 ? " -" : " ");
        p = PutN(p, end, (DWORD)(*value < 0 ? -*value : *value));
    }
    *p++ = '\r';
    *p++ = '\n';

    EnterCriticalSection(&s_lock);
    hf = CreateFileA(TRACE_FILE, GENERIC_WRITE, FILE_SHARE_READ, NULL,
        OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_WRITE_THROUGH, NULL);
    if (hf != INVALID_HANDLE_VALUE)
    {
        SetFilePointer(hf, 0, NULL, FILE_END);
        WriteFile(hf, line, (DWORD)(p - line), &n, NULL);
        CloseHandle(hf);
    }
    LeaveCriticalSection(&s_lock);
}

void Trace(const char* text) { Emit(text, NULL); }
void TraceN(const char* text, int value) { Emit(text, &value); }

void Trace_Phase(int thread, const char* phase) { s_phase[thread] = phase; }

void Trace_Beat(void)
{
    LONG now = (LONG)GetTickCount();
    InterlockedExchange(&s_beat, now ? now : 1);
}

static DWORD WINAPI WatchProc(LPVOID param)
{
    int reported = 0;
    (void)param;
    for (;;)
    {
        LONG beat;
        int  stall;
        Sleep(500);
        /* Read the beat before the clock, so that the difference cannot be
           negative                                                         */
        beat = InterlockedCompareExchange(&s_beat, 0, 0);
        stall = (int)(GetTickCount() - (DWORD)beat);
        if (beat == 0 || stall < TRACE_STALL_MS) { reported = 0; continue; }
        if (reported) continue;
        reported = 1;
        {
            MEMORYSTATUS ms;
            TraceN("*** MAIN THREAD STALLED, MS:", stall);
            Trace("    main thread was in:");   Trace(s_phase[TRACE_MAIN]);
            Trace("    music thread was in:");  Trace(s_phase[TRACE_MUSIC]);
            Trace("    loader thread was in:"); Trace(s_phase[TRACE_LOADER]);
            GlobalMemoryStatus(&ms);
            TraceN("    free RAM, KB:", (int)(ms.dwAvailPhys / 1024));
        }
    }
}

void Trace_Init(void)
{
    HANDLE hf, ht;
    InitializeCriticalSection(&s_lock);
    hf = CreateFileA(TRACE_FILE, GENERIC_WRITE, FILE_SHARE_READ, NULL,
        CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hf != INVALID_HANDLE_VALUE) CloseHandle(hf);
    s_ready = 1;
    Trace("XbCraft " XBCRAFT_VERSION);
    ht = CreateThread(NULL, 0, WatchProc, NULL, 0, NULL);
    if (ht)
    {
        SetThreadPriority(ht, THREAD_PRIORITY_HIGHEST);
        CloseHandle(ht);
    }
}

#endif /* TRACE_ON */

/*---------------------------------------------------------------------------
    XbCraft - stream.cpp
    Background loader.  See stream.h.
---------------------------------------------------------------------------*/

#include <xtl.h>
#include <stdlib.h>
#include <string.h>
#include "stream.h"
#include "trace.h"

#define JOB_IDLE     0
#define JOB_QUEUED   1
#define JOB_RUNNING  2
#define JOB_DONE     3

static CRITICAL_SECTION s_lock;         /* guards everything below         */
static HANDLE     s_thread = NULL;
static HANDLE     s_wake = NULL;        /* auto-reset: work was queued     */
static StreamJob* s_head = NULL;        /* sorted by priority, then FIFO   */
static int        s_count = 0;          /* queued + running                */
static int        s_writes = 0;         /* of which STREAM_PRI_WRITE       */
static int        s_quit = 0;
static int        s_save_error = 0;

static void FinishLocked(StreamJob* job, int ok)
{
    job->ok = ok;
    job->state = JOB_DONE;
    s_count--;
    if (job->priority == STREAM_PRI_WRITE) s_writes--;
}

static DWORD WINAPI LoaderProc(LPVOID param)
{
    (void)param;
    for (;;)
    {
        StreamJob* job;
        int        ok, quit;

        EnterCriticalSection(&s_lock);
        job = s_head;
        if (job)
        {
            s_head = job->next;
            job->next = NULL;
            job->state = JOB_RUNNING;
        }
        quit = s_quit;
        LeaveCriticalSection(&s_lock);

        if (!job)
        {
            if (quit) return 0;
            Trace_Phase(TRACE_LOADER, "idle");
            WaitForSingleObject(s_wake, INFINITE);
            continue;
        }

        Trace_Phase(TRACE_LOADER, job->priority == STREAM_PRI_MUSIC ? "music read" :
            job->priority == STREAM_PRI_CHUNK ? "chunk read" : "save");
        ok = job->run(job);

        EnterCriticalSection(&s_lock);
        if (job->owned)
        {
            if (!ok) s_save_error = 1;
            FinishLocked(job, ok);
            LeaveCriticalSection(&s_lock);
            free(job);
        }
        else
        {
            /* The owner may free the job as soon as the lock is released   */
            FinishLocked(job, ok);
            LeaveCriticalSection(&s_lock);
        }
    }
}

int Stream_Init(void)
{
    InitializeCriticalSection(&s_lock);
    s_quit = 0;
    s_wake = CreateEvent(NULL, FALSE, FALSE, NULL);
    if (!s_wake) return 0;
    s_thread = CreateThread(NULL, 0, LoaderProc, NULL, 0, NULL);
    if (!s_thread) return 0;
    /* The loader sleeps in the disk driver nearly all the time.  Running it
       above the main thread lets it queue the next read at once.          */
    SetThreadPriority(s_thread, THREAD_PRIORITY_ABOVE_NORMAL);
    return 1;
}

void Stream_Shutdown(void)
{
    if (!s_thread) return;
    EnterCriticalSection(&s_lock);
    s_quit = 1;
    LeaveCriticalSection(&s_lock);
    SetEvent(s_wake);
    /* A drive that stopped answering must not keep the console from leaving */
    if (WaitForSingleObject(s_thread, 10000) != WAIT_OBJECT_0) return;
    CloseHandle(s_thread);
    CloseHandle(s_wake);
    DeleteCriticalSection(&s_lock);
    s_thread = NULL;
    s_wake = NULL;
}

static void Enqueue(StreamJob* job, int owned)
{
    StreamJob** at;
    EnterCriticalSection(&s_lock);
    job->owned = owned;
    job->ok = 0;
    job->state = JOB_QUEUED;
    for (at = &s_head; *at && (*at)->priority <= job->priority; at = &(*at)->next) {}
    job->next = *at;
    *at = job;
    s_count++;
    if (job->priority == STREAM_PRI_WRITE) s_writes++;
    LeaveCriticalSection(&s_lock);
    SetEvent(s_wake);
}

void Stream_Submit(StreamJob* job)
{
    Enqueue(job, 0);
}

int Stream_Result(StreamJob* job)
{
    int r;
    EnterCriticalSection(&s_lock);
    r = (job->state == JOB_DONE) ? (job->ok ? 1 : -1) : 0;
    LeaveCriticalSection(&s_lock);
    return r;
}

int Stream_Wait(StreamJob* job)
{
    int r;
    while ((r = Stream_Result(job)) == 0) Sleep(1);
    return r;
}

int Stream_Cancel(StreamJob* job)
{
    StreamJob** at;
    int state, dropped = 0;

    EnterCriticalSection(&s_lock);
    state = job->state;
    if (state == JOB_QUEUED)
    {
        for (at = &s_head; *at; at = &(*at)->next)
        {
            if (*at != job) continue;
            *at = job->next;
            break;
        }
        job->next = NULL;
        FinishLocked(job, 0);
        dropped = 1;
    }
    LeaveCriticalSection(&s_lock);
    if (state == JOB_RUNNING) Stream_Wait(job);
    return dropped;
}

/* =========================================================================
   Whole-file writes
========================================================================= */

typedef struct {
    StreamJob job;          /* first, so that free(job) frees everything   */
    char      path[64];
    int       size;
    /* data follows */
} SaveJob;

static void WithEnding(char* out, const char* path, const char* ending)
{
    char* dot;
    strcpy(out, path);
    dot = strrchr(out, '.');
    if (dot) *dot = '\0';
    strcat(out, ending);
}

int Stream_FinishFile(const char* path)
{
    char   ready[64];
    HANDLE hf;
    DWORD  error;

    WithEnding(ready, path, ".new");
    hf = CreateFileA(ready, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (hf == INVALID_HANDLE_VALUE)
    {
        error = GetLastError();
        return error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND;
    }
    CloseHandle(hf);
    DeleteFileA(path);
    return MoveFileA(ready, path) != 0;
}

int Stream_WriteFile(const char* path, const void* data, int size)
{
    char   part[64], ready[64];
    HANDLE hf;
    DWORD  n = 0;
    int    ok;

    if (!Stream_FinishFile(path)) return 0;
    WithEnding(part, path, ".tmp");
    WithEnding(ready, path, ".new");
    hf = CreateFileA(part, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hf == INVALID_HANDLE_VALUE) return 0;
    ok = WriteFile(hf, data, (DWORD)size, &n, NULL) && n == (DWORD)size;
    if (ok) ok = FlushFileBuffers(hf) != 0;
    CloseHandle(hf);
    if (!ok || !MoveFileA(part, ready))
    {
        DeleteFileA(part);
        return 0;
    }
    return Stream_FinishFile(path);
}

static int RunSave(StreamJob* job)
{
    SaveJob* s = (SaveJob*)job;
    return Stream_WriteFile(s->path, s + 1, s->size);
}

void Stream_SaveFile(const char* path, const void* data, int size)
{
    SaveJob* s = (SaveJob*)malloc(sizeof(SaveJob) + (size_t)size);
    int i;

    if (!s)
    {
        EnterCriticalSection(&s_lock);
        s_save_error = 1;
        LeaveCriticalSection(&s_lock);
        return;
    }
    memset(s, 0, sizeof(SaveJob));
    for (i = 0; i < 63 && path[i]; i++) s->path[i] = path[i];
    s->size = size;
    memcpy(s + 1, data, (size_t)size);
    s->job.run = RunSave;
    s->job.priority = STREAM_PRI_WRITE;
    Enqueue(&s->job, 1);
}

void Stream_DrainWrites(void)
{
    int n;
    do
    {
        EnterCriticalSection(&s_lock);
        n = s_writes;
        LeaveCriticalSection(&s_lock);
        if (n) Sleep(1);
    } while (n);
}

int Stream_QueueLength(void)
{
    int n;
    EnterCriticalSection(&s_lock);
    n = s_count;
    LeaveCriticalSection(&s_lock);
    return n;
}

int Stream_TakeSaveError(void)
{
    int e;
    EnterCriticalSection(&s_lock);
    e = s_save_error;
    s_save_error = 0;
    LeaveCriticalSection(&s_lock);
    return e;
}

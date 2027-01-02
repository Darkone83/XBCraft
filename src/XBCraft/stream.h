#ifndef _stream_h_
#define _stream_h_

/*---------------------------------------------------------------------------
    XbCraft - stream.h
    Background loader.  One thread does all disk access during play, so the
    main thread never waits for a seek, and two readers never fight over the
    drive head.

    A job is a function that runs on the loader thread.  Jobs run by
    priority, and in submission order within a priority.  Job functions may
    use files and their own buffers.  They must not call D3D, touch chunks,
    or submit jobs.

    The owner keeps a StreamJob alive until it is done or canceled.
---------------------------------------------------------------------------*/

#include <xtl.h>

#define STREAM_PRI_MUSIC   0        /* late data is audible                */
#define STREAM_PRI_CHUNK   1
#define STREAM_PRI_WRITE   2

typedef struct StreamJob {
    int  (*run)(struct StreamJob* job);     /* returns 1 on success        */
    void* user;
    int   priority;
    /* Private to stream.cpp */
    int   state;
    int   ok;
    int   owned;
    struct StreamJob* next;
} StreamJob;

int  Stream_Init(void);
void Stream_Shutdown(void);         /* finishes queued jobs first          */

/* Fill in run, user, and priority, then submit. */
void Stream_Submit(StreamJob* job);

/* 0 = queued or running, 1 = succeeded, -1 = failed */
int  Stream_Result(StreamJob* job);
int  Stream_Wait(StreamJob* job);   /* blocks; returns 1 or -1             */

/* Drop a queued job, or wait for a running one.  Returns 1 if it never ran. */
int  Stream_Cancel(StreamJob* job);

/* Small files are never written in place.  The new contents go to name.tmp,
   which becomes name.new when it is complete, and then takes the place of the
   old file.  So the old file stays until the new one is ready, whatever goes
   wrong.  Stream_FinishFile() completes a replacement that was interrupted.
   Both return 1 on success.  Do not call them while writes are queued.     */
int  Stream_WriteFile(const char* path, const void* data, int size);
int  Stream_FinishFile(const char* path);

/* The same in the background.  Copies data.                               */
void Stream_SaveFile(const char* path, const void* data, int size);

/* Block until every STREAM_PRI_WRITE job has finished.  Call this before
   reading or deleting a file that may still be in the queue.              */
void Stream_DrainWrites(void);

int  Stream_QueueLength(void);
int  Stream_TakeSaveError(void);    /* 1 if a Stream_SaveFile failed since
                                       the last call                       */

#endif /* _stream_h_ */

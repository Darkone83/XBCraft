#ifndef _trace_h_
#define _trace_h_

/*---------------------------------------------------------------------------
    XbCraft - trace.h
    Hang diagnostics, based on dd_trace and dd_watchdog from DarkDash.

    Trace() appends a line to D:\xbcraft.log with write-through, so the last
    line survives a hard lock.  Use it only for rare events.

    Trace_Phase() records what a thread is doing, in RAM.  If the main thread
    stops calling Trace_Beat() for TRACE_STALL_MS, the watchdog thread logs
    the phase of every thread.

    Set TRACE_ON to 0 in config.h to compile all of this out.
---------------------------------------------------------------------------*/

#include "config.h"

#define TRACE_MAIN    0
#define TRACE_MUSIC   1
#define TRACE_LOADER  2

#if TRACE_ON
void Trace_Init(void);
void Trace(const char* text);
void TraceN(const char* text, int value);
void Trace_Phase(int thread, const char* phase);    /* phase must be static */
void Trace_Beat(void);
#else
#define Trace_Init()
#define Trace(text)
#define TraceN(text, value)
#define Trace_Phase(thread, phase)
#define Trace_Beat()
#endif

#endif /* _trace_h_ */

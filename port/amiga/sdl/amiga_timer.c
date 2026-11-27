/* AmiWargus: SDL2 timer on timer.device (E-Clock), in place of SDL/src/timer/<platform>.
   Only ReadEClock() is used (PORTING_PLAN: 0.5 us with the Warp patch, 13 us without). */
#include "SDL_internal.h"

#include <exec/types.h>
#include <exec/io.h>
#include <devices/timer.h>
#include <proto/exec.h>
#include <proto/timer.h>
#include <proto/dos.h>

#include <stdlib.h>

#include "SDL_timer.h"
#include "timer/SDL_timer_c.h"

struct Device *TimerBase;
static struct timerequest amiTimerReq;
static int amiTimerOpen;
static ULONG amiEFreq;
static Uint64 amiStart;

static Uint64 AmiNow(void)
{
    struct EClockVal ev;
    ReadEClock(&ev);
    return ((Uint64)ev.ev_hi << 32) | ev.ev_lo;
}

void SDL_TicksInit(void)
{
    if (amiTimerOpen) {
        return;
    }
    if (OpenDevice((CONST_STRPTR)"timer.device", UNIT_ECLOCK, (struct IORequest *)&amiTimerReq, 0) == 0) {
        struct EClockVal ev;
        TimerBase = amiTimerReq.tr_node.io_Device;
        amiEFreq = ReadEClock(&ev);
        amiStart = ((Uint64)ev.ev_hi << 32) | ev.ev_lo;
        amiTimerOpen = 1;
    }
}

static void AmiDelayClose(void);

void SDL_TicksQuit(void)
{
    AmiDelayClose();
    if (amiTimerOpen) {
        CloseDevice((struct IORequest *)&amiTimerReq);
        TimerBase = NULL;
        amiTimerOpen = 0;
    }
}

Uint64 SDL_GetPerformanceCounter(void)
{
    if (!amiTimerOpen) {
        SDL_TicksInit();
    }
    return amiTimerOpen ? AmiNow() : 0;
}

Uint64 SDL_GetPerformanceFrequency(void)
{
    if (!amiTimerOpen) {
        SDL_TicksInit();
    }
    return amiEFreq ? amiEFreq : 709379;
}

Uint64 SDL_GetTicks64(void)
{
    if (!amiTimerOpen) {
        SDL_TicksInit();
        if (!amiTimerOpen) {
            return 0;
        }
    }
    /* The frame wait of the game calls this in a loop, and a 64-bit division is a library routine
       on the 68060 (4% of the CPU time of a real game). So the milliseconds are counted on from the
       last call with 32-bit arithmetic; only after a long pause (over 4 s) the division is used. */
    {
        static Uint64 lastNow;
        static Uint64 ms;
        static ULONG rest; /* E-clock ticks * 1000 not yet turned into milliseconds */
        static int started;
        const Uint64 now = AmiNow();
        const ULONG freq = (ULONG)amiEFreq;
        if (!started || now - lastNow > 4000000UL || freq == 0) {
            started = 1;
            ms = (now - amiStart) * 1000 / amiEFreq;
            rest = 0;
        } else {
            const ULONG delta = (ULONG)now - (ULONG)lastNow; /* below 4 000 000, so * 1000 fits */
            const ULONG total = delta * 1000UL + rest;
            ms += total / freq;
            rest = total % freq;
        }
        lastNow = now;
        return ms;
    }
}

/* Waits through timer.device (UNIT_MICROHZ), exact to about a millisecond. The first version used
   dos.library Delay(), which counts 1/50 s: the frame wait of the game came back up to 20 ms late,
   and waits below 20 ms did not wait at all (the caller then spun in a loop). */
static struct MsgPort *amiDelayPort;
static struct timerequest *amiDelayReq;
static int amiDelayOpen; /* 0 not tried, 1 open, -1 failed */

static void AmiDelayClose(void)
{
    if (amiDelayOpen > 0) {
        CloseDevice((struct IORequest *)amiDelayReq);
    }
    if (amiDelayReq) {
        DeleteIORequest((struct IORequest *)amiDelayReq);
        amiDelayReq = NULL;
    }
    if (amiDelayPort) {
        DeleteMsgPort(amiDelayPort);
        amiDelayPort = NULL;
    }
    amiDelayOpen = 0;
}

void SDL_Delay(Uint32 ms)
{
    if (ms == 0) {
        return;
    }
    if (amiDelayOpen == 0) {
        amiDelayOpen = -1;
        amiDelayPort = CreateMsgPort();
        if (amiDelayPort) {
            amiDelayReq = (struct timerequest *)CreateIORequest(amiDelayPort, sizeof(struct timerequest));
            if (amiDelayReq && OpenDevice((CONST_STRPTR)"timer.device", UNIT_MICROHZ, (struct IORequest *)amiDelayReq, 0) == 0) {
                amiDelayOpen = 1;
                atexit(AmiDelayClose); /* also when the program leaves through exit() */
            }
        }
        if (amiDelayOpen < 0) {
            int failed = amiDelayOpen;
            AmiDelayClose();
            amiDelayOpen = failed;
        }
    }
    if (amiDelayOpen > 0) {
        amiDelayReq->tr_node.io_Command = TR_ADDREQUEST;
        amiDelayReq->tr_time.tv_secs = ms / 1000;
        amiDelayReq->tr_time.tv_micro = (ms % 1000) * 1000;
        DoIO((struct IORequest *)amiDelayReq);
    } else if (ms >= 20) {
        Delay(ms / 20);
    }
}

/* The rest of SDL/src/timer/SDL_timer.c, which is not built: on every platform but Emscripten it
   starts a timer thread and needs semaphores, and SDL_Init(SDL_INIT_TIMER) failed with
   "SDL not built with thread support". Stratagus uses only SDL_GetTicks(); SDL_AddTimer() is
   not available here. */
int SDL_TimerInit(void)
{
    return 0;
}

void SDL_TimerQuit(void)
{
}

SDL_TimerID SDL_AddTimer(Uint32 interval, SDL_TimerCallback callback, void *param)
{
    (void)interval;
    (void)callback;
    (void)param;
    SDL_SetError("SDL_AddTimer is not available in the AmiWargus build");
    return 0;
}

SDL_bool SDL_RemoveTimer(SDL_TimerID id)
{
    (void)id;
    return SDL_FALSE;
}

Uint32 SDL_GetTicks(void)
{
    return (Uint32)(SDL_GetTicks64() & 0xFFFFFFFF);
}

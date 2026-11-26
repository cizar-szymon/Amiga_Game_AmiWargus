/* AmiWargus: SDL2 timer on timer.device (E-Clock), in place of SDL/src/timer/<platform>.
   Only ReadEClock() is used (PORTING_PLAN: 0.5 us with the Warp patch, 13 us without). */
#include "SDL_internal.h"

#include <exec/types.h>
#include <exec/io.h>
#include <devices/timer.h>
#include <proto/exec.h>
#include <proto/timer.h>
#include <proto/dos.h>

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

void SDL_TicksQuit(void)
{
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
    /* called a few times per frame, not in inner loops, so the 64-bit division is acceptable */
    return (AmiNow() - amiStart) * 1000 / amiEFreq;
}

void SDL_Delay(Uint32 ms)
{
    /* dos.library Delay() counts 1/50 s; shorter waits return at once */
    if (ms >= 20) {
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

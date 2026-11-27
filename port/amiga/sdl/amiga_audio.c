/* AmiWargus: SDL2 audio driver for AmigaOS 3 on audio.device (Paula).

   It takes the place of SDL's dummy audio driver (SDL/src/audio/dummy is not built): the list of
   drivers in SDL_audio.c is fixed, so this file defines DUMMYAUDIO_bootstrap and SDL needs no change.

   SDL is built without threads here, so nothing can pull the mixed sound from a thread of its own.
   The driver "provides its own callback thread" in SDL's terms and that is the main loop of the
   game: AMIW_AudioPump() is called from the event pump of the video driver, once a frame. It keeps
   a few blocks queued at audio.device, so that the sound goes on through a slow frame:
     3 blocks of spec.samples samples (3 x 512 at 11025 Hz = 139 ms), up to 8 when the pumps come slowly.
   When the game does not pump for longer (loading, a long stop), Paula plays the queue to its end
   and is silent until the next pump.

   Format: 8 bits signed, mono, the same block on one left and one right channel. The mixing is
   done by SDL_mixer in that format (the game opens the device with it), nothing is converted here.
   Variable AMIW_NOSOUND=1: the device does not open (no sound, no channels taken). */
#include "SDL_internal.h"

#include <exec/types.h>
#include <exec/memory.h>
#include <exec/io.h>
#include <devices/audio.h>
#include <graphics/gfxbase.h>
#include <proto/exec.h>

#include <stdlib.h>
#include <stdio.h>

#include "SDL_audio.h"
#include "SDL_timer.h"
#include "audio/SDL_audio_c.h"
#include "audio/SDL_sysaudio.h"

extern struct GfxBase *GfxBase;

#define AMI_SLOTS 8       /* blocks that can be queued at most (372 ms) */
#define AMI_QUEUE_MIN 3   /* blocks kept queued when the pumps come at the pace of the game */

static struct MsgPort *amiAudioPort;
static struct IOAudio *amiAudioBase;          /* the request audio.device was opened with */
static struct IOAudio *amiAudioReq[AMI_SLOTS][2]; /* one write per slot and side */
static BYTE *amiAudioBuf[AMI_SLOTS];           /* Chip RAM */
static int amiAudioBusy[AMI_SLOTS];            /* writes of the slot not replied yet (0..2) */
static int amiAudioNext;                       /* the slot that is filled next */
static ULONG amiAudioLen;                      /* bytes per block */
static UWORD amiAudioPeriod;
static ULONG amiAudioUnit[2];                  /* channel bit of the left and of the right side */
static int amiAudioOpen;
static int amiAudioAtexit;
static SDL_AudioDevice *amiAudioDevice;
static unsigned long amiAudioBlocks, amiAudioRestarts;
/* check of the timing: when each slot was sent, and how long it took until both its writes came back */
static Uint64 amiAudioSentAt[AMI_SLOTS];
static unsigned long amiAudioDoneCount, amiAudioDoneMsSum, amiAudioDoneMsMin = 100000, amiAudioDoneMsMax;
static unsigned long amiAudioPumps, amiAudioPumpGapMax;
static Uint64 amiAudioLastPump;

/* BeginIO() lives in amiga.lib, which must not be linked with libnix (its sprintf shadows the one
   of libnix). It is one call of the device vector at -30; SendIO() cannot stand in for it, because
   it clears io_Flags and ADIOF_PERVOL has to stay set. */
static void AmiBeginIO(struct IORequest *io)
{
    register struct IORequest *a1 __asm__("a1") = io;
    register struct Device *a6 __asm__("a6") = io->io_Device;
    __asm__ volatile("jsr %%a6@(-30)" : : "r"(a1), "r"(a6) : "d0", "d1", "a0", "cc", "memory");
}

static void AMI_AudioShutdown(void)
{
    int s, c;
    if (amiAudioOpen) {
        for (s = 0; s < AMI_SLOTS; ++s) {
            for (c = 0; c < 2; ++c) {
                struct IORequest *io = (struct IORequest *)amiAudioReq[s][c];
                if (io && amiAudioBusy[s] > 0) {
                    AbortIO(io);
                }
            }
        }
        for (s = 0; s < AMI_SLOTS; ++s) {
            while (amiAudioBusy[s] > 0) { /* every write comes back to the port, aborted or done */
                struct Message *msg;
                WaitPort(amiAudioPort);
                while ((msg = GetMsg(amiAudioPort)) != NULL) {
                    int t, d;
                    for (t = 0; t < AMI_SLOTS; ++t) {
                        for (d = 0; d < 2; ++d) {
                            if ((struct Message *)amiAudioReq[t][d] == msg && amiAudioBusy[t] > 0) {
                                --amiAudioBusy[t];
                            }
                        }
                    }
                }
            }
        }
        CloseDevice((struct IORequest *)amiAudioBase);
        amiAudioOpen = 0;
        printf("AmiWargus sound: %lu blocks played, %lu restarts after an empty queue\n", amiAudioBlocks, amiAudioRestarts);
        printf("AmiWargus sound: a block came back %lu ms after it was sent on average (shortest %lu, longest %lu, %lu blocks); "
               "%lu pumps, longest time between two %lu ms\n",
               amiAudioDoneCount ? amiAudioDoneMsSum / amiAudioDoneCount : 0, amiAudioDoneMsMin, amiAudioDoneMsMax, amiAudioDoneCount,
               amiAudioPumps, amiAudioPumpGapMax);
    }
    for (s = 0; s < AMI_SLOTS; ++s) {
        for (c = 0; c < 2; ++c) {
            if (amiAudioReq[s][c]) {
                FreeMem(amiAudioReq[s][c], sizeof(struct IOAudio));
                amiAudioReq[s][c] = NULL;
            }
        }
        if (amiAudioBuf[s]) {
            FreeMem(amiAudioBuf[s], amiAudioLen);
            amiAudioBuf[s] = NULL;
        }
        amiAudioBusy[s] = 0;
    }
    if (amiAudioBase) {
        DeleteIORequest((struct IORequest *)amiAudioBase);
        amiAudioBase = NULL;
    }
    if (amiAudioPort) {
        DeleteMsgPort(amiAudioPort);
        amiAudioPort = NULL;
    }
    amiAudioDevice = NULL;
}

static void AMIAUDIO_CloseDevice(SDL_AudioDevice *_this)
{
    (void)_this;
    AMI_AudioShutdown();
}

static int AMIAUDIO_OpenDevice(SDL_AudioDevice *_this, const char *devname)
{
    static UBYTE allocMap[] = { 3, 5, 10, 12 }; /* one left (0 or 3) and one right (1 or 2) channel */
    ULONG clock, mask;
    int s, c;
    (void)devname;

    if (amiAudioOpen) {
        return SDL_SetError("the Paula device is open already");
    }
    if (getenv("AMIW_NOSOUND") != NULL) {
        /* the driver is there (SDL_Init must not fail), the device does not open: the game goes on silent */
        return SDL_SetError("sound is turned off (AMIW_NOSOUND)");
    }
    /* what Paula plays: 8 bits signed, one channel of samples; up to about 28 kHz */
    _this->spec.format = AUDIO_S8;
    _this->spec.channels = 1;
    if (_this->spec.freq > 28000 || _this->spec.freq < 4000) {
        _this->spec.freq = 22050;
    }
    if (_this->spec.samples < 256) {
        _this->spec.samples = 256;
    }
    _this->spec.samples &= ~1;
    SDL_CalculateAudioSpec(&_this->spec);
    amiAudioLen = _this->spec.size;

    amiAudioPort = CreateMsgPort();
    if (!amiAudioPort) {
        return SDL_OutOfMemory();
    }
    amiAudioBase = (struct IOAudio *)CreateIORequest(amiAudioPort, sizeof(struct IOAudio));
    if (!amiAudioBase) {
        AMI_AudioShutdown();
        return SDL_OutOfMemory();
    }
    amiAudioBase->ioa_Request.io_Message.mn_Node.ln_Pri = 0;
    amiAudioBase->ioa_Request.io_Command = ADCMD_ALLOCATE;
    amiAudioBase->ioa_Request.io_Flags = ADIOF_NOWAIT;
    amiAudioBase->ioa_AllocKey = 0;
    amiAudioBase->ioa_Data = allocMap;
    amiAudioBase->ioa_Length = sizeof(allocMap);
    if (OpenDevice((CONST_STRPTR)"audio.device", 0, (struct IORequest *)amiAudioBase, 0) != 0) {
        AMI_AudioShutdown();
        return SDL_SetError("audio.device: no free pair of channels");
    }
    amiAudioOpen = 1;
    if (!amiAudioAtexit) {
        amiAudioAtexit = 1;
        atexit(AMI_AudioShutdown); /* the channels are given back also when the program leaves through exit() */
    }
    mask = (ULONG)amiAudioBase->ioa_Request.io_Unit;
    amiAudioUnit[0] = (mask & 1) ? 1 : 8;
    amiAudioUnit[1] = (mask & 2) ? 2 : 4;

    clock = (GfxBase && (GfxBase->DisplayFlags & PAL)) ? 3546895UL : 3579545UL;
    amiAudioPeriod = (UWORD)((clock + (ULONG)_this->spec.freq / 2) / (ULONG)_this->spec.freq);
    if (amiAudioPeriod < 124) {
        amiAudioPeriod = 124;
    }

    for (s = 0; s < AMI_SLOTS; ++s) {
        amiAudioBuf[s] = (BYTE *)AllocMem(amiAudioLen, MEMF_CHIP | MEMF_CLEAR);
        if (!amiAudioBuf[s]) {
            AMI_AudioShutdown();
            return SDL_OutOfMemory();
        }
        for (c = 0; c < 2; ++c) {
            amiAudioReq[s][c] = (struct IOAudio *)AllocMem(sizeof(struct IOAudio), MEMF_PUBLIC | MEMF_CLEAR);
            if (!amiAudioReq[s][c]) {
                AMI_AudioShutdown();
                return SDL_OutOfMemory();
            }
        }
        amiAudioBusy[s] = 0;
    }
    amiAudioNext = 0;
    amiAudioDevice = _this;
    printf("AmiWargus sound: Paula, %d Hz (period %u), 8 bits mono on channels %lu and %lu, %d blocks of %lu samples queued\n",
           _this->spec.freq, (unsigned)amiAudioPeriod, amiAudioUnit[0], amiAudioUnit[1], AMI_QUEUE_MIN, amiAudioLen);
    return 0;
}

/* one block of mixed sound into buf (what SDL's audio thread does on other systems) */
static void AMI_AudioFill(SDL_AudioDevice *dev, Uint8 *buf)
{
    SDL_LockMutex(dev->mixer_lock);
    if (!SDL_AtomicGet(&dev->enabled) || SDL_AtomicGet(&dev->paused)) {
        if (dev->stream) {
            SDL_AudioStreamClear(dev->stream);
        }
        SDL_memset(buf, dev->spec.silence, dev->spec.size);
    } else if (!dev->stream) {
        dev->callbackspec.callback(dev->callbackspec.userdata, buf, (int)dev->spec.size);
    } else { /* the game asked for another format: through SDL's converter */
        int got;
        while (SDL_AudioStreamAvailable(dev->stream) < (int)dev->spec.size) {
            dev->callbackspec.callback(dev->callbackspec.userdata, dev->work_buffer, (int)dev->callbackspec.size);
            if (SDL_AudioStreamPut(dev->stream, dev->work_buffer, (int)dev->callbackspec.size) == -1) {
                SDL_AudioStreamClear(dev->stream);
                break;
            }
        }
        got = SDL_AudioStreamGet(dev->stream, buf, (int)dev->spec.size);
        if (got != (int)dev->spec.size) {
            SDL_memset(buf, dev->spec.silence, dev->spec.size);
        }
    }
    SDL_UnlockMutex(dev->mixer_lock);
}

/* Called once a frame from the event pump of the video driver. */
void AMIW_AudioPump(void)
{
    struct Message *msg;
    int s, c, sent = 0, idle = 1, queued = 0, target = AMI_QUEUE_MIN;
    unsigned long gapMs = 0;

    if (!amiAudioOpen || !amiAudioDevice) {
        return;
    }
    {
        const Uint64 now = SDL_GetPerformanceCounter();
        if (amiAudioLastPump) {
            const unsigned long gap = (unsigned long)((now - amiAudioLastPump) * 1000 / SDL_GetPerformanceFrequency());
            gapMs = gap;
            if (gap > amiAudioPumpGapMax) {
                amiAudioPumpGapMax = gap;
            }
        }
        amiAudioLastPump = now;
        ++amiAudioPumps;
    }
    while ((msg = GetMsg(amiAudioPort)) != NULL) {
        for (s = 0; s < AMI_SLOTS; ++s) {
            for (c = 0; c < 2; ++c) {
                if ((struct Message *)amiAudioReq[s][c] == msg && amiAudioBusy[s] > 0) {
                    --amiAudioBusy[s];
                    if (amiAudioBusy[s] == 0) {
                        const unsigned long ms = (unsigned long)((SDL_GetPerformanceCounter() - amiAudioSentAt[s]) * 1000 / SDL_GetPerformanceFrequency());
                        ++amiAudioDoneCount;
                        amiAudioDoneMsSum += ms;
                        if (ms < amiAudioDoneMsMin) amiAudioDoneMsMin = ms;
                        if (ms > amiAudioDoneMsMax) amiAudioDoneMsMax = ms;
                    }
                }
            }
        }
    }
    for (s = 0; s < AMI_SLOTS; ++s) {
        if (amiAudioBusy[s] > 0) {
            idle = 0;
            ++queued;
        }
    }
    /* When the pumps come slowly (a menu redraws the whole screen: 100 to 180 ms a frame), more is
       queued: enough for twice the last time between two pumps, up to all slots. */
    if (gapMs > 60 && amiAudioDevice->spec.freq > 0) {
        const unsigned long blockMs = amiAudioLen * 1000UL / (unsigned long)amiAudioDevice->spec.freq;
        target = (int)(2 * gapMs / (blockMs ? blockMs : 1)) + 1;
        if (target < AMI_QUEUE_MIN) target = AMI_QUEUE_MIN;
        if (target > AMI_SLOTS) target = AMI_SLOTS;
    }
    while (amiAudioBusy[amiAudioNext] == 0 && queued + sent < target) {
        s = amiAudioNext;
        AMI_AudioFill(amiAudioDevice, (Uint8 *)amiAudioBuf[s]);
        for (c = 0; c < 2; ++c) {
            struct IOAudio *io = amiAudioReq[s][c];
            *io = *amiAudioBase; /* device, allocation key, reply port */
            io->ioa_Request.io_Message.mn_ReplyPort = amiAudioPort;
            io->ioa_Request.io_Command = CMD_WRITE;
            io->ioa_Request.io_Flags = ADIOF_PERVOL;
            io->ioa_Request.io_Unit = (struct Unit *)amiAudioUnit[c];
            io->ioa_Data = (UBYTE *)amiAudioBuf[s];
            io->ioa_Length = amiAudioLen;
            io->ioa_Period = amiAudioPeriod;
            io->ioa_Volume = 64;
            io->ioa_Cycles = 1;
            AmiBeginIO((struct IORequest *)io);
        }
        amiAudioBusy[s] = 2;
        amiAudioSentAt[s] = SDL_GetPerformanceCounter();
        amiAudioNext = (s + 1) % AMI_SLOTS;
        ++amiAudioBlocks;
        ++sent;
    }
    if (idle && sent && amiAudioBlocks > (unsigned long)sent) {
        ++amiAudioRestarts; /* the queue had run empty: there was a gap in the sound */
    }
}

static SDL_bool AMIAUDIO_Init(SDL_AudioDriverImpl *impl)
{
    impl->OpenDevice = AMIAUDIO_OpenDevice;
    impl->CloseDevice = AMIAUDIO_CloseDevice;
    impl->ProvidesOwnCallbackThread = SDL_TRUE;
    impl->OnlyHasDefaultOutputDevice = SDL_TRUE;
    return SDL_TRUE;
}

AudioBootStrap DUMMYAUDIO_bootstrap = {
    "paula", "AmigaOS audio.device (Paula)", AMIAUDIO_Init, SDL_FALSE
};

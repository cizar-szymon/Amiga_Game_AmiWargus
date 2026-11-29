/* AmiWargus: SDL2 video driver for AmigaOS 3 with Picasso96 (RTG).

   It takes the place of SDL's dummy driver (SDL/src/video/dummy is not built): the list of
   drivers in SDL_video.c is fixed, so this file defines DUMMY_bootstrap and SDL needs no change.
   With the variable AMIW_HEADLESS set the driver stays headless (benchmarks: no screen, no
   events); otherwise it opens its own RTG screen of the window size and a backdrop window.

   One screen is opened for the whole life of the program and closed in VideoQuit, or by the
   atexit handler when the program leaves through exit() (PORTING_PLAN: every open and close of
   an RTG screen loses a screen bitmap on the Warp, and a screen left open blocks the machine).

   Picture: the game composes the frame in Fast RAM, by default in 8 bits with a palette on an 8-bit
   screen (rows copied, palette with LoadRGB32), with AMIW_FRAMEBITS=16 in 16 bits R5G6B5 (rows copied)
   or with AMIW_FRAMEBITS=32 in 32 bits (bytes X R G B, converted here); AMIW_SetSourceBytes() tells which. AMIW_PresentRect() sends the changed areas.
   Input: IDCMP mouse and raw keys -> SDL events. Ctrl-C and the close request -> SDL_QUIT. */
#include "SDL_internal.h"

#include <exec/types.h>
#include <intuition/intuition.h>
#include <intuition/screens.h>
#include <graphics/gfx.h>
#include <devices/inputevent.h>
#include <dos/dos.h>
#include <libraries/Picasso96.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <proto/intuition.h>
#include <proto/graphics.h>
#include <proto/keymap.h>
#include <proto/Picasso96.h>

extern void AMIW_LoadWindowClose(void); /* port/amiga/src/amiga_loadwin.c */

#include <stdlib.h>
#include <stdio.h>

#include "SDL_video.h"
#include "SDL_hints.h"
#include "video/SDL_sysvideo.h"
#include "video/SDL_pixels_c.h"
#include "events/SDL_events_c.h"
#include "events/SDL_mouse_c.h"
#include "events/SDL_keyboard_c.h"

struct Library *P96Base;
struct Library *KeymapBase;

static int amiHeadless;                 /* variable AMIW_HEADLESS */
static struct Screen *amiScreen;
static struct Window *amiWindow;
static SDL_Window *amiSdlWindow;
static void *amiFrame;                  /* window framebuffer of the SDL software renderer */
static int amiFrameW, amiFrameH;
static int amiCleanupSet;
static ULONG amiFormat;                 /* RGBFB_ format of the screen bitmap */
static int amiDirect16;                 /* frames are converted to the 16-bit format of the screen here */
#define AMI_BAND_PIXELS 16384            /* 32 KB of converted pixels at a time: stays in the CPU cache */
static UWORD amiBand[AMI_BAND_PIXELS];
static int amiLockWrite;                /* 16-bit pixels go straight into the locked screen bitmap */
static LONG amiHeldLock;                /* lock of the screen bitmap held for the areas of one frame */
static struct RenderInfo amiHeldRi;
static int amiSrc16;                    /* the game composes its frame in 16 bits R5G6B5 (AMIW_SetSourceBytes) */
static int amiSrc8;                     /* the game composes its frame in 8 bits with a palette (AMIW_FRAMEBITS=8) */
static int amiClut;                     /* the screen has 8 bits with a palette */
extern void AMIW_AudioPump(void);       /* amiga_audio.c: feeds the sound during long uploads */

/* ---- mouse pointer ------------------------------------------------------------------------
   The cursor of the game becomes the Intuition pointer of our window (a sprite moved by the
   card), so it follows the mouse at once, whatever the frame rate is. An Intuition pointer has
   three colours: the cursor picture (up to 32x32, true colour with alpha) is reduced to dark,
   middle and light by brightness, each with the average colour of its pixels. */
#include <intuition/pointerclass.h>

#define AMI_MAX_CURSORS 96
typedef struct AmiCursor {
    struct BitMap *bm;
    Object *pointer;
    ULONG rgb[3][3];          /* 32-bit colour values of pens 17..19 */
    int retired;              /* SDL freed the cursor; the data waits for the window to close */
} AmiCursor;

static AmiCursor *amiCursors[AMI_MAX_CURSORS];
static AmiCursor *amiShown;
static UWORD *amiBlankPointer;

static void AMI_ApplyPointer(AmiCursor *c)
{
    if (!amiWindow) {
        return;
    }
    if (c && c->pointer) {
        int i;
        for (i = 0; i < 3; ++i) { /* on an 8-bit screen the game leaves these three colours free */
            SetRGB32(&amiScreen->ViewPort, 17 + i, c->rgb[i][0], c->rgb[i][1], c->rgb[i][2]);
        }
        SetWindowPointer(amiWindow, WA_Pointer, (ULONG)c->pointer, TAG_DONE);
    } else {
        if (!amiBlankPointer) {
            amiBlankPointer = (UWORD *)AllocVec(16, MEMF_CHIP | MEMF_CLEAR);
        }
        if (amiBlankPointer) {
            SetPointer(amiWindow, amiBlankPointer, 1, 16, 0, 0);
        }
    }
}

/* Frees the pointer object and its bitmap. Only when the window does not use them any more:
   Intuition keeps using a pointer for a while after ClearPointer() / SetWindowPointer(), and the
   memory of a pointer that is still shown must stay valid. In the first version this ran before
   CloseWindow() and right after ClearPointer(); the Amiga hung on a later start (27.11.2026). */
static void AMI_ReleaseCursorData(AmiCursor *c)
{
    if (c->pointer) {
        DisposeObject(c->pointer);
        c->pointer = NULL;
    }
    if (c->bm) {
        FreeBitMap(c->bm);
        c->bm = NULL;
    }
}

static SDL_Cursor *AMI_CreateCursor(SDL_Surface *surface, int hot_x, int hot_y)
{
    /* surface: SDL_PIXELFORMAT_ARGB8888 (SDL converts before the call) */
    SDL_Cursor *cursor;
    AmiCursor *c;
    const int w = surface->w > 32 ? 32 : surface->w;
    const int h = surface->h > 48 ? 48 : surface->h;
    int x, y, i, slot = -1;
    int minL = 255, maxL = 0, t1, t2;
    ULONG sum[3][3] = { { 0, 0, 0 }, { 0, 0, 0 }, { 0, 0, 0 } };
    ULONG count[3] = { 0, 0, 0 };

    for (i = 0; i < AMI_MAX_CURSORS; ++i) {
        if (!amiCursors[i]) {
            slot = i;
            break;
        }
    }
    cursor = (SDL_Cursor *)SDL_calloc(1, sizeof(*cursor));
    c = (AmiCursor *)calloc(1, sizeof(*c));
    /* slot < 0: 96 cursors in one run (retired ones are kept until the window closes); the game
       then draws this cursor itself */
    if (!cursor || !c || slot < 0) {
        SDL_free(cursor);
        free(c);
        SDL_OutOfMemory();
        return NULL;
    }
    cursor->driverdata = c;
    amiCursors[slot] = c;
    if (amiHeadless || !amiWindow) {
        return cursor; /* nothing to show */
    }

    /* brightness range of the visible pixels */
    for (y = 0; y < h; ++y) {
        const Uint32 *row = (const Uint32 *)((const Uint8 *)surface->pixels + y * surface->pitch);
        for (x = 0; x < w; ++x) {
            const Uint32 p = row[x];
            if ((p >> 24) >= 128) {
                const int l = (int)((((p >> 16) & 255) * 77 + ((p >> 8) & 255) * 150 + (p & 255) * 29) >> 8);
                if (l < minL) minL = l;
                if (l > maxL) maxL = l;
            }
        }
    }
    t1 = minL + (maxL - minL) / 3;
    t2 = minL + (maxL - minL) * 2 / 3;

    c->bm = AllocBitMap(32, h, 2, BMF_CLEAR, NULL);
    if (c->bm) {
        for (y = 0; y < h; ++y) {
            const Uint32 *row = (const Uint32 *)((const Uint8 *)surface->pixels + y * surface->pitch);
            UBYTE *p0 = c->bm->Planes[0] + y * c->bm->BytesPerRow;
            UBYTE *p1 = c->bm->Planes[1] + y * c->bm->BytesPerRow;
            for (x = 0; x < w; ++x) {
                const Uint32 p = row[x];
                if ((p >> 24) >= 128) {
                    const int r = (p >> 16) & 255, g = (p >> 8) & 255, b = p & 255;
                    const int l = (r * 77 + g * 150 + b * 29) >> 8;
                    const int k = l <= t1 ? 0 : (l <= t2 ? 1 : 2);   /* pen k + 1 */
                    const UBYTE bit = (UBYTE)(0x80 >> (x & 7));
                    if ((k + 1) & 1) p0[x >> 3] |= bit;
                    if ((k + 1) & 2) p1[x >> 3] |= bit;
                    sum[k][0] += r;
                    sum[k][1] += g;
                    sum[k][2] += b;
                    ++count[k];
                }
            }
        }
        for (i = 0; i < 3; ++i) {
            int j;
            for (j = 0; j < 3; ++j) {
                const ULONG v = count[i] ? sum[i][j] / count[i] : (ULONG)(i * 127);
                c->rgb[i][j] = v * 0x01010101UL;
            }
        }
        c->pointer = NewObject(NULL, (UBYTE *)"pointerclass",
                               POINTERA_BitMap, (ULONG)c->bm,
                               POINTERA_XOffset, -hot_x, POINTERA_YOffset, -hot_y,
                               POINTERA_WordWidth, 2,
                               POINTERA_XResolution, POINTERXRESN_SCREENRES,
                               POINTERA_YResolution, POINTERYRESN_SCREENRES,
                               TAG_DONE);
    }
    return cursor;
}

static int AMI_ShowCursor(SDL_Cursor *cursor)
{
    amiShown = cursor ? (AmiCursor *)cursor->driverdata : NULL;
    AMI_ApplyPointer(amiShown);
    return 0;
}

static void AMI_FreeCursor(SDL_Cursor *cursor)
{
    if (cursor) {
        AmiCursor *c = (AmiCursor *)cursor->driverdata;
        if (c) {
            int i, listed = 0;
            if (amiShown == c) {
                amiShown = NULL;
                AMI_ApplyPointer(NULL);
            }
            for (i = 0; i < AMI_MAX_CURSORS; ++i) {
                if (amiCursors[i] == c) {
                    listed = 1;
                }
            }
            if (listed && amiWindow) {
                c->retired = 1; /* freed in AMI_CloseDisplay, after the window is closed */
            } else {
                for (i = 0; i < AMI_MAX_CURSORS; ++i) {
                    if (amiCursors[i] == c) {
                        amiCursors[i] = NULL;
                    }
                }
                AMI_ReleaseCursorData(c);
                free(c);
            }
        }
        SDL_free(cursor);
    }
}

/* ---- closing: one place, also reached through atexit ------------------------------------- */

static void AMI_CloseDisplay(void)
{
    int i;
    amiShown = NULL;
    if (amiWindow) {
        struct Message *m;
        ClearPointer(amiWindow);
        Forbid();
        while ((m = GetMsg(amiWindow->UserPort)) != NULL) {
            ReplyMsg(m);
        }
        Permit();
        CloseWindow(amiWindow);
        amiWindow = NULL;
    }
    /* only now, with the window gone, the pointer objects, their bitmaps and the blank pointer;
       structs of cursors that SDL still holds stay in the table (their data pointers are cleared) */
    for (i = 0; i < AMI_MAX_CURSORS; ++i) {
        AmiCursor *c = amiCursors[i];
        if (c) {
            AMI_ReleaseCursorData(c);
            if (c->retired) {
                amiCursors[i] = NULL;
                free(c);
            }
        }
    }
    if (amiBlankPointer) {
        FreeVec(amiBlankPointer);
        amiBlankPointer = NULL;
    }
    if (amiScreen) {
        p96CloseScreen(amiScreen);
        amiScreen = NULL;
    }
    if (amiFrame) {
        free(amiFrame);
        amiFrame = NULL;
    }
    if (KeymapBase) {
        CloseLibrary(KeymapBase);
        KeymapBase = NULL;
    }
    if (P96Base) {
        CloseLibrary(P96Base);
        P96Base = NULL;
    }
}

/* ---- screen ------------------------------------------------------------------------------ */

static ULONG AMI_FindMode(int w, int h, int *depth)
{
    /* 16 bits first: half the bytes per pixel to send, and the Warp copies inside the card memory
       in hardware at this depth (scrolling). The variable AMIW_DEPTH=32 asks for 32 bits. */
    static const int depths16[] = { 16, 15, 32, 24 };
    static const int depths32[] = { 32, 24, 16, 15 };
    static const int depths8[] = { 8, 16, 15, 32 }; /* the 8-bit frame (default) on an 8-bit screen */
    const char *want = getenv("AMIW_DEPTH");
    const char *frame = getenv("AMIW_FRAMEBITS"); /* 16 or 32: the frame in these bits on a 16-bit screen */
    const int bits = frame ? atoi(frame) : 8;
    const int *depths = (want && want[0] == '3') ? depths32 : (bits == 16 || bits == 32) ? depths16 : depths8;
    unsigned i;
    for (i = 0; i < 4; ++i) {
        ULONG id = p96BestModeIDTags(P96BIDTAG_NominalWidth, w, P96BIDTAG_NominalHeight, h,
                                     P96BIDTAG_Depth, depths[i], TAG_DONE);
        if (id != INVALID_ID
            && (int)p96GetModeIDAttr(id, P96IDA_WIDTH) == w && (int)p96GetModeIDAttr(id, P96IDA_HEIGHT) == h) {
            *depth = depths[i];
            return id;
        }
    }
    return INVALID_ID;
}

/* Is there an RTG screen mode of this size (8 to 32 bits)? Asked by the game before it sets the size
   (script_ui.cpp, SetVideoResolution, patch 0028): without the mode the game used to end right after the
   scripts were loaded, with no word (960x540 in WinUAE, 29.11.2026). 1 also when it cannot be asked
   (no Picasso96API.library): the error then comes with the screen, as before. */
int AMIW_ScreenModeExists(int w, int h)
{
    int depth = 0;
    if (!P96Base) {
        P96Base = OpenLibrary((CONST_STRPTR)"Picasso96API.library", 2);
    }
    if (!P96Base) {
        return 1;
    }
    return AMI_FindMode(w, h, &depth) != INVALID_ID;
}

static int AMI_OpenDisplay(SDL_Window *window)
{
    int depth = 0;
    ULONG id;

    if (amiScreen) {
        return 0; /* one screen for the whole life of the program */
    }
    if (!P96Base) {
        P96Base = OpenLibrary((CONST_STRPTR)"Picasso96API.library", 2);
    }
    if (!P96Base) {
        return SDL_SetError("Picasso96API.library v2 not found (an RTG card is needed)");
    }
    if (!KeymapBase) {
        KeymapBase = OpenLibrary((CONST_STRPTR)"keymap.library", 37);
    }
    id = AMI_FindMode(window->w, window->h, &depth);
    if (id == INVALID_ID) {
        return SDL_SetError("no RTG screen mode %dx%d with 8 to 32 bits", window->w, window->h);
    }
    AMIW_LoadWindowClose(); /* the start window on the Workbench (port/amiga/src/amiga_loadwin.c) */
    amiScreen = p96OpenScreenTags(P96SA_DisplayID, id,
                                  P96SA_Width, window->w, P96SA_Height, window->h,
                                  P96SA_Depth, depth,
                                  P96SA_Quiet, TRUE, P96SA_ShowTitle, FALSE,
                                  P96SA_Title, (ULONG)"AmiWargus",
                                  TAG_DONE);
    if (!amiScreen) {
        return SDL_SetError("cannot open the RTG screen %dx%d, %d bits", window->w, window->h, depth);
    }
    amiWindow = OpenWindowTags(NULL,
                               WA_CustomScreen, (ULONG)amiScreen,
                               WA_Left, 0, WA_Top, 0, WA_Width, window->w, WA_Height, window->h,
                               WA_Backdrop, TRUE, WA_Borderless, TRUE, WA_Activate, TRUE,
                               WA_RMBTrap, TRUE, WA_ReportMouse, TRUE,
                               WA_SimpleRefresh, TRUE, WA_NoCareRefresh, TRUE,
                               WA_IDCMP, IDCMP_MOUSEMOVE | IDCMP_MOUSEBUTTONS | IDCMP_RAWKEY
                                         | IDCMP_CLOSEWINDOW | IDCMP_ACTIVEWINDOW | IDCMP_INACTIVEWINDOW,
                               TAG_DONE);
    if (!amiWindow) {
        p96CloseScreen(amiScreen);
        amiScreen = NULL;
        return SDL_SetError("cannot open the window on the RTG screen");
    }
    amiFormat = p96GetBitMapAttr(amiScreen->RastPort.BitMap, P96BMA_RGBFORMAT);
    amiDirect16 = amiFormat == RGBFB_R5G6B5 || amiFormat == RGBFB_R5G6B5PC
                  || amiFormat == RGBFB_R5G5B5 || amiFormat == RGBFB_R5G5B5PC;
    amiClut = amiFormat == RGBFB_CLUT;
    {
        /* AMIW_VRAM=0: through the band buffer and p96WritePixelArray instead */
        const char *e = getenv("AMIW_VRAM");
        amiLockWrite = (amiDirect16 || amiClut) && !(e && e[0] == '0');
    }
    printf("AmiWargus screen: %dx%d, %d bits, P96 format %lu%s%s\n", window->w, window->h, depth,
           (unsigned long)amiFormat, amiDirect16 ? ", converted here" : "",
           amiLockWrite ? ", written into the screen bitmap" : "");
    return 0;
}

/* n pixels of the frame (32 bits, bytes X R G B) to the 16-bit format of the screen */
static void AMI_Convert16(const ULONG *src, UWORD *dst, int n)
{
    ULONG p;
    UWORD v;
    switch (amiFormat) {
    case RGBFB_R5G6B5:
        if (((ULONG)dst & 2) && n > 0) { /* up to a long word boundary */
            p = *src++;
            *dst++ = (UWORD)(((p >> 8) & 0xF800) | ((p >> 5) & 0x07E0) | ((p >> 3) & 0x001F));
            --n;
        }
        {
            ULONG *d32 = (ULONG *)dst;
            ULONG q;
            int pairs = n >> 1;
            while (pairs-- > 0) { /* two pixels, one long word written */
                p = *src++;
                q = *src++;
                *d32++ = ((((p >> 8) & 0xF800) | ((p >> 5) & 0x07E0) | ((p >> 3) & 0x001F)) << 16)
                         | ((q >> 8) & 0xF800) | ((q >> 5) & 0x07E0) | ((q >> 3) & 0x001F);
            }
            dst = (UWORD *)d32;
        }
        if (n & 1) {
            p = *src++;
            *dst++ = (UWORD)(((p >> 8) & 0xF800) | ((p >> 5) & 0x07E0) | ((p >> 3) & 0x001F));
        }
        break;
    case RGBFB_R5G6B5PC:
        while (n-- > 0) {
            p = *src++;
            v = (UWORD)(((p >> 8) & 0xF800) | ((p >> 5) & 0x07E0) | ((p >> 3) & 0x001F));
            *dst++ = (UWORD)((v << 8) | (v >> 8));
        }
        break;
    case RGBFB_R5G5B5:
        while (n-- > 0) {
            p = *src++;
            *dst++ = (UWORD)(((p >> 9) & 0x7C00) | ((p >> 6) & 0x03E0) | ((p >> 3) & 0x001F));
        }
        break;
    default: /* RGBFB_R5G5B5PC */
        while (n-- > 0) {
            p = *src++;
            v = (UWORD)(((p >> 9) & 0x7C00) | ((p >> 6) & 0x03E0) | ((p >> 3) & 0x001F));
            *dst++ = (UWORD)((v << 8) | (v >> 8));
        }
        break;
    }
}

/* n pixels of a 16-bit frame (R5G6B5, the format of the screen) into the screen bitmap: only a copy,
   long words written (the card memory is never read) */
static void AMI_Copy16(const UWORD *src, UWORD *dst, int n)
{
    if (((ULONG)dst & 2) && n > 0) { /* up to a long word boundary */
        *dst++ = *src++;
        --n;
    }
    {
        ULONG *d32 = (ULONG *)dst;
        const ULONG *s32 = (const ULONG *)src;
        int quads = n >> 3;
        int rest = (n >> 1) & 3;
        while (quads-- > 0) { /* eight pixels */
            d32[0] = s32[0];
            d32[1] = s32[1];
            d32[2] = s32[2];
            d32[3] = s32[3];
            d32 += 4;
            s32 += 4;
        }
        while (rest-- > 0) {
            *d32++ = *s32++;
        }
        dst = (UWORD *)d32;
        src = (const UWORD *)s32;
    }
    if (n & 1) {
        *dst = *src;
    }
}

/* The game tells which frame it composes: 4 bytes per pixel (X R G B) or 2 (R5G6B5). */
void AMIW_SetSourceBytes(int bytesPerPixel)
{
    amiSrc16 = bytesPerPixel == 2;
    amiSrc8 = bytesPerPixel == 1;
}

/* 8-bit screen: the palette of the frame becomes the palette of the screen, except colours 17 to 19:
   they are the colours of the mouse pointer (Intuition's sprite), the game never uses them
   (graphic.cpp, SDL_pixels.c). */
static void AMI_LoadColors(const SDL_Color *colors, int first, int n)
{
    static ULONG table[1 + 256 * 3 + 1];
    int i;
    if (n <= 0) {
        return;
    }
    table[0] = ((ULONG)n << 16) | (ULONG)first;
    for (i = 0; i < n; ++i) {
        table[1 + i * 3] = (ULONG)colors[first + i].r * 0x01010101UL;
        table[2 + i * 3] = (ULONG)colors[first + i].g * 0x01010101UL;
        table[3 + i * 3] = (ULONG)colors[first + i].b * 0x01010101UL;
    }
    table[1 + n * 3] = 0;
    LoadRGB32(&amiScreen->ViewPort, table);
}

void AMIW_SetPalette(const SDL_Color *colors, int n)
{
    if (!amiScreen || !amiClut || n <= 0) {
        return;
    }
    if (n > 256) {
        n = 256;
    }
    AMI_LoadColors(colors, 0, n < 17 ? n : 17);
    if (n > 20) {
        AMI_LoadColors(colors, 20, n - 20);
    }
}

/* n bytes of an 8-bit frame into the screen bitmap: long words where possible */
static void AMI_Copy8(const UBYTE *src, UBYTE *dst, int n)
{
    while (((ULONG)dst & 3) && n > 0) {
        *dst++ = *src++;
        --n;
    }
    if (!((ULONG)src & 1)) {
        ULONG *d32 = (ULONG *)dst;
        const ULONG *s32 = (const ULONG *)src;
        int quads = n >> 4;
        int rest = (n >> 2) & 3;
        while (quads-- > 0) {
            d32[0] = s32[0];
            d32[1] = s32[1];
            d32[2] = s32[2];
            d32[3] = s32[3];
            d32 += 4;
            s32 += 4;
        }
        while (rest-- > 0) {
            *d32++ = *s32++;
        }
        dst = (UBYTE *)d32;
        src = (const UBYTE *)s32;
        n &= 3;
    }
    while (n-- > 0) {
        *dst++ = *src++;
    }
}

/* One area of an 8-bit frame to the 8-bit screen; x, y, w, h are already clipped */
static void AMI_Send8(const UBYTE *pixels, int pitch, int x, int y, int w, int h)
{
    struct RenderInfo ri;
    const UBYTE *src = pixels + (LONG)y * pitch + x;
    int r;
    if (amiClut && amiLockWrite && amiHeldLock != 0) {
        UBYTE *dst = (UBYTE *)amiHeldRi.Memory + (LONG)y * amiHeldRi.BytesPerRow + x;
        for (r = 0; r < h; ++r) {
            AMI_Copy8(src, dst, w);
            src += pitch;
            dst += amiHeldRi.BytesPerRow;
            if ((r & 63) == 63 && w > 320) {
                AMIW_AudioPump();
            }
        }
        return;
    }
    if (amiClut && amiLockWrite) {
        struct BitMap *bm = amiScreen->RastPort.BitMap;
        LONG lock = p96LockBitMap(bm, (UBYTE *)&ri, sizeof(ri));
        if (lock != 0 && ri.Memory != NULL && ri.RGBFormat == amiFormat) {
            UBYTE *dst = (UBYTE *)ri.Memory + (LONG)y * ri.BytesPerRow + x;
            for (r = 0; r < h; ++r) {
                AMI_Copy8(src, dst, w);
                src += pitch;
                dst += ri.BytesPerRow;
                if ((r & 63) == 63 && w > 320) {
                    AMIW_AudioPump();
                }
            }
            p96UnlockBitMap(bm, lock);
            return;
        }
        if (lock != 0) {
            p96UnlockBitMap(bm, lock);
        }
        amiLockWrite = 0;
    }
    ri.Memory = (APTR)src;
    ri.BytesPerRow = (WORD)pitch;
    ri.RGBFormat = RGBFB_CLUT;
    ri.pad = 0;
    p96WritePixelArray(&ri, 0, 0, amiWindow->RPort, (UWORD)x, (UWORD)y, (UWORD)w, (UWORD)h);
}

/* One area of a 16-bit frame (R5G6B5) to the screen; x, y, w, h are already clipped. On an R5G6B5
   screen the rows are copied into the screen bitmap, otherwise Picasso96 converts them. */
static void AMI_Send16(const UBYTE *pixels, int pitch, int x, int y, int w, int h)
{
    struct RenderInfo ri;
    const UBYTE *src = pixels + (LONG)y * pitch + (LONG)x * 2;
    int r;
    if (amiFormat == RGBFB_R5G6B5 && amiLockWrite && amiHeldLock != 0) {
        UBYTE *dst = (UBYTE *)amiHeldRi.Memory + (LONG)y * amiHeldRi.BytesPerRow + (LONG)x * 2;
        for (r = 0; r < h; ++r) {
            AMI_Copy16((const UWORD *)src, (UWORD *)dst, w);
            src += pitch;
            dst += amiHeldRi.BytesPerRow;
            if ((r & 63) == 63 && w > 320) {
                AMIW_AudioPump();
            }
        }
        return;
    }
    if (amiFormat == RGBFB_R5G6B5 && amiLockWrite) {
        struct BitMap *bm = amiScreen->RastPort.BitMap;
        LONG lock = p96LockBitMap(bm, (UBYTE *)&ri, sizeof(ri));
        if (lock != 0 && ri.Memory != NULL && ri.RGBFormat == amiFormat) {
            UBYTE *dst = (UBYTE *)ri.Memory + (LONG)y * ri.BytesPerRow + (LONG)x * 2;
            for (r = 0; r < h; ++r) {
                AMI_Copy16((const UWORD *)src, (UWORD *)dst, w);
                src += pitch;
                dst += ri.BytesPerRow;
                if ((r & 63) == 63 && w > 320) {
                    AMIW_AudioPump();
                }
            }
            p96UnlockBitMap(bm, lock);
            return;
        }
        if (lock != 0) {
            p96UnlockBitMap(bm, lock);
        }
        amiLockWrite = 0;
    }
    ri.Memory = (APTR)src;
    ri.BytesPerRow = (WORD)pitch;
    ri.RGBFormat = RGBFB_R5G6B5;
    ri.pad = 0;
    p96WritePixelArray(&ri, 0, 0, amiWindow->RPort, (UWORD)x, (UWORD)y, (UWORD)w, (UWORD)h);
}

/* One area of the frame to the screen; x, y, w, h are already clipped. On a 16-bit screen the
   pixels are converted here, a band at a time into a small buffer in Fast RAM, and written in
   the format of the screen (no conversion in the card driver, nothing is read from the card).
   The source is always given as a pointer to the first pixel with SrcX = SrcY = 0 (a call with
   SrcX/SrcY other than 0 was in the build that stopped answering on the Warp 1260, cause not
   proven). */
extern void AMIW_AudioPump(void);

static void AMI_Send(const UBYTE *pixels, int pitch, int x, int y, int w, int h)
{
    struct RenderInfo ri;
    if (amiSrc16) {
        AMI_Send16(pixels, pitch, x, y, w, h);
        return;
    }
    if (amiSrc8) {
        AMI_Send8(pixels, pitch, x, y, w, h);
        return;
    }
    if (amiDirect16 && amiLockWrite && amiHeldLock != 0) {
        /* the bitmap is locked for all areas of this frame (AMIW_PresentBegin) */
        UBYTE *dst = (UBYTE *)amiHeldRi.Memory + (LONG)y * amiHeldRi.BytesPerRow + (LONG)x * 2;
        const UBYTE *src = pixels + (LONG)y * pitch + (LONG)x * 4;
        int r;
        for (r = 0; r < h; ++r) {
            AMI_Convert16((const ULONG *)src, (UWORD *)dst, w);
            src += pitch;
            dst += amiHeldRi.BytesPerRow;
            if ((r & 63) == 63 && w > 320) {
                AMIW_AudioPump(); /* a whole screen takes 55 ms: the sound is fed on the way */
            }
        }
        return;
    }
    if (amiDirect16 && amiLockWrite) {
        /* straight into the screen bitmap: one pass, the card memory is only written (the window
           is a backdrop at 0,0 of our own screen, nothing else draws on it) */
        struct BitMap *bm = amiScreen->RastPort.BitMap;
        LONG lock = p96LockBitMap(bm, (UBYTE *)&ri, sizeof(ri));
        if (lock != 0 && ri.Memory != NULL && ri.RGBFormat == amiFormat) {
            UBYTE *dst = (UBYTE *)ri.Memory + (LONG)y * ri.BytesPerRow + (LONG)x * 2;
            const UBYTE *src = pixels + (LONG)y * pitch + (LONG)x * 4;
            int r;
            for (r = 0; r < h; ++r) {
                AMI_Convert16((const ULONG *)src, (UWORD *)dst, w);
                src += pitch;
                dst += ri.BytesPerRow;
                if ((r & 63) == 63 && w > 320) {
                    AMIW_AudioPump(); /* menus send the whole screen through this branch */
                }
            }
            p96UnlockBitMap(bm, lock);
            return;
        }
        if (lock != 0) {
            p96UnlockBitMap(bm, lock);
        }
        amiLockWrite = 0; /* not this card: the band buffer and p96WritePixelArray from now on */
    }
    ri.pad = 0;
    if (amiDirect16 && w <= AMI_BAND_PIXELS) {
        const int bandRows = AMI_BAND_PIXELS / w;
        int done = 0;
        ri.Memory = (APTR)amiBand;
        ri.BytesPerRow = (WORD)(w * 2);
        ri.RGBFormat = amiFormat;
        while (done < h) {
            int rows = h - done, r;
            if (rows > bandRows) {
                rows = bandRows;
            }
            for (r = 0; r < rows; ++r) {
                AMI_Convert16((const ULONG *)(pixels + (LONG)(y + done + r) * pitch + (LONG)x * 4), amiBand + r * w, w);
            }
            p96WritePixelArray(&ri, 0, 0, amiWindow->RPort, (UWORD)x, (UWORD)(y + done), (UWORD)w, (UWORD)rows);
            done += rows;
        }
        return;
    }
    ri.Memory = (APTR)(pixels + (LONG)y * pitch + (LONG)x * 4);
    ri.BytesPerRow = (WORD)pitch;
    ri.RGBFormat = RGBFB_A8R8G8B8;
    p96WritePixelArray(&ri, 0, 0, amiWindow->RPort, (UWORD)x, (UWORD)y, (UWORD)w, (UWORD)h);
}

/* Around the areas of one frame: the screen bitmap is locked once for all of them. A frame of a
   game has 15 to 30 small areas; locking and unlocking for each one cost more than the pixels.
   Nothing else may be called on the screen between the two (the scroll copy comes before). */
void AMIW_PresentBegin(void)
{
    static int perArea = -1;
    if (perArea < 0) {
        perArea = getenv("AMIW_LOCKEACH") != NULL; /* AMIW_LOCKEACH=1: a lock per area, as before */
    }
    if (amiWindow && (amiDirect16 || amiClut) && amiLockWrite && amiHeldLock == 0 && !perArea) {
        amiHeldLock = p96LockBitMap(amiScreen->RastPort.BitMap, (UBYTE *)&amiHeldRi, sizeof(amiHeldRi));
        if (amiHeldLock != 0 && (amiHeldRi.Memory == NULL || amiHeldRi.RGBFormat != amiFormat)) {
            p96UnlockBitMap(amiScreen->RastPort.BitMap, amiHeldLock);
            amiHeldLock = 0;
        }
    }
}

void AMIW_PresentEnd(void)
{
    if (amiHeldLock != 0) {
        p96UnlockBitMap(amiScreen->RastPort.BitMap, amiHeldLock);
        amiHeldLock = 0;
    }
}

/* The picture inside the area x, y, w, h moves by dx, dy pixels: a copy inside the card memory
   (on a 16-bit Warp screen done by the card). What the copy does not reach keeps old pixels;
   the game sends those parts afterwards. */
void AMIW_ScrollRect(int x, int y, int w, int h, int dx, int dy)
{
    int sx = x, sy = y, tx = x, ty = y, cw, ch;
    if (!amiWindow) {
        return;
    }
    if (x < 0 || y < 0 || x + w > amiWindow->Width || y + h > amiWindow->Height) {
        return;
    }
    if (dx > 0) { tx += dx; } else { sx -= dx; }
    if (dy > 0) { ty += dy; } else { sy -= dy; }
    cw = w - (dx > 0 ? dx : -dx);
    ch = h - (dy > 0 ? dy : -dy);
    if (cw <= 0 || ch <= 0 || (dx == 0 && dy == 0)) {
        return;
    }
    {
        /* ClipBlit() by default. BltBitMap() straight on the screen bitmap (variable AMIW_BLTBITMAP=1;
           our backdrop window covers the whole screen) was measured on the Warp 7060 and is not
           faster: the copy is not what the time of a scrolled frame goes to. */
        static int useClip = -1;
        if (useClip < 0) {
            useClip = getenv("AMIW_BLTBITMAP") == NULL;
        }
        if (useClip) {
            ClipBlit(amiWindow->RPort, (LONG)sx, (LONG)sy, amiWindow->RPort, (LONG)tx, (LONG)ty, (LONG)cw, (LONG)ch, 0xC0);
        } else {
            struct BitMap *bm = amiScreen->RastPort.BitMap;
            BltBitMap(bm, (LONG)sx, (LONG)sy, bm, (LONG)tx, (LONG)ty, (LONG)cw, (LONG)ch, 0xC0, 0xFF, NULL);
        }
    }
}

/* The game calls this in place of SDL_UpdateTexture + SDL_RenderCopy + SDL_RenderPresent:
   pixels are 32 bits per pixel, bytes X R G B (SDL_PIXELFORMAT_RGB888 on big endian). */
void AMIW_PresentARGB(const void *pixels, int pitch, int w, int h)
{
    if (!amiWindow || !pixels) {
        return;
    }
    if (w > amiWindow->Width) w = amiWindow->Width;
    if (h > amiWindow->Height) h = amiWindow->Height;
    AMI_Send((const UBYTE *)pixels, pitch, 0, 0, w, h);
}

/* One area of the frame: x, y, w, h in pixels of the frame, clipped to the screen. */
void AMIW_PresentRect(const void *pixels, int pitch, int x, int y, int w, int h)
{
    if (!amiWindow || !pixels) {
        return;
    }
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > amiWindow->Width) w = amiWindow->Width - x;
    if (y + h > amiWindow->Height) h = amiWindow->Height - y;
    if (w <= 0 || h <= 0) {
        return;
    }
    AMI_Send((const UBYTE *)pixels, pitch, x, y, w, h);
}

/* 1 when a real screen is open (0: headless) */
int AMIW_HasDisplay(void)
{
    return amiWindow != NULL;
}

/* ---- window framebuffer for SDL's software renderer (menus drawn through SDL_Renderer) ----- */

static void AMI_DestroyWindowFramebuffer(_THIS, SDL_Window *window)
{
    (void)_this;
    (void)window;
    if (amiFrame) {
        free(amiFrame);
        amiFrame = NULL;
    }
}

static int AMI_CreateWindowFramebuffer(_THIS, SDL_Window *window, Uint32 *format, void **pixels, int *pitch)
{
    AMI_DestroyWindowFramebuffer(_this, window);
    amiFrameW = window->w;
    amiFrameH = window->h;
    amiFrame = calloc((size_t)amiFrameW * amiFrameH, 4);
    if (!amiFrame) {
        return SDL_OutOfMemory();
    }
    *format = SDL_PIXELFORMAT_RGB888;
    *pixels = amiFrame;
    *pitch = amiFrameW * 4;
    return 0;
}

static int AMI_UpdateWindowFramebuffer(_THIS, SDL_Window *window, const SDL_Rect *rects, int numrects)
{
    (void)_this;
    (void)window;
    (void)rects;
    (void)numrects;
    if (amiFrame) {
        AMIW_PresentARGB(amiFrame, amiFrameW * 4, amiFrameW, amiFrameH);
    }
    return 0;
}

/* ---- events ------------------------------------------------------------------------------ */

static const SDL_Scancode amiRawToScancode[0x68] = {
    /* 00 */ SDL_SCANCODE_GRAVE, SDL_SCANCODE_1, SDL_SCANCODE_2, SDL_SCANCODE_3, SDL_SCANCODE_4, SDL_SCANCODE_5,
             SDL_SCANCODE_6, SDL_SCANCODE_7,
    /* 08 */ SDL_SCANCODE_8, SDL_SCANCODE_9, SDL_SCANCODE_0, SDL_SCANCODE_MINUS, SDL_SCANCODE_EQUALS,
             SDL_SCANCODE_BACKSLASH, SDL_SCANCODE_UNKNOWN, SDL_SCANCODE_KP_0,
    /* 10 */ SDL_SCANCODE_Q, SDL_SCANCODE_W, SDL_SCANCODE_E, SDL_SCANCODE_R, SDL_SCANCODE_T, SDL_SCANCODE_Y,
             SDL_SCANCODE_U, SDL_SCANCODE_I,
    /* 18 */ SDL_SCANCODE_O, SDL_SCANCODE_P, SDL_SCANCODE_LEFTBRACKET, SDL_SCANCODE_RIGHTBRACKET,
             SDL_SCANCODE_UNKNOWN, SDL_SCANCODE_KP_1, SDL_SCANCODE_KP_2, SDL_SCANCODE_KP_3,
    /* 20 */ SDL_SCANCODE_A, SDL_SCANCODE_S, SDL_SCANCODE_D, SDL_SCANCODE_F, SDL_SCANCODE_G, SDL_SCANCODE_H,
             SDL_SCANCODE_J, SDL_SCANCODE_K,
    /* 28 */ SDL_SCANCODE_L, SDL_SCANCODE_SEMICOLON, SDL_SCANCODE_APOSTROPHE, SDL_SCANCODE_NONUSHASH,
             SDL_SCANCODE_UNKNOWN, SDL_SCANCODE_KP_4, SDL_SCANCODE_KP_5, SDL_SCANCODE_KP_6,
    /* 30 */ SDL_SCANCODE_NONUSBACKSLASH, SDL_SCANCODE_Z, SDL_SCANCODE_X, SDL_SCANCODE_C, SDL_SCANCODE_V,
             SDL_SCANCODE_B, SDL_SCANCODE_N, SDL_SCANCODE_M,
    /* 38 */ SDL_SCANCODE_COMMA, SDL_SCANCODE_PERIOD, SDL_SCANCODE_SLASH, SDL_SCANCODE_UNKNOWN,
             SDL_SCANCODE_KP_PERIOD, SDL_SCANCODE_KP_7, SDL_SCANCODE_KP_8, SDL_SCANCODE_KP_9,
    /* 40 */ SDL_SCANCODE_SPACE, SDL_SCANCODE_BACKSPACE, SDL_SCANCODE_TAB, SDL_SCANCODE_KP_ENTER,
             SDL_SCANCODE_RETURN, SDL_SCANCODE_ESCAPE, SDL_SCANCODE_DELETE, SDL_SCANCODE_UNKNOWN,
    /* 48 */ SDL_SCANCODE_UNKNOWN, SDL_SCANCODE_UNKNOWN, SDL_SCANCODE_KP_MINUS, SDL_SCANCODE_UNKNOWN,
             SDL_SCANCODE_UP, SDL_SCANCODE_DOWN, SDL_SCANCODE_RIGHT, SDL_SCANCODE_LEFT,
    /* 50 */ SDL_SCANCODE_F1, SDL_SCANCODE_F2, SDL_SCANCODE_F3, SDL_SCANCODE_F4, SDL_SCANCODE_F5, SDL_SCANCODE_F6,
             SDL_SCANCODE_F7, SDL_SCANCODE_F8,
    /* 58 */ SDL_SCANCODE_F9, SDL_SCANCODE_F10, SDL_SCANCODE_KP_LEFTPAREN, SDL_SCANCODE_KP_RIGHTPAREN,
             SDL_SCANCODE_KP_DIVIDE, SDL_SCANCODE_KP_MULTIPLY, SDL_SCANCODE_KP_PLUS, SDL_SCANCODE_HELP,
    /* 60 */ SDL_SCANCODE_LSHIFT, SDL_SCANCODE_RSHIFT, SDL_SCANCODE_CAPSLOCK, SDL_SCANCODE_LCTRL,
             SDL_SCANCODE_LALT, SDL_SCANCODE_RALT, SDL_SCANCODE_LGUI, SDL_SCANCODE_RGUI
};

static void AMI_SendText(UWORD code, UWORD qualifier)
{
    struct InputEvent ie;
    char buf[8];
    LONG n;
    if (!KeymapBase) {
        return;
    }
    SDL_zero(ie);
    ie.ie_Class = IECLASS_RAWKEY;
    ie.ie_Code = code;
    ie.ie_Qualifier = qualifier;
    n = MapRawKey(&ie, (STRPTR)buf, sizeof(buf) - 1, NULL);
    if (n == 1 && (unsigned char)buf[0] >= 32 && (unsigned char)buf[0] < 127) {
        buf[1] = 0;
        SDL_SendKeyboardText(buf);
    }
}

extern void AMIW_AudioPump(void); /* amiga_audio.c: the sound is fed from here, once a frame */

static void AMI_PumpEvents(_THIS)
{
    struct IntuiMessage *m;
    (void)_this;

    AMIW_AudioPump();

    if (SetSignal(0, 0) & SIGBREAKF_CTRL_C) {
        SetSignal(0, SIGBREAKF_CTRL_C);
        SDL_SendQuit();
    }
    if (!amiWindow) {
        return;
    }
    while ((m = (struct IntuiMessage *)GetMsg(amiWindow->UserPort)) != NULL) {
        const ULONG cls = m->Class;
        const UWORD code = m->Code;
        const UWORD qual = m->Qualifier;
        const int x = m->MouseX;
        const int y = m->MouseY;
        ReplyMsg((struct Message *)m);

        switch (cls) {
            case IDCMP_MOUSEMOVE:
                SDL_SendMouseMotion(amiSdlWindow, 0, 0, x, y);
                break;
            case IDCMP_MOUSEBUTTONS: {
                const Uint8 state = (code & IECODE_UP_PREFIX) ? SDL_RELEASED : SDL_PRESSED;
                Uint8 button = 0;
                switch (code & ~IECODE_UP_PREFIX) {
                    case IECODE_LBUTTON: button = SDL_BUTTON_LEFT; break;
                    case IECODE_MBUTTON: button = SDL_BUTTON_MIDDLE; break;
                    case IECODE_RBUTTON: button = SDL_BUTTON_RIGHT; break;
                }
                if (button) {
                    SDL_SendMouseMotion(amiSdlWindow, 0, 0, x, y);
                    SDL_SendMouseButton(amiSdlWindow, 0, state, button);
                }
                break;
            }
            case IDCMP_RAWKEY: {
                const UWORD raw = code & 0x7F;
                const int up = (code & IECODE_UP_PREFIX) != 0;
                if (raw < 0x68 && amiRawToScancode[raw] != SDL_SCANCODE_UNKNOWN) {
                    SDL_SendKeyboardKey(up ? SDL_RELEASED : SDL_PRESSED, amiRawToScancode[raw]);
                    if (!up) {
                        AMI_SendText(code, qual);
                    }
                }
                break;
            }
            case IDCMP_CLOSEWINDOW:
                SDL_SendQuit();
                break;
            case IDCMP_ACTIVEWINDOW:
                SDL_SetKeyboardFocus(amiSdlWindow);
                SDL_SetMouseFocus(amiSdlWindow);
                break;
            case IDCMP_INACTIVEWINDOW:
                break;
        }
    }
}

/* ---- SDL driver ---------------------------------------------------------------------------- */

static int AMI_CreateSDLWindow(_THIS, SDL_Window *window)
{
    (void)_this;
    amiSdlWindow = window;
    if (amiHeadless) {
        return 0;
    }
    if (AMI_OpenDisplay(window) < 0) {
        return -1;
    }
    SDL_SetKeyboardFocus(window);
    SDL_SetMouseFocus(window);
    return 0;
}

static void AMI_DestroyWindow(_THIS, SDL_Window *window)
{
    /* the screen stays open until VideoQuit: the game destroys and creates its window when the
       video mode changes, and every screen open/close costs memory on the Warp */
    (void)_this;
    if (amiSdlWindow == window) {
        amiSdlWindow = NULL;
    }
}

static int AMI_VideoInit(_THIS)
{
    SDL_DisplayMode mode;
    SDL_zero(mode);
    mode.format = SDL_PIXELFORMAT_RGB888;
    mode.w = 640;
    mode.h = 480;
    /* the game does not read this (it takes its frame rate from RefreshRate, set in sdl.cpp) */
    mode.refresh_rate = 60;
    if (SDL_AddBasicVideoDisplay(&mode) < 0) {
        return -1;
    }
    SDL_AddDisplayMode(&_this->displays[0], &mode);
    if (!amiCleanupSet) {
        amiCleanupSet = 1;
        atexit(AMI_CloseDisplay);
    }
    {
        SDL_Mouse *mouse = SDL_GetMouse();
        mouse->CreateCursor = AMI_CreateCursor;
        mouse->ShowCursor = AMI_ShowCursor;
        mouse->FreeCursor = AMI_FreeCursor;
    }
    return 0;
}

static void AMI_VideoQuit(_THIS)
{
    (void)_this;
    AMI_CloseDisplay();
}

static void AMI_DeleteDevice(SDL_VideoDevice *device)
{
    SDL_free(device);
}

static SDL_VideoDevice *AMI_CreateDevice(void)
{
    SDL_VideoDevice *device = (SDL_VideoDevice *)SDL_calloc(1, sizeof(SDL_VideoDevice));
    if (!device) {
        SDL_OutOfMemory();
        return NULL;
    }
    amiHeadless = getenv("AMIW_HEADLESS") != NULL;
    device->is_dummy = amiHeadless ? SDL_TRUE : SDL_FALSE;
    device->VideoInit = AMI_VideoInit;
    device->VideoQuit = AMI_VideoQuit;
    device->PumpEvents = AMI_PumpEvents;
    device->CreateSDLWindow = AMI_CreateSDLWindow;
    device->DestroyWindow = AMI_DestroyWindow;
    device->CreateWindowFramebuffer = AMI_CreateWindowFramebuffer;
    device->UpdateWindowFramebuffer = AMI_UpdateWindowFramebuffer;
    device->DestroyWindowFramebuffer = AMI_DestroyWindowFramebuffer;
    device->free = AMI_DeleteDevice;
    return device;
}

/* DUMMY_bootstrap is the name SDL_video.c lists; the driver is called "amiga" */
VideoBootStrap DUMMY_bootstrap = {
    "amiga", "AmiWargus Picasso96 video driver",
    AMI_CreateDevice,
    NULL
};

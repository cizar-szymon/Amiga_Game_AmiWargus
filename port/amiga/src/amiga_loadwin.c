/*
 * AmiWargus: time stamps of the start and of the loading, and a small window on the Workbench that
 * shows the program is alive before its own screen opens.
 *
 * The engine opens its screen only after all scripts are read (the screen size comes from them);
 * that takes seconds in which nothing was to be seen after a double click on the icon
 * (user's report 27.11.2026). AMIW_Stamp() is called at the steps of the start (macro AMIW_T in
 * stratagus.cpp) and of the loading of a game (game.cpp): it prints the time since the program
 * start to the output (RAM:amiw-out.txt) and, until the screen is open, moves the bar in the window.
 */
#include <exec/types.h>
#include <dos/dos.h>
#include <intuition/intuition.h>
#include <intuition/screens.h>
#include <graphics/rastport.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <proto/intuition.h>
#include <proto/graphics.h>

#include <stdio.h>
#include <string.h>

#define WIN_W 340
#define WIN_H 64
#define START_STEPS 100 /* script files read before the screen opens (about 97 with the Wargus scripts) */

static struct Window *loadWin;
static int loadWinDone;   /* the screen is open: no window any more */
static int loadSteps;
static ULONG startMs;
static int startKnown;

static ULONG NowMs(void)
{
    struct DateStamp ds;
    DateStamp(&ds);
    return ((ULONG)ds.ds_Days * 1440UL + (ULONG)ds.ds_Minute) * 60000UL + (ULONG)ds.ds_Tick * 20UL;
}

/* the clock starts with the first constructors, before the C++ ones (libnix priority order) */
__attribute__((constructor(101))) static void AmiwClockStart(void)
{
    startMs = NowMs();
    startKnown = 1;
}

unsigned long AMIW_MsSinceStart(void)
{
    if (!startKnown) {
        AmiwClockStart();
    }
    return NowMs() - startMs;
}

static void LoadWindowDraw(const char *text)
{
    struct RastPort *rp = loadWin->RPort;
    const int x0 = loadWin->BorderLeft + 10, x1 = loadWin->Width - loadWin->BorderRight - 11;
    const int top = loadWin->BorderTop;
    const int by0 = top + 26, by1 = top + 36;
    int fill, len = (int)strlen(text);

    SetAPen(rp, 0);
    RectFill(rp, loadWin->BorderLeft, top, loadWin->Width - loadWin->BorderRight - 1, loadWin->Height - loadWin->BorderBottom - 1);
    SetAPen(rp, 1);
    if (len > 38) {
        len = 38;
    }
    Move(rp, x0, top + 8 + rp->TxBaseline);
    Text(rp, (CONST_STRPTR)text, len);
    Move(rp, x0, by0); Draw(rp, x1, by0); Draw(rp, x1, by1); Draw(rp, x0, by1); Draw(rp, x0, by0);
    fill = loadSteps > START_STEPS ? START_STEPS : loadSteps;
    if (fill > 0) {
        SetAPen(rp, 3);
        RectFill(rp, x0 + 2, by0 + 2, x0 + 2 + (x1 - x0 - 4) * fill / START_STEPS, by1 - 2);
    }
}

static void LoadWindowShow(const char *text)
{
    if (loadWinDone) {
        return;
    }
    if (!loadWin) {
        struct Screen *wb = LockPubScreen(NULL);
        if (!wb) {
            loadWinDone = 1;
            return;
        }
        loadWin = OpenWindowTags(NULL,
                                 WA_Left, (wb->Width - WIN_W) / 2, WA_Top, (wb->Height - WIN_H) / 2,
                                 WA_Width, WIN_W, WA_Height, WIN_H,
                                 WA_Title, (ULONG)"AmiWargus",
                                 WA_DragBar, TRUE, WA_DepthGadget, TRUE, WA_Activate, FALSE,
                                 WA_SmartRefresh, TRUE, WA_PubScreen, (ULONG)wb, TAG_DONE);
        UnlockPubScreen(NULL, wb);
        if (!loadWin) {
            loadWinDone = 1;
            return;
        }
    }
    LoadWindowDraw(text);
}

/* The game's own screen is open (port/amiga/sdl/amiga_video.c), or the program ends. */
void AMIW_LoadWindowClose(void)
{
    loadWinDone = 1;
    if (loadWin) {
        CloseWindow(loadWin);
        loadWin = NULL;
    }
}

__attribute__((destructor)) static void AmiwLoadWindowExit(void)
{
    AMIW_LoadWindowClose();
}

/* One step of the start or of the loading is reached. */
void AMIW_Stamp(const char *what)
{
    char line[64];

    printf("AmiWargus time: %6lu ms  %s\n", AMIW_MsSinceStart(), what);
    if (!loadWinDone) {
        snprintf(line, sizeof(line), "Loading... %d%%", loadSteps > START_STEPS ? 100 : loadSteps);
        LoadWindowShow(line);
    }
}

/* A script file is read: its time into the output, and the bar of the start window moves. */
void AMIW_StampQuiet(const char *what)
{
    printf("AmiWargus time: %6lu ms    %s\n", AMIW_MsSinceStart(), what);
    if (!loadWinDone) {
        char line[32];
        ++loadSteps;
        snprintf(line, sizeof(line), "Loading... %d%%", loadSteps > START_STEPS ? 100 : loadSteps);
        LoadWindowShow(line);
    }
}

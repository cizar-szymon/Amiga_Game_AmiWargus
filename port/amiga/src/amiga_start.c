/* AmiWargus: start-up pieces for AmigaOS (libnix). */
#include <stdlib.h>

/* Stack. libnix changes the stack only when swapstack.o is linked, and that happens only when
   something refers to __stkinit (PORTING_PLAN, OpenDUNE 29.10.2026). Without it a start from
   the icon runs on the icon's stack and overflows silently.
   Check: m68k-amigaos-nm stratagus.debug | grep ___stkinit */
unsigned long __stack = 1000000;
extern void __stkinit(void);
void (*const amiw_stackSwap)(void) = __stkinit;

const char amiw_version[] = "$VER: AmiWargus " AMIW_VERSION_STR " (" AMIW_DATE_STR ")"; /* port/amiga/VERSION */

/* libnix has no memalign(). The engine only defines aligned_malloc() on top of it and never
   calls it; blocks are released with free(), so plain malloc() is the only safe stand-in. */
void *memalign(size_t alignment, size_t size)
{
    (void)alignment;
    return malloc(size);
}

/* errno for the C++ library. The libstdc++ of this toolchain was built for a C library where errno
   is a function, "int *__errno(void)"; in libnix __errno is a variable (int *__errno). Linked as
   it is, every errno access inside libstdc++ (std::filesystem error paths and others) jumps into
   that variable and crashes: fs::exists() of a missing file hung an Amiga (26.11.2026).
   The build links a copy of libstdc++.a in which the undefined symbol ___errno is renamed to
   _amiw_errno_fn (tools/build_amiga_inner.sh), and this is that function. */
#include <errno.h>
int *amiw_errno_fn(void)
{
    return &errno;
}

/* Character classes for the C++ library. libstdc++ takes the address of _ctype_ as the table
   (index = character + 1, as in newlib); in libnix _ctype_ is a pointer to such a table, so
   libstdc++ read garbage: "stream >> word" split text at random places (26.11.2026).
   The renamed symbol (see amiw_errno_fn above) is this array, a copy of the libnix table made
   before the C++ static constructors run (libnix runs them at priority 123, its locale at 118). */
#include <ctype.h>
#include <string.h>
char amiw_ctype_tab[1 + 256];
__attribute__((constructor(101))) static void amiw_ctype_init(void)
{
    memcpy(amiw_ctype_tab, _ctype_, sizeof(amiw_ctype_tab));
}

/* stat() for the C++ library (std::filesystem). The engine asks fs::exists() about many candidate
   paths and expects "false" for all that are not there. libnix reports some of them with codes
   other than ENOENT (a path that runs through a file gave EPERM), which std::filesystem turns
   into an exception. For std::filesystem every failed stat is "no such file". */
#include <sys/stat.h>
int amiw_stat(const char *path, struct stat *st)
{
    const int r = stat(path, st);
    if (r != 0) {
        errno = ENOENT;
    }
    return r;
}

int amiw_lstat(const char *path, struct stat *st)
{
    const int r = lstat(path, st);
    if (r != 0) {
        errno = ENOENT;
    }
    return r;
}

/* Start from the Workbench icon. libnix calls main() with argc == 0 then. The game gets the same
   arguments as the test scripts give it: data in <program dir>/data, the player's files
   (preferences, saved games) in <program dir>/user; the screen size comes from the preferences. Full paths, not PROGDIR:, because the
   engine joins and compares paths. Everything the engine prints goes to RAM:amiw-out.txt: a write
   to stdout would make libnix open a console window on the Workbench (PORTING_PLAN, phase 3). */
#include <stdio.h>
#include <dos/dos.h>
#include <proto/dos.h>

static char amiwDataDir[300], amiwUserDir[300];
static char *amiwWbArgv[8];

void AMIW_WorkbenchArgs(int *argc, char ***argv)
{
    char dir[256];
    size_t n;

    if (*argc != 0) {
        return; /* started from a Shell: the arguments are there */
    }
    freopen("RAM:amiw-out.txt", "w", stdout);
    freopen("RAM:amiw-err.txt", "w", stderr);
    if (!NameFromLock(GetProgramDir(), (STRPTR)dir, sizeof(dir))) {
        strcpy(dir, "PROGDIR:");
    }
    n = strlen(dir);
    if (n > 0 && dir[n - 1] != ':' && dir[n - 1] != '/') {
        strcat(dir, "/");
    }
    snprintf(amiwDataDir, sizeof(amiwDataDir), "%sdata", dir);
    snprintf(amiwUserDir, sizeof(amiwUserDir), "%suser", dir);
    amiwWbArgv[0] = (char *)"AmiWargus";
    amiwWbArgv[1] = (char *)"-d";
    amiwWbArgv[2] = amiwDataDir;
    amiwWbArgv[3] = (char *)"-u";
    amiwWbArgv[4] = amiwUserDir;
    /* -W without a size: "-W 640x480" made the window (the RTG screen) 640x480 whatever size the
       player chose in the Video menu (800x600 showed a cut picture, 28.11.2026) */
    amiwWbArgv[5] = (char *)"-W";
    amiwWbArgv[6] = NULL;
    amiwWbArgv[7] = NULL;
    *argc = 6;
    *argv = amiwWbArgv;
}

/* A menu frame is drawn inside this area only (x, y, width, height; width 0: no limit).
   Set in UpdateDisplay (mainloop.cpp), used by guisan's SDL graphics. */
int AmiwGuiLimit[4];

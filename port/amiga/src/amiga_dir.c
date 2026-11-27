/*
 * AmiWargus: directory listing through dos.library.
 *
 * The engine lists directories with std::filesystem (map list, campaign list, saved games).
 * On the Amiga that gave empty lists - no map and no campaign could be chosen from the menus -
 * and the porting rules say not to use std::filesystem with Amiga paths at all (PORTING_PLAN.md).
 * ReadDataDirectory() in iolib.cpp calls this instead.
 */
#include <exec/types.h>
#include <exec/memory.h>
#include <dos/dos.h>
#include <proto/exec.h>
#include <proto/dos.h>

/* Calls entry(ctx, name, isDir) for everything in the directory. Returns 0 when it is no directory. */
int AMIW_ListDir(const char *dir, void (*entry)(void *ctx, const char *name, int isDir), void *ctx)
{
    BPTR lock;
    struct FileInfoBlock *fib;
    int ok = 0;

    lock = Lock((CONST_STRPTR)dir, ACCESS_READ);
    if (!lock) {
        return 0;
    }
    fib = (struct FileInfoBlock *)AllocDosObject(DOS_FIB, NULL);
    if (fib) {
        if (Examine(lock, fib) && fib->fib_DirEntryType > 0) {
            ok = 1;
            while (ExNext(lock, fib)) {
                entry(ctx, (const char *)fib->fib_FileName, fib->fib_DirEntryType > 0);
            }
        }
        FreeDosObject(DOS_FIB, fib);
    }
    UnLock(lock);
    return ok;
}

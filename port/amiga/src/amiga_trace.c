/* AmiWargus: start-up trace for finding crashes before or early in main().
   Every call appends one line to RAM:amiw-trace.txt with dos.library only (no stdio, no C++),
   and closes the file, so the line is there even when the machine dies right after it.
   Built in only with -DAMIW_TRACE (cmake -DAMIW_TRACE=ON). */
#ifdef AMIW_TRACE

#include <exec/types.h>
#include <dos/dos.h>
#include <proto/dos.h>
#include <proto/exec.h>
#include <string.h>

void amiw_trace(const char *text)
{
    BPTR f = Open((CONST_STRPTR)"RAM:amiw-trace.txt", MODE_READWRITE);
    if (f) {
        Seek(f, 0, OFFSET_END);
        Write(f, (APTR)text, strlen(text));
        Write(f, (APTR)"\n", 1);
        Close(f);
    }
}

/* libnix runs constructors by priority; these two mark the first and the last ones */
__attribute__((constructor(101))) static void amiw_trace_first(void)
{
    struct Task *t = FindTask(NULL);
    char line[64] = "ctor first, stack ";
    ULONG size = (ULONG)((char *)t->tc_SPUpper - (char *)t->tc_SPLower);
    char digits[12];
    int n = 0;
    do { digits[n++] = (char)('0' + size % 10); size /= 10; } while (size);
    {
        int len = (int)strlen(line);
        while (n) line[len++] = digits[--n];
        line[len] = 0;
    }
    amiw_trace(line);
}

__attribute__((constructor(65000))) static void amiw_trace_last(void)
{
    amiw_trace("ctor last");
}

/* Runs every remaining C++ static constructor itself, writing its address before the call, so the
   last line of the trace names the one that hangs. libnix (__initcpp) walks __CTOR_LIST__ from the
   end to the start; the entries before this function in the array are the ones still to run.
   Addresses are printed as offsets from amiw_trace(); with "nm stratagus.debug":
   address = offset + address of _amiw_trace. */
typedef void (*amiw_ctor)(void);
extern amiw_ctor __CTOR_LIST__[];
static void amiw_noop(void) {}

static void amiw_hex(char *out, ULONG v)
{
    int i;
    for (i = 7; i >= 0; --i) {
        out[i] = "0123456789abcdef"[v & 15];
        v >>= 4;
    }
    out[8] = 0;
}

__attribute__((constructor(65001))) static void amiw_trace_ctors(void)
{
    int self = 0, i;
    char line[32] = "ctor +";
    for (i = 1; __CTOR_LIST__[i]; ++i) {
        if (__CTOR_LIST__[i] == amiw_trace_ctors) {
            self = i;
        }
    }
    for (i = self - 1; i >= 1; --i) {
        amiw_hex(line + 6, (ULONG)__CTOR_LIST__[i] - (ULONG)amiw_trace);
        amiw_trace(line);
        __CTOR_LIST__[i]();
        __CTOR_LIST__[i] = amiw_noop;
    }
    amiw_trace("ctors all done");
}

/* stderr of the traced build goes to RAM:amiw-err.txt (the AmigaOS 3 shell cannot redirect it) */
#include <stdio.h>
__attribute__((constructor(65002))) static void amiw_trace_stderr(void)
{
    if (freopen("RAM:amiw-err.txt", "w", stderr)) {
        setvbuf(stderr, NULL, _IONBF, 0);
    }
}

__attribute__((destructor(101))) static void amiw_trace_exit(void)
{
    amiw_trace("destructors done");
}

#else
void amiw_trace(const char *text) { (void)text; }
#endif

/* AmiWargus: sampling profiler, from the Diablo port (Diablo/port/sdl/src/msdl_prof.c, there from
   Dune Legacy). On when the variable AMIW_PROFILE is set (Set or SetEnv). A vertical-blank interrupt server looks at the exception
   frame the CPU pushed when the interrupt came in; when it interrupted the game task in user mode,
   its PC (as an offset into the code hunk) is counted. At exit the offsets go to RAM:amiw-prof.txt;
   tools/prof.sh maps them to functions with the linker map of the same build.

   Format 0 frame of a level 3 autovector interrupt on the 68020-68060:
   SR (word), PC (long), format/vector word 0x006C. */
#include <exec/types.h>
#include <exec/interrupts.h>
#include <exec/execbase.h>
#include <hardware/intbits.h>
#include <proto/exec.h>
#include <proto/dos.h>

#include <stdio.h>
#include <stdlib.h>


extern struct ExecBase *SysBase;
extern char _stext[];            /* start of the code hunk (__stext) */

#define MAX_SAMPLES 200000
#define CODE_MAX    0x01000000UL

static ULONG *samples;
static volatile ULONG nsamples, nother, nmiss, nnoframe;
#define MAX_MISSED 50000
static ULONG *missed;
static struct Task *game_task;
static struct Interrupt prof_int;
static int prof_on, prof_checked;

void amiw_prof_sample(UWORD *sp);
void amiw_prof_server(void);

__asm__(
    "    .globl _amiw_prof_server\n"
    "_amiw_prof_server:\n"
    "    move.l  sp,d0\n"
    "    movem.l d2-d7/a2-a6,-(sp)\n"
    "    move.l  d0,-(sp)\n"
    "    jsr     _amiw_prof_sample\n"
    "    addq.l  #4,sp\n"
    "    movem.l (sp)+,d2-d7/a2-a6\n"
    "    moveq   #0,d0\n"
    "    rts\n");

void amiw_prof_sample(UWORD *sp)
{
    int i;
    if (SysBase->ThisTask != game_task) {
        nother++;
        return;
    }
    for (i = 0; i < 160; i++) {
        if (sp[i + 3] == 0x006C && (sp[i] & 0x2000) == 0) {
            ULONG pc = ((ULONG)sp[i + 1] << 16) | sp[i + 2];
            ULONG off = pc - (ULONG)_stext;
            if (off < CODE_MAX && nsamples < MAX_SAMPLES) samples[nsamples++] = off;
            else {
                if (nmiss < MAX_MISSED && missed != NULL) missed[nmiss] = pc;
                nmiss++;
            }
            return;
        }
    }
    /* no user-mode frame: the task was in supervisor mode (an OS call) */
    nnoframe++;
}

static void prof_stop(void)
{
    FILE *f;
    ULONG i;
    if (!prof_on) return;
    RemIntServer(INTB_VERTB, &prof_int);
    prof_on = 0;
    f = fopen("RAM:amiw-prof.txt", "w");
    if (f != NULL) {
        fprintf(f, "# samples %lu, other tasks %lu, missed %lu\n", (unsigned long)nsamples, (unsigned long)nother,
                (unsigned long)nmiss);
        for (i = 0; i < nsamples; i++) fprintf(f, "%lx\n", (unsigned long)samples[i]);
        fprintf(f, "# outside the game code (absolute PCs), %lu without a user-mode frame\n", (unsigned long)nnoframe);
        for (i = 0; i < nmiss && i < MAX_MISSED && missed != NULL; i++) fprintf(f, "m %lx\n", (unsigned long)missed[i]);
        fclose(f);
    }
}

static void prof_begin(void)
{
    static int registered;
    if (samples == NULL) samples = (ULONG *)malloc(MAX_SAMPLES * sizeof(ULONG));
    if (missed == NULL) missed = (ULONG *)malloc(MAX_MISSED * sizeof(ULONG));
    if (samples == NULL) return;
    nsamples = nother = nmiss = nnoframe = 0;
    game_task = FindTask(NULL);
    prof_int.is_Node.ln_Type = NT_INTERRUPT;
    prof_int.is_Node.ln_Pri = 127;
    prof_int.is_Node.ln_Name = (char *)"AmiWargus profiler";
    prof_int.is_Data = NULL;
    prof_int.is_Code = (void (*)(void))amiw_prof_server;
    AddIntServer(INTB_VERTB, &prof_int);
    prof_on = 1;
    if (!registered) {
        registered = 1;
        atexit(prof_stop);
    }
}

void amiw_prof_on(void) { if (!prof_on) prof_begin(); }
/* how many samples there are so far (in the game code / outside): to find the samples of one stretch of time */
unsigned long amiw_prof_count(void) { return nsamples; }
unsigned long amiw_prof_missed(void) { return nmiss; }
void amiw_prof_off(void) { prof_stop(); }

/* starts with the program, after the C++ static constructors of libstdc++ are safe to ignore */
__attribute__((constructor(65100))) static void amiw_prof_check_env(void)
{
    if (!prof_checked) {
        prof_checked = 1;
        /* dos.library GetVar(), not getenv(): libnix fills its environment (priority 126) after the
           constructors run (123), and GetVar() also sees SetEnv variables */
        char buf[8];
        if (GetVar((CONST_STRPTR)"AMIW_PROFILE", (STRPTR)buf, sizeof(buf), 0) >= 0) prof_begin();
    }
}

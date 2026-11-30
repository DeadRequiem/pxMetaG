// A pad the script plays: the 's' option's pad values, each held in pad_fixed for its frame count with GM_GameStatus
// bit 30 set (so the pads read it); it ends at "kill" or after the last pair, running 'p'.
#include "sdk.h"
#include "actor.h"
#include "pad.h"
#include "control.h"
#include "gcl.h"

typedef struct {
    actor head;
    int name;
    short value;
    short count;
    unsigned char *args;                // the next pair, 0 after the last
    int proc;
} pad_script_work;

extern int GM_GameStatus;
// In each stage's data:
extern char pad_file[];                 // "pad.c"

// The next pair: 1, or 0 when there is none.
int pad_script_next(pad_script_work *work)
{
    GCL_SetArgTop(work->args);
    if (work->args == 0 || parse_next() == 0) {
        return 0;
    }
    work->value = parse_int(parse_next());
    work->count = parse_int(parse_next());
    work->args = parse_next();
    return 1;
}

void pad_script_act(pad_script_work *work)
{
    if (GM_CheckMessage(work, work->name, 0x3223)) {     // "kill"
        GV_DestroyActor(&work->head);
        return;
    }
    if (work->count <= 0 && !pad_script_next(work)) {
        GV_DestroyActor(&work->head);
    }
    work->count--;
    GM_GameStatus |= 0x40000000;
    pad_fixed.pad[0] = work->value;
}

void pad_script_die(pad_script_work *work)
{
    pad_fixed.pad[0] = 0;
    GM_GameStatus &= ~0x40000000;
    if (work->proc > 0) {
        GCL_ExecProc(work->proc, 0);
    }
}

void *pad_script_new(int name)
{
    pad_script_work *work;
    unsigned char *args;

    work = actor_new(5, sizeof(pad_script_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)pad_script_act, (actor_routine)pad_script_die, pad_file);
        args = GCL_GetOption('s');
        if (!args) {
            GV_DestroyActor(&work->head);
        }
        work->args = args;
        work->count = 0;
        work->name = name;
        if (GCL_GetOption('p')) {
            work->proc = parse_next_int();
        } else {
            work->proc = -1;
        }
    }
    return work;
}

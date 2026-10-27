// A speaker's mouth moved while they talk; and an actor that waits a number of frames, then runs a script
// procedure or block with its arguments, and goes.
#include "sdk.h"
#include "actor.h"
#include "gcl.h"
#include "util.h"
#include "delay.h"
#include "jimctrl.h"

typedef struct {
    actor head;
    int proc;                           // a procedure, or a block's address (negative as an int)
    script_args args;
    int time;                           // frames left
    int keep;                           // if 0, dropped unrun while gamed_over_state is set
    int values[8];                      // the arguments, copied
} delay_work;

extern int gamed_over_state;

// A speaker's mouth (rot, a joint's turn) for a name_code: opened wide at level 1, half at level 2, closed
// otherwise; vz a random sideways move each time it gets there, settling back to 0.
void talk_mouth(int name, SVECTOR *rot)
{
    int level;

    level = jimctrl_get(name) & 0xFF;
    if (level == 1) {
        rot->vx += 32;
        if (rot->vx >= 128) {
            rot->vx = 128;
            if (rot->vz == 0) {
                rot->vz = rand_around(32);
            }
        }
    } else if (level == 2) {
        if (rot->vx < 64) {
            rot->vx += 16;
            if (rot->vx >= 64) {
                rot->vx = 64;
                if (rot->vz == 0) {
                    rot->vz = rand_around(16);
                }
            }
        } else {
            rot->vx -= 16;
            if (rot->vx <= 64) {
                rot->vx = 64;
                if (rot->vz == 0) {
                    rot->vz = rand_around(16);
                }
            }
        }
    } else if (rot->vx > 0) {
        rot->vx -= 8;
    }
    if (rot->vz != 0) {
        if (rot->vz > 0) {
            rot->vz -= 8;
            if (rot->vz < 0) {
                rot->vz = 0;
            }
        } else {
            rot->vz += 8;
            if (rot->vz > 0) {
                rot->vz = 0;
            }
        }
    }
}

// A block and a procedure are told apart by sign: on the PS1 an address is negative as an int (docs/open-items.md).
void delay_act(delay_work *work)
{
    if (work->keep == 0 && gamed_over_state != 0) {
        GV_DestroyActor(&work->head);
        return;
    }
    if (--work->time > 0) {
        return;
    }
    if (work->proc < 0) {
        GCL_ExecBlock((unsigned char *)work->proc, &work->args);
    } else {
        GCL_ExecProc(work->proc, &work->args);
    }
    GV_DestroyActor(&work->head);
}

// A negative time keeps it running even while gamed_over_state is set.
void *delay_new(int proc, script_args *args, int time)
{
    delay_work *work;
    int *src, *dst;
    int n;

    work = actor_new(6, sizeof(delay_work));
    if (work) {
        if (args == 0) {
            work->args.argc = 0;
        } else {
            unsigned short count;
            int *values = work->values;

            src = args->argv;
            work->args.argv = values;
            count = args->argc;
            work->args.argc = count;
            dst = values;
            for (n = count; n > 0; n--) {
                *dst++ = *src++;
            }
        }
        if (time < 0) {
            work->keep = 1;
            time = -time;
        } else {
            work->keep = 0;
        }
        work->time = time;
        work->proc = proc;
        actor_set_routines(&work->head, (actor_routine)delay_act, 0, "delay.c");
    }
    return work;
}

// The codec opened by script on the memory card screens: frequency 1, the load screen (abst), or 2, the save screen
// (rank), with an actor that keeps the play time at 0 until the stage changes.
#include "sdk.h"
#include "actor.h"
#include "gamed.h"
#include "gcl.h"
#include "radio.h"

extern int gamed_play_ticks;            // gamed.c's
// In each stage's data:
extern char mload_file[];               // "mload.c"

void *mload_call(void)
{
    int proc;
    unsigned char *p;

    proc = parse_next_int();
    p = parse_next();
    radio_call_now(proc, (int)p, 1);
    return p;
}

void mload_act(actor *work)
{
    gamed_play_ticks = 0;
    if (gamed_stage_request) {
        GV_DestroyActor(work);
    }
}

void *mload_new(void)
{
    actor *work;
    int proc;

    proc = parse_next_int();
    radio_call_now(proc, (int)parse_next(), 2);
    work = actor_new(1, sizeof(actor));
    if (work) {
        actor_set_routines(work, mload_act, 0, mload_file);
    }
    return work;
}

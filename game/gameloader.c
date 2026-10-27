// The stage loader: an actor that reads the next stage from the disc and removes itself when it is in.
// The executable calls this file loader.c, the name our graphics loader's file already has.
#include "sdk.h"
#include "actor.h"
#include "display.h"
#include "error.h"
#include "fs.h"
#include "gameloader.h"
#include "gamed.h"

extern int gamed_load_state;            // gamed.c's
extern int gamed_motor_level;           // gamed.c's

typedef struct {
    actor head;
    cdstage_load *load;
    int mode;                           // gamed_stage_request's low four bits
    int busy;                           // 1 while the stage is read
    int frames;
} loader_work;

// Mode 3 narrows the picture every other two frames and shakes the pad.
void loader_act(loader_work *w)
{
    int frames;

    frames = ++w->frames;
    switch (w->mode) {
    case 2:
        break;
    case 3:
        display_narrow(frames & 2);
        gamed_motor_level = 100;
        break;
    }
    if (w->busy) {
        if (!FS_LoadStageSync(w->load)) {
            w->busy = 0;
        }
    } else {
        GV_DestroyActor(&w->head);
    }
}

void LoadEnd(loader_work *w)
{
    printf("LoadEnd\n");
    FS_LoadStageComplete(w->load);
    gamed_load_state = -1;
}

void *LoadReq(char *name)
{
    loader_work *w;

    w = actor_new(2, sizeof(loader_work));
    if (!w) {
        assertion_failed("loader.c", 99);
    }
    printf("LoadReq\n");
    w->load = FS_LoadStageRequest(name);
    if (!w->load) {
        printf("NOT FOUND STAGE %s\n", name);
        *(int *)1 = 0;
    }
    actor_set_routines(&w->head, (actor_routine)loader_act, (actor_routine)LoadEnd, "loader.c");
    w->busy = 1;
    gamed_load_state = 0;
    w->mode = gamed_stage_request & 0xF;
    return w;
}

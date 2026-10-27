// The gas mask's view (0x80065848-0x80065998): sight.c's view 4867 while gmsight_on is set, and a breath every
// 45 frames.

#include "sdk.h"
#include "actor.h"
#include "control.h"
#include "object.h"
#include "gamed.h"
#include "sound.h"
#include "sight.h"

typedef struct {
    actor head;
    int count;                          // frames to the next breath
} gmsight_work;

extern short gmsight_on;                // sight.c's view shows while it is set

void gmsight_act(gmsight_work *work)
{
    if (sight_view != 4867) {
        sight_new(4867, 4867, &gmsight_on, 1, 0);
    }
    if (++work->count == 45 && !(gamed_flags & 0x4000000)) {
        sound_play_with(0, 63, 114);
        work->count = 0;
    }
}

void gmsight_die(gmsight_work *work)
{
    gmsight_on = 0;
}

int gmsight_init(gmsight_work *work, gm_object *body, int part)
{
    gmsight_on = 1;
    work->count = 0;
    return 0;
}

// Level 6. gasmask_act makes it, passing nothing (the original's call).
void *gmsight_new(control *ctrl, gm_object *body, int part)
{
    gmsight_work *work;

    gmsight_on = 0;
    work = actor_new(6, sizeof(gmsight_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)gmsight_act, (actor_routine)gmsight_die, "gmsight.c");
        if (gmsight_init(work, body, part) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}

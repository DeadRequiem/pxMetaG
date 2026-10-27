// The goggles' view keeper (0x8007A1BC-0x8007A340): in the first-person view (camera_cam.mode not 0), from its
// 8th frame there, gglsight.c's actor; none with the Stinger or the PSG1 in hand (weapons 4 and 9), a guided missile or
// gamed_flags 0x4000000.

#include "sdk.h"
#include "actor.h"
#include "camera.h"
#include "gcl.h"
#include "rmissile.h"
#include "gamed.h"
#include "gglmng.h"
#include "gglsight.h"

typedef struct {
    actor head;
    int item;                           // 5 the goggles, 6 goggleir.c's: given to gglsight.c's maker
    int frames;                         // in the first-person view
    actor *sight;                       // gglsight.c's
} gglmng_work;

void gglmng_act(gglmng_work *work)
{
    if (camera_cam.mode != 0) {
        if (D_800B7534.weapon == 4 || D_800B7534.weapon == 9 || rmissile.guided == 1 || (gamed_flags & 0x4000000)) {
            work->frames = 0;
            if (work->sight) {
                actor_destroy_listed(work->sight);
                work->sight = 0;
            }
        } else if (++work->frames == 8) {
            work->sight = gglsight_new(work->item);
        }
    } else {
        if (work->sight) {
            actor_destroy_listed(work->sight);
            work->sight = 0;
        }
        work->frames = 0;
    }
}

void gglmng_die(gglmng_work *work)
{
    if (work->sight) {
        actor_destroy_listed(work->sight);
    }
}

// Level 7.
actor *gglmng_new(int item)
{
    gglmng_work *work;

    work = actor_new(7, sizeof(gglmng_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)gglmng_act, (actor_routine)gglmng_die, "gglmng.c");
        work->item = item;
        work->frames = 0;
        work->sight = 0;
    }
    return &work->head;
}

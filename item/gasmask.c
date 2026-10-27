// The gas mask (0x80062B4C-0x80062E60): its model on a part of the player's body, shown and hidden with the body;
// in the first-person view, after 8 frames, gmsight.c's actor (the mask's view).

#include "sdk.h"
#include "actor.h"
#include "control.h"
#include "object.h"
#include "dg.h"
#include "bound.h"
#include "camera.h"
#include "gcl.h"
#include "util.h"
#include "itemutil.h"
#include "rmissile.h"

typedef struct {
    actor head;
    gm_object obj;                      // the mask
    control *ctrl;
    gm_object *body;
    int part;                           // the body's part it is on
    int frames;                         // frames in the first-person view
    actor *sight;                       // gmsight.c's actor, or 0
    short f58;
    short saved[2];                     // the body's part 6's polygon count and depth offset, as they were
} gasmask_work;


// gmsight.c's maker, called with nothing though it takes three (the original's call), so not prototyped.
void *gmsight_new();

void gasmask_act(gasmask_work *work)
{
    GM_CurrentMap = work->ctrl->map->bits;
    work->obj.objs->groups = dg_shown_groups;
    if (work->body->objs->flags & 0x80) {
        work->obj.objs->flags |= 0x80;
    } else {
        work->obj.objs->flags &= ~0x80;
    }
    if (camera_cam.mode != 0 && (work->body->objs->flags & 0x80) && var_link[14] != 4 && var_link[14] != 9 &&
        rmissile.guided != 1) {
        if (++work->frames > 8 && !work->sight) {
            work->sight = gmsight_new();
        }
    } else {
        work->frames = 0;
        if (work->sight) {
            actor_destroy_listed(work->sight);
            work->sight = 0;
        }
    }
}

void gasmask_die(gasmask_work *work)
{
    GM_FreeObject(&work->obj);
    itemutil_part6_restore(work->body, &work->saved[0], &work->saved[1]);
    if (work->sight) {
        actor_destroy_listed(work->sight);
    }
}

int gasmask_init(gasmask_work *work, gm_object *body, int part)
{
    gm_object *obj;

    work->body = body;
    work->part = part;
    work->frames = 0;
    obj = &work->obj;
    object_init(obj, name_code("gas_mask"), 109, 0);
    if (!work->obj.objs) {
        return -1;
    }
    GM_ConfigObjectRoot(obj, body, part);
    GM_ConfigObjectLight(obj, body->light);
    itemutil_part6_set(body, &work->saved[0], &work->saved[1]);
    work->sight = 0;
    return 0;
}

// Level 6. Made through the items' table (part 6).
void *gasmask_new(control *ctrl, gm_object *body, int part)
{
    gasmask_work *work;

    work = actor_new(6, sizeof(gasmask_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)gasmask_act, (actor_routine)gasmask_die, "gasmask.c");
        if (gasmask_init(work, body, part) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        work->ctrl = ctrl;
    }
    return work;
}

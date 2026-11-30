// A chair (model "isu", s08b and s08br) that a shot knocks over: it spins at random and tips onto a side, bounces
// on the floor until it settles, sliding to a stop; 'e''s procedure runs as it is hit.
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "object.h"
#include "target.h"
#include "control.h"
#include "light.h"
#include "geom.h"
#include "sound.h"
#include "error.h"
#include "gcl.h"
#include "util.h"
#include "stageutil.h"

typedef struct {
    actor head;
    control ctrl;
    gm_object_full obj;
    MATRIX light[2];
    target *target;
    int falling;                        // 1 from a hit until it settles
    int f1C8;                           // -1 (not read by this file)
    int airborne;                       // 1 this frame while off the floor
    int b;                              // 'b' (not read by this file)
    int f;                              // 'f': bit 0 gives the target class 12, else 4
    SVECTOR corners[8];                 // the model's box
    int proc;                           // 'e': run when hit (0 none)
} chair_work;

extern SVECTOR zero_vector;
// In each stage's data:
extern unsigned char chair_model[];     // "isu"
extern char chair_file[];               // "chair.c"

// proc run with v's vy and vz; argc says 3, and the third is never set.
void chair_exec(int proc, SVECTOR *v)
{
    script_args args;
    int vals[3];

    if (proc) {
        args.argc = 3;
        args.argv = vals;
        vals[0] = v->vy;
        vals[1] = v->vz;
        GCL_ExecProc(proc, &args);
    }
}

// How far below its place the box's lowest corner lies, turned by the matrix set.
int chair_lowest(chair_work *work)
{
    SVECTOR *v;
    int low;
    int i;

    v = (SVECTOR *)getScratchAddr(0);
    geom_rotate(work->corners, (SVECTOR *)getScratchAddr(0), 8);
    low = 0;
    for (i = 8; i > 0; i--) {
        if (v->vy < low) {
            low = v->vy;
        }
        v++;
    }
    return -low;
}

void chair_act(chair_work *work)
{
    SVECTOR v;
    control *ctrl;
    target *t;

    t = work->target;
    work->airborne = 0;
    ctrl = &work->ctrl;
    if (t->damaged & 4) {
        if (!work->falling) {
            work->falling = 1;
            if (work->ctrl.turn.vz == 0) {
                work->ctrl.turn.vy += rand_around(256);
                v.vx = 0;
                v.vy = work->ctrl.turn.vy;
                if (rand_below(2)) {
                    work->ctrl.turn.vz = rand_around(128) + 724;
                    v.vz = 1024;
                } else {
                    work->ctrl.turn.vz = rand_around(128) + 3372;
                    v.vz = 3072;
                }
            } else {
                work->ctrl.turn.vy += rand_around(128);
                v.vx = 0;
                v.vy = work->ctrl.turn.vy;
                if (work->ctrl.turn.vz < 2048) {
                    work->ctrl.turn.vz = rand_around(256) + 1024;
                    v.vz = 1024;
                } else {
                    work->ctrl.turn.vz = rand_around(256) + 3072;
                    v.vz = 3072;
                }
            }
            if (work->proc) {
                chair_exec(work->proc, &v);
            }
            ctrl->step.vy = 128;
        }
    }
    if (work->falling) {
        if (ctrl->level_hit) {
            ctrl->level_hit = 0;
            ctrl->step.vy = -ctrl->step.vy / 2;
            sound_play_at(&ctrl->pos, 61);
            if (ctrl->step.vy < 32) {
                work->falling = 0;
                ctrl->step.vy = 0;
                if (ctrl->turn.vz < 2048) {
                    ctrl->turn.vz = 1024;
                } else {
                    ctrl->turn.vz = 3072;
                }
            } else if (ctrl->turn.vz < 2048) {
                ctrl->turn.vz = (1024 - ctrl->turn.vz) / 2 + 1024;
            } else {
                ctrl->turn.vz = (3072 - ctrl->turn.vz) / 2 + 3072;
            }
        } else {
            ctrl->step.vy -= 16;
            work->airborne |= 1;
        }
        ctrl->step.vx -= ctrl->step.vx / 4;
        ctrl->step.vz -= ctrl->step.vz / 4;
    }
    if (!work->airborne) {
        GM_ConfigControlHazard(ctrl, -1, 0, -1);
    } else {
        GM_ConfigControlHazard(ctrl, 100, 500, 500);
        geom_set_matrix(&work->obj.head.objs->world);
        ctrl->height = chair_lowest(work);
    }
    GM_ActControl(ctrl);
    object_act(&work->obj.head);
    light_get_matrix(&work->ctrl.pos, work->light);
    t->damaged &= ~0xC;
    GM_MoveTarget(t, &work->ctrl.pos);
    GM_PushTarget(t);
}

void chair_die(chair_work *work)
{
    control_free(&work->ctrl);
    GM_FreeObject(&work->obj.head);
    GM_FreeTarget(work->target);
}

void chair_init_target(chair_work *work)
{
    SVECTOR size;
    SVECTOR push;
    target *t;

    size.vx = 500;
    size.vy = 500;
    size.vz = 500;
    push = zero_vector;
    t = target_alloc();
    work->target = t;
    if (!t) {
        assertion_failed(chair_file, 232);
    }
    if (work->f & 1) {
        target_set(t, 12, 0, &size);
    } else {
        target_set(t, 4, 0, &size);
    }
    target_set_weapon(t, 1, -1, 0, 60, &push);
}

int chair_init(chair_work *work, int name, int map)
{
    control *ctrl;
    dg_model *model;
    int i;

    ctrl = &work->ctrl;
    if (InitControl(ctrl, name, map) < 0) {
        return -1;
    }
    GM_ConfigControlHazard(ctrl, 100, 500, 500);
    GM_ConfigControlInterp(ctrl, 0);
    GM_ConfigControlString(ctrl, GCL_GetOption('p'), GCL_GetOption('d'));
    ctrl->step = zero_vector;
    work->b = option_int0('b');
    work->proc = option_int0('e');
    work->f = option_int0('f');
    GM_InitObject(&work->obj, name_code(chair_model), 45, 0);
    GM_ConfigObjectJoint(&work->obj.head);
    GM_ConfigObjectLight(&work->obj.head, work->light);
    GM_ConfigObjectStep(&work->obj.head, &ctrl->step);
    model = work->obj.head.objs->model;
    for (i = 0; i < 8; i++) {
        if (i & 1) {
            work->corners[i].vx = model->box[3];
        } else {
            work->corners[i].vx = model->box[0];
        }
        if (i & 2) {
            work->corners[i].vy = model->box[4];
        } else {
            work->corners[i].vy = model->box[1];
        }
        if (i & 4) {
            work->corners[i].vz = model->box[5];
        } else {
            work->corners[i].vz = model->box[2];
        }
    }
    geom_place(&ctrl->pos, &ctrl->rot);
    ctrl->height = chair_lowest(work);
    ctrl->step.vy = -1000;
    GM_ActControl(ctrl);
    chair_init_target(work);
    return 0;
}

void *chair_new(int name, int map)
{
    chair_work *work;

    work = actor_new(5, sizeof(chair_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)chair_act, (actor_routine)chair_die, chair_file);
        if (chair_init(work, name, map) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        work->f1C8 = -1;
        work->falling = 0;
        work->airborne = 0;
    }
    return work;
}

// A monitor (s08b and s08br): the "nanao" model turned a quarter ("nanao_d", broken, with 'b'); a weapon's hit
// breaks it: the broken model, sound 60, sparks, a tilt, a hop bouncing back to its height, and 'e'.
#include "sdk.h"
#include "actor.h"
#include "control.h"
#include "object.h"
#include "target.h"
#include "light.h"
#include "geom.h"
#include "prim.h"
#include "sound.h"
#include "gcl.h"
#include "util.h"
#include "error.h"
#include "stageutil.h"
#include "brksmoke.h"

typedef struct {
    actor head;
    control control;
    gm_object_full object;
    MATRIX light[2];
    target *target;
    int falling;
    int broken;
    int in_air;                         // set each frame it is above the floor
    int floor;                          // the height it was put at
    int proc;
} monitor1_work;

extern SVECTOR zero_vector;
// In each stage's data:
extern unsigned char monitor1_broken_model[];  // "nanao_d"
extern unsigned char monitor1_model[];  // "nanao"
extern char monitor1_file[];            // "monitor1.c"

void *spark2_new(MATRIX *m);
int GM_PushTarget(target *self);

void monitor1_act(monitor1_work *work)
{
    MATRIX m;
    SVECTOR v;
    SVECTOR pos;
    control *ctrl;
    gm_object_full *obj;
    target *t;
    int sparks;

    sparks = 0;
    m = prim_identity;
    ctrl = &work->control;
    t = work->target;
    work->in_air = 0;
    light_get_matrix(&ctrl->pos, work->light);
    if ((t->damaged & 4) && t->life != 255 && !work->broken) {
        work->falling = 1;
        work->broken = 1;
        t->life = 255;
        t->damaged &= ~4;
        sound_play_at(&ctrl->pos, 60);
        obj = &work->object;
        GM_FreeObject(&obj->head);
        GM_InitObject(obj, name_code(monitor1_broken_model), 29, 0);
        GM_ConfigObjectJoint(&obj->head);
        GM_ConfigObjectLight(&obj->head, work->light);
        GM_ConfigObjectStep(&obj->head, &ctrl->step);
        ctrl->rot.vz = -rand_below(128) - 128;
        ctrl->step.vy = 32;
        v.vy = ctrl->rot.vy - 1024;
        v.vz = 0;
        v.vx = ctrl->rot.vz;
        m.t[0] = ctrl->pos.vx;
        m.t[1] = ctrl->pos.vy;
        m.t[2] = ctrl->pos.vz;
        RotMatrixYXZ(&v, &m);
        sparks = 1;
        if (work->proc) {
            GCL_ExecProc(work->proc, 0);
        }
    }
    if (work->falling) {
        if (ctrl->pos.vy < work->floor) {
            ctrl->step.vy = -ctrl->step.vy / 4;
            ctrl->pos.vy = work->floor;
            if (ctrl->step.vy < 16) {
                work->falling = 0;
                ctrl->step.vy = 0;
                ctrl->pos.vy = work->floor;
                ctrl->rot.vx = 0;
            }
        } else {
            ctrl->step.vy -= 16;
            work->in_air |= 1;
        }
    }
    if (!work->in_air) {
        GM_ConfigControlHazard(ctrl, -1, 0, -1);
    } else {
        GM_ConfigControlHazard(ctrl, -1, -2, -1);
    }
    GM_ActControl(ctrl);
    object_act(&work->object.head);
    if (sparks) {
        spark2_new(&m);
        v.vx = 0;
        v.vy = 0;
        v.vz = 350;
        geom_set_matrix(&m);
        geom_transform(&v, &pos, 1);
        brksmoke_at(&pos);
    }
    GM_MoveTarget(t, &work->control.pos);
    GM_PushTarget(t);
}

void monitor1_die(monitor1_work *work)
{
    control_free(&work->control);
    GM_FreeObject(&work->object.head);
    GM_FreeTarget(work->target);
}

void monitor1_make_target(monitor1_work *work)
{
    SVECTOR size;
    SVECTOR zero;
    target *t;

    size.vx = 300;
    size.vy = 400;
    size.vz = 300;
    zero = zero_vector;
    work->target = t = target_alloc();
    if (!t) {
        assertion_failed(monitor1_file, 214);
    }
    target_set(t, 20, 0, &size);
    target_set_weapon(t, 1, -1, 255, 0, &zero);
}

// 'p' and 'd' the place and turn, 'e' a procedure run when it breaks, 'b' broken from the start.
int monitor1_init(monitor1_work *work, int name, int map)
{
    control *ctrl;
    gm_object_full *obj;
    unsigned char *pos;

    ctrl = &work->control;
    if (InitControl(ctrl, name, map) < 0) {
        return -1;
    }
    GM_ConfigControlHazard(ctrl, -1, -2, -1);
    GM_ConfigControlInterp(ctrl, 0);
    pos = GCL_GetOption('p');
    GM_ConfigControlString(ctrl, pos, GCL_GetOption('d'));
    ctrl->step = zero_vector;
    work->proc = option_int0('e');
    work->broken = option_int0('b');
    obj = &work->object;
    ctrl->rot.vy += 1024;
    ctrl->turn.vy += 1024;
    if (!work->broken) {
        GM_InitObject(obj, name_code(monitor1_model), 29, 0);
    } else {
        GM_InitObject(obj, name_code(monitor1_broken_model), 29, 0);
    }
    GM_ConfigObjectJoint(&obj->head);
    GM_ConfigObjectLight(&obj->head, work->light);
    GM_ConfigObjectStep(&obj->head, &work->control.step);
    monitor1_make_target(work);
    return 0;
}

void *monitor1_new(int name, int map)
{
    monitor1_work *work;

    work = actor_new(5, sizeof(monitor1_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)monitor1_act, (actor_routine)monitor1_die, monitor1_file);
        if (monitor1_init(work, name, map) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        work->falling = 0;
        work->in_air = 0;
        work->floor = work->control.pos.vy;
    }
    return work;
}

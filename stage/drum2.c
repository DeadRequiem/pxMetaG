// An exploding drum (s17a and s17ar): a hit taking its life (20) below 0, one of kind 2, a push (bit 8) or message
// 0xC39B (word not found) blows it up: two blasts in its space, each with smoke and fire at height 0, and 'e' runs.
#include "sdk.h"
#include "actor.h"
#include "control.h"
#include "object.h"
#include "target.h"
#include "pshade.h"
#include "geom.h"
#include "blast.h"
#include "gcl.h"
#include "error.h"
#include "stageutil.h"
#include "drumsmke.h"
#include "drumfire.h"

typedef struct {
    actor head;
    int map;
    control control;
    gm_object_full object;
    char unknown_184[0x1C4 - 0x184];
    SVECTOR size;                       // a quarter of the box
    target *target;
    char unknown_1D0[0x1F4 - 0x1D0];
    int f1F4;                           // f1F4 to f204: not read in this file
    int f1F8;
    int f1FC;
    int y;                              // the height given
    int f204;                           // 'r' (500 unless given)
    SVECTOR min;                        // the model's box over all its parts
    SVECTOR max;
    int proc;
} drum2_work;

extern SVECTOR zero_vector;
// In each stage's data:
extern SVECTOR drum2_blasts[2];         // -875, 1000, 0 and 875, 1000, 0
extern char drum2_file[];               // "drum2.c"

int GM_PushTarget(target *self);

void drum2_box(dg_kmd *kmd, SVECTOR *min, SVECTOR *max)
{
    dg_model *part;
    int min_x;
    int min_y;
    int min_z;
    int max_x;
    int max_y;
    int max_z;
    int n;

    min_z = 32767;
    min_y = 32767;
    min_x = 32767;
    max_z = -32768;
    max_y = -32768;
    max_x = -32768;
    part = kmd->parts;
    for (n = kmd->count; n > 0; n--, part++) {
        if (part->box[0] < min_x) {
            min_x = part->box[0];
        }
        if (part->box[1] < min_y) {
            min_y = part->box[1];
        }
        if (part->box[2] < min_z) {
            min_z = part->box[2];
        }
        if (max_x < part->box[3]) {
            max_x = part->box[3];
        }
        if (max_y < part->box[4]) {
            max_y = part->box[4];
        }
        if (max_z < part->box[5]) {
            max_z = part->box[5];
        }
    }
    min->vx = min_x;
    min->vy = min_y;
    min->vz = min_z;
    max->vx = max_x;
    max->vy = max_y;
    max->vz = max_z;
}

void drum2_act(drum2_work *work)
{
    MATRIX m;
    control *ctrl;
    target *t;
    message *msg;

    t = work->target;
    GM_CurrentMap = work->map;
    ctrl = &work->control;
    if (t->damaged & 0xC) {
        if (t->life < 0 || t->hit_kind == 2 || (t->damaged & 8)) {
            if (work->proc) {
                GCL_ExecProc(work->proc, 0);
            }
            geom_set_matrix(&work->object.head.objs->world);
            geom_move(&drum2_blasts[0]);
            ReadRotMatrix(&m);
            blast_new(&m, blast_settings[0]);
            m.t[1] = 0;
            drumsmke_new(&m, 0, 150);
            drumfire_new(&m, 0, 100);
            geom_set_matrix(&work->object.head.objs->world);
            geom_move(&drum2_blasts[1]);
            ReadRotMatrix(&m);
            blast_new(&m, blast_settings[0]);
            m.t[1] = 0;
            drumsmke_new(&m, 0, 150);
            drumfire_new(&m, 0, 100);
            GV_DestroyActor(&work->head);
        }
        t->damaged &= ~0xC;
    }
    GM_ActControl(ctrl);
    object_act(&work->object.head);
    GM_MoveTarget(t, &work->control.pos);
    GM_PushTarget(t);
    msg = ctrl->messages;
    if (msg->n && msg->data[0] == 0xC39B) {
        t->life = -1;
        t->hit_kind = 2;
        t->damaged |= 4;
    }
}

void drum2_die(drum2_work *work)
{
    control_free(&work->control);
    pshade_free(work->object.head.objs);
    GM_FreeObject(&work->object.head);
    GM_FreeTarget(work->target);
}

void drum2_make_target(drum2_work *work)
{
    target *t;

    work->target = t = target_alloc();
    if (!t) {
        assertion_failed(drum2_file, 233);
    }
    work->size.vx = (work->max.vx - work->min.vx) / 4;
    work->size.vy = (work->max.vy - work->min.vy) / 4;
    work->size.vz = (work->max.vz - work->min.vz) / 4;
    target_set(t, 28, 0, &work->size);
    target_set_weapon(t, 1, -1, 20, 0, &zero_vector);
    work->y = work->control.pos.vy;
    work->control.pos.vy -= work->min.vy;
    GM_MoveTarget(t, &work->control.pos);
}

// 'p' and 'd' the place and turn, 'm' the model, 'e' a procedure run when it blows up.
int drum2_init(drum2_work *work, int name, int map)
{
    control *ctrl;
    unsigned char *pos;
    int *lights;

    ctrl = &work->control;
    if (InitControl(ctrl, name, map) < 0) {
        return -1;
    }
    GM_ConfigControlHazard(ctrl, -1, -2, -1);
    GM_ConfigControlInterp(ctrl, 0);
    pos = GCL_GetOption('p');
    GM_ConfigControlString(ctrl, pos, GCL_GetOption('d'));
    work->proc = option_int0('e');
    work->f204 = option_int('r', 500);
    GM_InitObject(&work->object, option_int0('m'), 87, 0);
    geom_place(&ctrl->pos, &ctrl->rot);
    geom_read_matrix(&work->object.head.objs->world);
    lights = work->control.map->lights;
    pshade_obj(work->object.head.objs, (dg_light *)(lights + 1), lights[0]);
    drum2_box((dg_kmd *)work->object.head.objs->model, &work->min, &work->max);
    drum2_make_target(work);
    work->map = map;
    work->f1F8 = 0;
    work->f1F4 = 0;
    work->f1FC = 0;
    return 0;
}

void *drum2_new(int name, int map)
{
    drum2_work *work;

    work = actor_new(5, sizeof(drum2_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)drum2_act, (actor_routine)drum2_die, drum2_file);
        if (drum2_init(work, name, map) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}

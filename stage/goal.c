// VR goal: the 'm' model at 'p', turned by 'd', spinning about its vertical axis until "kill".
#include "sdk.h"
#include "actor.h"
#include "gcl.h"
#include "control.h"
#include "object.h"
#include "geom.h"

typedef struct {
    actor head;
    gm_object_full obj;
    char unknown_104[64];
    SVECTOR pos;
    SVECTOR rot;
    int name;
    control ctrl;
    short kind;                         // 'g': object flags 861 rather than 87
    short unknown_1D6;                  // set to 1
} goal_work;

extern SVECTOR zero_vector;
// In each stage's data:
extern char goal_file[];                // "goal.c"

void goal_act(goal_work *work)
{
    RotMatrixYXZ_gte(&work->rot, &work->obj.head.objs->world);
    work->rot.vy = (work->rot.vy + 68) & 0xFFF;
    if (GM_CheckMessage(work, work->name, 0x3223)) {
        GV_DestroyActor(&work->head);
    }
}

void goal_die(goal_work *work)
{
    work->obj.head.objs->flags = 87;
    GM_FreeObject(&work->obj.head);
}

int goal_init(goal_work *work, SVECTOR *pos, SVECTOR *dir, int model, int map, int name)
{
    SVECTOR at;
    VECTOR scale;
    gm_object_full *obj;
    control *ctrl;

    at = *pos;
    scale.vx = 4096;
    scale.vy = 4096;
    scale.vz = 4096;
    GM_CurrentMap = map;
    obj = &work->obj;
    if (work->kind == 0) {
        GM_InitObject(obj, model, 87, map);
    } else {
        GM_InitObject(obj, model, 861, map);
    }
    GM_ConfigObjectJoint(&obj->head);
    work->pos = at;
    geom_place(&at, dir);
    work->rot = *dir;
    geom_read_matrix(&work->obj.head.objs->world);
    ScaleMatrix(&work->obj.head.objs->world, &scale);
    ctrl = &work->ctrl;
    work->unknown_1D6 = 1;
    work->obj.head.objs->flags &= ~0x80;
    InitControl(ctrl, name, 0);
    GM_ConfigControlVector(ctrl, &work->pos, &work->rot);
    GM_ConfigControlAttribute(ctrl, 33);
    return 0;
}

void *goal_new(int name, int map)
{
    goal_work *work;
    SVECTOR pos;
    SVECTOR dir;
    unsigned char *opt;
    int model;

    work = actor_new(7, sizeof(goal_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)goal_act, (actor_routine)goal_die, goal_file);
        model = 0;
        opt = GCL_GetOption('m');
        if (opt) {
            model = parse_int(opt);
        }
        opt = GCL_GetOption('p');
        if (opt) {
            parse_vector(opt, &pos.vx);
        } else {
            pos = zero_vector;
        }
        opt = GCL_GetOption('d');
        if (opt) {
            parse_vector(opt, &dir.vx);
        } else {
            dir = zero_vector;
        }
        opt = GCL_GetOption('g');
        if (opt) {
            work->kind = parse_int(opt);
        } else {
            work->kind = 0;
        }
        if (goal_init(work, &pos, &dir, model, map, name) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        work->name = name;
    }
    return work;
}

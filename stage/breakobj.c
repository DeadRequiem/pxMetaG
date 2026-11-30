// Destructible object: the 'm' option's first model, swapped for its second on a "destroy" message or, with 'a',
// when its target takes a blast (hit kind 2), with smoke; its "restore" message is listed but does nothing.
#include "sdk.h"
#include "actor.h"
#include "mem.h"
#include "dg.h"
#include "object.h"
#include "control.h"
#include "map.h"
#include "target.h"
#include "geom.h"
#include "anime.h"
#include "gcl.h"
#include "error.h"
#include "util.h"
#include "stageutil.h"
#include "stageobj.h"

typedef struct {
    actor head;
    int map;
    int name;
    gm_object_full obj;
    MATRIX light[2];
    target *target;
    SVECTOR pos;                        // 'p'
    SVECTOR rot;                        // 'd'
    SVECTOR centre;                     // the target's place: half the model's box from pos (open-items.md)
    int broken;
    int ot;                             // 'r', or 32767
    int has_target;                     // 'a'
    int broken_model;                   // the 'm' option's second value
    short unknown_178;
} breakobj_work;

extern int GM_CurrentMap;
extern SVECTOR zero_vector;
// In each stage's data:
extern unsigned short breakobj_messages[2];     // "destroy", "restore" (in Japanese)
extern SVECTOR breakobj_size;                   // 100, 100, 100: the target's
extern char breakobj_file[];                    // "breakobj.c"

// Units of no file:
void breakobj_object(gm_object_full *obj, int model, int map, int flags);   // this file's own, at its end

void breakobj_act(breakobj_work *work)
{
    target *t;
    int hit;
    SVECTOR pos;

    GM_CurrentMap = work->map;
    hit = message_which(work->name, 2, breakobj_messages) == 0;
    if (work->has_target) {
        t = work->target;
        if ((t->damaged & 4) && !work->broken) {
            t->damaged &= ~4;
            if (t->hit_kind == 2) {
                work->broken = 1;
                pos = work->pos;
                anime_smoke_burst(&pos);
                hit |= 1;
            }
        }
        GM_MoveTarget(t, &work->centre);
        t->damaged &= ~8;
    }
    if (hit) {
        stageobj_free(work->obj.head.objs);
        geom_place(&work->pos, &work->rot);
        breakobj_object(&work->obj, work->broken_model, work->map, 87);
        if (work->ot != 32767) {
            work->obj.head.objs->parts[0].ot_offset = work->ot;
        }
    }
    geom_place(&work->pos, &work->rot);
    object_act(&work->obj.head);
}

void breakobj_die(breakobj_work *work)
{
    if (work->has_target) {
        GM_FreeTarget(work->target);
    }
    stageobj_free(work->obj.head.objs);
}

void breakobj_make_target(breakobj_work *work)
{
    target *t;

    if (work->has_target) {
        work->target = t = target_alloc();
        if (!t) {
            assertion_failed(breakobj_file, 147);
        }
        target_set(t, 4, 2, &breakobj_size);
        target_set_weapon(t, 1, -1, 0, 0, &zero_vector);
        t->damaged = 0;
    }
}

int breakobj_init(breakobj_work *work, int name, int map)
{
    SVECTOR *pos;
    SVECTOR *rot;
    gm_object_full *obj;
    dg_kmd *kmd;
    int model;

    work->name = name;
    GM_CurrentMap = map;
    work->map = map;
    pos = &work->pos;
    option_vector0('p', pos);
    rot = &work->rot;
    option_vector0('d', rot);
    work->has_target = option_int0('a');
    obj = &work->obj;
    if (!GCL_GetOption('m')) {
        assertion_failed(breakobj_file, 181);
    }
    model = parse_int(parse_next());
    work->broken_model = parse_int(parse_next());
    geom_place(pos, rot);
    breakobj_object(obj, model, work->map, 87);
    GM_ConfigObjectLight(&obj->head, work->light);
    breakobj_make_target(work);
    kmd = (dg_kmd *)work->obj.head.objs->model;
    work->centre.vx = (kmd->box[3] - kmd->box[0]) / 2;
    work->centre.vy = (kmd->box[4] - kmd->box[1]) / 2;
    work->centre.vz = (kmd->box[5] - kmd->box[2]) / 2;
    vec_add(&work->centre, pos, &work->centre);
    work->broken = 0;
    work->unknown_178 = 0;
    if (GCL_GetOption('r')) {
        work->ot = parse_int(parse_next());
        work->obj.head.objs->parts[0].ot_offset = work->ot;
    } else {
        work->ot = 32767;
    }
    return 0;
}

void *breakobj_new(int name, int map)
{
    breakobj_work *work;

    work = actor_new(5, sizeof(breakobj_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)breakobj_act, (actor_routine)breakobj_die, breakobj_file);
        if (breakobj_init(work, name, map) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}

// A plain object (no motion) of model in map.
void breakobj_object(gm_object_full *obj, int model, int map, int flags)
{
    mem_clear((char *)obj, sizeof(gm_object_full));
    obj->head.flags = flags;
    obj->head.map = map;
    obj->head.objs = stageobj_new(model, map_from_bits(map)->lights);
    obj->head.objs->flags = flags;
}

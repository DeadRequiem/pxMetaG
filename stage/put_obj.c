// Copies of one model at the 's' option's position and turn pairs, sharing the first copy's shading.
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "dgobj.h"
#include "chanl.h"
#include "pshade.h"
#include "light.h"
#include "cache.h"
#include "control.h"
#include "map.h"
#include "geom.h"
#include "gcl.h"
#include "error.h"
#include "stageutil.h"

typedef struct {
    actor head;
    int name;
    int map;
    int model;
    int n;
    dg_obj *objs[1];                    // n of them
} put_obj_work;

extern int GM_CurrentMap;
// In each stage's data:
extern char put_obj_file[];             // "put_obj.c"
extern char put_obj_total[];            // "(put_obj.c) total object : %d \n"

// A unit of no file:

void put_obj_act(put_obj_work *work)
{
    if (GM_CheckMessage(work, work->name, 0x3223)) {     // "kill"
        GV_DestroyActor(&work->head);
    }
}

void put_obj_die(put_obj_work *work)
{
    dg_obj **objs;
    int i;

    objs = work->objs;
    for (i = work->n; i > 0; i--) {
        chanl_dequeue_obj(*objs);
        if (i == work->n) {
            pshade_free(*objs);
        } else {
            (*objs)->parts[0].colors = 0;
        }
        dgobj_free(*objs);
        objs++;
    }
}

int put_obj_init(put_obj_work *work, int name, int map)
{
    dg_kmd *kmd;
    int *lights;
    dg_obj **objs;
    dg_obj *obj;
    dg_part *src;
    dg_part *dst;
    SVECTOR pos;
    SVECTOR rot;
    int i;
    int k;

    GM_CurrentMap = map;
    work->model = option_int0('m');
    kmd = GV_GetCache(cache_id(work->model, 'k'));
    lights = map_from_bits(map)->lights;
    GCL_GetOption('s');
    objs = work->objs;
    for (i = work->n; i > 0; i--) {
        parse_vector(parse_next(), (short *)&pos);
        parse_vector(parse_next(), (short *)&rot);
        geom_place(&pos, &rot);
        obj = dgobj_make(kmd, 87, 0);
        *objs = obj;
        geom_read_matrix(&obj->world);
        if (i == work->n) {
            pshade_obj(obj, (dg_light *)(lights + 1), lights[0]);
        } else {
            src = work->objs[0]->parts;
            dst = obj->parts;
            for (k = obj->n_parts; k > 0; k--, src++, dst++) {
                dst->colors = src->colors;
            }
        }
        chanl_queue_obj(obj);
        obj->groups = map;
        objs++;
    }
    return 0;
}

void *put_obj_new(int name, int map)
{
    put_obj_work *work;
    unsigned char *p;
    SVECTOR v;
    int n;

    n = 0;
    if (!GCL_GetOption('s')) {
        assertion_failed(put_obj_file, 147);
    }
    for (;;) {
        p = parse_next();
        if (!p) {
            break;
        }
        parse_vector(p, (short *)&v);
        p = parse_next();
        if (!p) {
            break;
        }
        parse_vector(p, (short *)&v);
        n++;
    }
    printf(put_obj_total, n);
    work = actor_new(5, sizeof(put_obj_work) - sizeof(dg_obj *) + n * sizeof(dg_obj *));
    if (work) {
        work->name = name;
        work->map = map;
        work->n = n;
        actor_set_routines(&work->head, (actor_routine)put_obj_act, (actor_routine)put_obj_die, put_obj_file);
        if (put_obj_init(work, name, map) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}

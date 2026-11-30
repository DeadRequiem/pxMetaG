// Breakable wall: a model with a wall in the map's collision; a C4's or Stinger's blast taking more than 128 at once
// (both its hits) breaks it: smoke, the wall and C4s on it gone, the 'm' option's second model, the 'e' procedure.
#include "sdk.h"
#include "actor.h"
#include "mem.h"
#include "dg.h"
#include "object.h"
#include "target.h"
#include "hzd.h"
#include "control.h"
#include "map.h"
#include "geom.h"
#include "anime.h"
#include "bakudan.h"
#include "sound.h"
#include "gcl.h"
#include "error.h"
#include "stageutil.h"
#include "stageobj.h"

typedef struct {
    actor head;
    int map;
    gm_object_full obj;
    MATRIX light[2];                    // never filled; unused, as the object lacks flag 8
    target *target;
    SVECTOR pos;                        // 'p'
    SVECTOR rot;                        // 'd'
    SVECTOR centre;                     // the target's place: half the box's width along, 1000 up (open-items.md)
    int broken;
    int start_broken;                   // 'f': broken from the first frame, with no smoke, sound or procedure
    SVECTOR min;                        // the least and greatest x, y, z of the first part's vertices
    SVECTOR max;
    int ot;                             // 'r'
    int broken_model;                   // the 'm' option's second value
    short unknown_184;                  // set to 0
    short unknown_186;
    int proc;                           // 'e'
    int sound;                          // 'c' (185): played 9 frames after it breaks
    int time;                           // frames to the sound
    short has_wall;
    short unknown_196;
    hzd_handler *hzd;
    hzd_rec wall;
} dummy_wl_work;

extern int GM_CurrentMap;
extern SVECTOR zero_vector;
// In each stage's data:
extern SVECTOR dummy_wl_size;           // 100, 100, 100: the target's
extern char dummy_wl_file[];            // "dummy_wl.c"

void dummy_wl_object(gm_object_full *obj, int model, int map, int flags);
void dummy_wl_box(dummy_wl_work *work, dg_model *m);

void dummy_wl_make_target(dummy_wl_work *work);

void dummy_wl_act(dummy_wl_work *work)
{
    target *t;
    bakudan_entry *e;
    SVECTOR pos;
    int i;

    t = work->target;
    GM_CurrentMap = work->map;
    if (((t->damaged & 4) || work->start_broken) && !work->broken) {
        t->damaged &= ~4;
        if (work->start_broken ||
            (t->hit_kind == 2 && (t->f44 == 6 || t->f44 == 4) && t->life < -128)) {
            work->broken = 1;
            if (!work->start_broken) {
                work->time = 10;
                pos = work->pos;
                anime_smoke_burst(&pos);
            }
            hzd_remove_wall(work->hzd, &work->wall);
            work->has_wall = 0;
            for (e = bakudan_list, i = 16; i > 0; i--, e++) {
                // a C4 set on a surface keeps that surface's record
                if (e->work && (void *)e->on == (void *)&work->wall) {
                    GV_DestroyActor(e->work);
                }
            }
            stageobj_free(work->obj.head.objs);
            geom_place(&work->pos, &work->rot);
            dummy_wl_object(&work->obj, work->broken_model, work->map, 87);
            work->obj.head.objs->parts[0].ot_offset = work->ot;
            if (work->proc && !work->start_broken) {
                GCL_ExecProc(work->proc, 0);
            }
        }
        t->life = 0;
    }
    GM_MoveTarget(t, &work->centre);
    t->life = 0;
    t->damaged &= ~8;
    geom_place(&work->pos, &work->rot);
    object_act(&work->obj.head);
    if (work->time == 1 && work->sound) {
        sound_play_kind(&work->centre, work->sound, 1);
    }
    if (work->time) {
        work->time--;
    }
}

void dummy_wl_die(dummy_wl_work *work)
{
    if (work->has_wall) {
        hzd_remove_wall(work->hzd, &work->wall);
    }
    GM_FreeTarget(work->target);
    work->obj.head.objs->flags = 87;
    stageobj_free(work->obj.head.objs);
}

void dummy_wl_make_target(dummy_wl_work *work)
{
    target *t;

    work->target = t = target_alloc();
    if (!t) {
        assertion_failed(dummy_wl_file, 198);
    }
    target_set(t, 0x204, 2, &dummy_wl_size);
    target_set_weapon(t, 1, -1, 0, 0, &zero_vector);
    t->damaged = 0;
}

int dummy_wl_init(dummy_wl_work *work, int name, int map)
{
    MATRIX m;
    SVECTOR a;
    SVECTOR b;
    SVECTOR *pos;
    SVECTOR *rot;
    gm_object_full *obj;
    hzd_rec *wall;
    int flags;
    int model;

    GM_CurrentMap = map;
    work->map = map;
    pos = &work->pos;
    option_vector0('p', pos);
    rot = &work->rot;
    option_vector0('d', rot);
    work->ot = option_int0('r');
    flags = option_int('s', 0);
    work->proc = option_int0('e');
    work->start_broken = option_int('f', 0);
    work->sound = option_int('c', 185);
    obj = &work->obj;
    if (!GCL_GetOption('m')) {
        assertion_failed(dummy_wl_file, 241);
    }
    model = parse_int(parse_next());
    work->broken_model = parse_int(parse_next());
    geom_place(pos, rot);
    dummy_wl_object(obj, model, work->map, 87);
    GM_ConfigObjectLight(&obj->head, work->light);
    dummy_wl_make_target(work);
    dummy_wl_box(work, ((dg_kmd *)work->obj.head.objs->model)->parts);
    a.vx = work->min.vx;
    a.vy = work->min.vy;
    a.vz = 0;
    b.vx = work->max.vx;
    b.vy = work->max.vy;
    b.vz = 0;
    work->centre.vx = (work->max.vx - work->min.vx) / 2;
    work->centre.vy = 1000;
    work->centre.vz = 0;
    geom_transform(&work->centre, &work->centre, 1);
    ReadRotMatrix(&m);
    wall = &work->wall;
    hzd_wall_between(wall, &m, &a, &b);
    hzd_wall_round(wall);
    work->hzd = map_from_bits(map)->hzd;
    hzd_add_wall(work->hzd, wall, flags);
    work->has_wall = 1;
    work->broken = 0;
    work->unknown_184 = 0;
    work->obj.head.objs->parts[0].ot_offset = work->ot;
    return 0;
}

void *dummy_wl_new(int name, int map)
{
    dummy_wl_work *work;

    work = actor_new(5, sizeof(dummy_wl_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)dummy_wl_act, (actor_routine)dummy_wl_die, dummy_wl_file);
        if (dummy_wl_init(work, name, map) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}

// A plain object (no motion) of model in map.
void dummy_wl_object(gm_object_full *obj, int model, int map, int flags)
{
    mem_clear((char *)obj, sizeof(gm_object_full));
    obj->head.flags = flags;
    obj->head.map = map;
    obj->head.objs = stageobj_new(model, map_from_bits(map)->lights);
    obj->head.objs->flags = flags;
}

// m's vertices' box into the work's min and max.
void dummy_wl_box(dummy_wl_work *work, dg_model *m)
{
    SVECTOR *v;
    int n;
    int x0;
    int y0;
    int z0;
    int x1;
    int y1;
    int z1;

    z1 = -32000;
    y1 = -32000;
    x1 = -32000;
    z0 = 32000;
    y0 = 32000;
    x0 = 32000;
    v = m->vertices;
    for (n = m->n_vertices; n > 0; n--) {
        if (x1 < v->vx) {
            x1 = v->vx;
        }
        if (v->vx < x0) {
            x0 = v->vx;
        }
        if (y1 < v->vy) {
            y1 = v->vy;
        }
        if (v->vy < y0) {
            y0 = v->vy;
        }
        if (z1 < v->vz) {
            z1 = v->vz;
        }
        if (v->vz < z0) {
            z0 = v->vz;
        }
        v++;
    }
    work->min.vx = x0;
    work->min.vy = y0;
    work->min.vz = z0;
    work->max.vx = x1;
    work->max.vy = y1;
    work->max.vz = z1;
}

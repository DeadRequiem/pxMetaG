// A breakable panel (s08b and s08br): the first 'm' model with a target boxed round its first part's first four
// points; a weapon's hit swaps in the second model with smoke, sparks and sound 184, and runs 'e'.
#include "sdk.h"
#include "actor.h"
#include "mem.h"
#include "cache.h"
#include "dg.h"
#include "opack.h"
#include "object.h"
#include "target.h"
#include "control.h"
#include "map.h"
#include "geom.h"
#include "sound.h"
#include "gcl.h"
#include "error.h"
#include "stageutil.h"
#include "stageobj.h"
#include "brksmoke.h"

#define ABS(x) ((x) < 0 ? -(x) : (x))

typedef struct {
    actor head;
    int map;
    int name;                           // not read in this file
    gm_object object;
    SVECTOR pos;
    SVECTOR rot;
    SVECTOR center;
    SVECTOR size;                       // half the box, plus 1
    target *target;
    MATRIX sparks;                      // at center, moved back 300
    int model;
    int broken_model;
    dg_kmd *kmd;                        // not read in this file
    dg_kmd *broken_kmd;
    int broken;
    int has_target;
    int ot;
    int proc;
} panel2_work;

extern SVECTOR zero_vector;
// In each stage's data:
extern SVECTOR panel2_sparks_offset;    // 0, 0, -300
extern char panel2_file[];              // "panel2.c"

void *spark2_new(MATRIX *m);

// As breakobj.c's ud4b191bb5e, for the plain kind.
void panel2_object_init(gm_object *obj, int model, int map, int flags)
{
    mem_clear((char *)obj, sizeof(gm_object));
    obj->flags = flags;
    obj->map = map;
    obj->objs = stageobj_new(model, map_from_bits(map)->lights);
    obj->objs->flags = flags;
}

void panel2_act(panel2_work *work)
{
    target *t;

    if (!work->has_target) {
        return;
    }
    GM_CurrentMap = work->map;
    t = work->target;
    if (!t) {
        return;
    }
    if ((t->damaged & 4) && !work->broken) {
        t->damaged &= ~4;
        opack_free_obj(work->object.objs, 0);
        opack_free_obj(work->object.objs, 1);
        work->object.objs->model = (dg_model *)work->broken_kmd;
        work->object.objs->parts[0].model = work->broken_kmd->parts;
        brksmoke_at(&work->center);
        spark2_new(&work->sparks);
        sound_play_at(&work->center, 184);
        if (work->proc) {
            GCL_ExecProc(work->proc, 0);
        }
        work->broken = 1;
    }
    GM_MoveTarget(t, &work->center);
}

void panel2_die(panel2_work *work)
{
    if (work->target) {
        GM_FreeTarget(work->target);
    }
    stageobj_free(work->object.objs);
}

void panel2_make_target(panel2_work *work)
{
    target *t;

    work->target = t = target_alloc();
    if (!t) {
        assertion_failed(panel2_file, 126);
    }
    target_set(t, 20, 0, &work->size);
    target_set_weapon(t, 1, -1, 2, 0, &zero_vector);
}

// 'm' the two models (needed), 'b' broken from the start, 'h' a target (1 unless given 0), 'e' a procedure run when
// it breaks, 'r' the ordering offset.
int panel2_init(panel2_work *work, int name, int map)
{
    SVECTOR corners[4];
    gm_object *obj;
    int model;
    int x;
    int y;
    int z;
    int i;

    work->name = name;
    GM_CurrentMap = map;
    work->map = map;
    option_vector0('p', &work->pos);
    option_vector0('d', &work->rot);
    work->has_target = option_int('h', 1);
    work->broken = option_int0('b');
    work->proc = option_int0('e');
    obj = &work->object;
    if (!GCL_GetOption('m')) {
        assertion_failed(panel2_file, 165);
    }
    work->model = parse_int(parse_next());
    model = work->broken_model = parse_int(parse_next());
    if (!work->broken) {
        model = work->model;
    }
    geom_place(&work->pos, &work->rot);
    panel2_object_init(obj, model, work->map, 87);
    ReadRotMatrix(&work->object.objs->world);
    work->kmd = (dg_kmd *)work->object.objs->model;
    work->broken_kmd = GV_GetCache(cache_id(work->broken_model, 'k'));
    geom_transform(((dg_kmd *)work->object.objs->model)->parts[0].vertices, corners, 4);
    x = y = z = 0;
    for (i = 0; i < 4; i++) {
        x += corners[i].vx;
        y += corners[i].vy;
        z += corners[i].vz;
    }
    work->center.vx = x / 4;
    work->center.vy = y / 4;
    work->center.vz = z / 4;
    work->size.vx = ABS(work->center.vx - corners[0].vx) + 1;
    work->size.vy = ABS(work->center.vy - corners[0].vy) + 1;
    work->size.vz = ABS(work->center.vz - corners[0].vz) + 1;
    geom_place(&work->center, &work->rot);
    geom_move(&panel2_sparks_offset);
    ReadRotMatrix(&work->sparks);
    if (work->has_target == 1 && !work->broken) {
        panel2_make_target(work);
    } else {
        work->target = 0;
    }
    if (GCL_GetOption('r')) {
        work->ot = parse_int(parse_next());
        work->object.objs->parts[0].ot_offset = work->ot;
    }
    return 0;
}

void *panel2_new(int name, int map)
{
    panel2_work *work;

    work = actor_new(5, sizeof(panel2_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)panel2_act, (actor_routine)panel2_die, panel2_file);
        if (panel2_init(work, name, map) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}

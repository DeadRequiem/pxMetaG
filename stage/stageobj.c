// A model's object for stage code: made at the GTE's matrix in the current maps and queued, shaded by a map's lights
// (a count, then the lights), its packets' colours set again, freed. Four empty functions end the file.
#include "sdk.h"
#include "dg.h"
#include "cache.h"
#include "dgobj.h"
#include "pshade.h"
#include "chanl.h"
#include "opack.h"
#include "geom.h"
#include "prim.h"
#include "stageobj.h"

extern int GM_CurrentMap;

// Without lights it is shaded by none.
dg_obj *stageobj_make(int model, int *lights, int flags)
{
    dg_obj *obj;

    obj = dgobj_make(GV_GetCache(cache_id(model, 'k')), flags, 0);
    geom_read_matrix(&obj->world);
    if (lights) {
        pshade_obj(obj, (dg_light *)(lights + 1), *lights);
    } else {
        pshade_obj(obj, 0, 0);
    }
    chanl_queue_obj(obj);
    obj->groups = GM_CurrentMap;
    return obj;
}

dg_obj *stageobj_new(int model, int *lights)
{
    return stageobj_make(model, lights, 0x57);
}

dg_obj *stageobj_new_flat(int model, int *lights)
{
    geom_set_matrix(&prim_identity);
    return stageobj_new(model, lights);
}

void stageobj_free(dg_obj *obj)
{
    chanl_dequeue_obj(obj);
    pshade_free(obj);
    dgobj_free(obj);
}

void stageobj_shade(dg_obj *obj, int *lights)
{
    pshade_obj(obj, (dg_light *)(lights + 1), *lights);
    stageobj_part_colors(obj);
}

void stageobj_part_colors(dg_obj *obj)
{
    dg_part *part;
    int n;

    part = obj->parts;
    for (n = obj->n_parts; n > 0; n--) {
        if (part->packs[0]) {
            opack_set_colors(part, 0);
        }
        if (part->packs[1]) {
            opack_set_colors(part, 1);
        }
        part++;
    }
}

void stageobj_none(void)
{
}

int stageobj_zero(void)
{
    return 0;
}

void stageobj_none_2(void)
{
}

int stageobj_zero_2(void)
{
    return 0;
}

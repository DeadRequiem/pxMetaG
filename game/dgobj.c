// Objects made from model files: room for every part of the file, at the identity matrix with the light
// matrix, each part given its model, the part that carries more of its polygons and its ordering-table offset.

#include "sdk.h"
#include "dg.h"
#include "mem.h"
#include "opack.h"
#include "prim.h"
#include "pshade.h"

extern MATRIX light_matrix;             // light.c's

// A part's offset in the ordering table, from its model's flags: with 0x300, (4 - bits 12-13) x 250, back
// (0x100) or forward; else 0.
int dgobj_part_depth(dg_model *m)
{
    unsigned int flags;
    int d;

    flags = m->flags;
    d = 0;
    if (flags & 0x300) {
        d = (4 - ((flags >> 12) & 3)) * 250;
        if (!(flags & 0x100)) {
            d = -d;
        }
    }
    return d;
}

// An object for a model file, on a channel; 0 if there is no room.
dg_obj *dgobj_make(dg_kmd *kmd, int flags, int chanl)
{
    dg_obj *obj;
    dg_part *part;
    dg_model *model;
    int size, n;

    model = kmd->parts;
    size = kmd->n_parts * sizeof(dg_part) + 0x48;
    obj = mem_alloc_area2(size);
    if (!obj) {
        return 0;
    }
    mem_clear((char *)obj, size);
    obj->world = prim_identity;
    obj->model = (dg_model *)kmd;
    obj->n_parts = kmd->count;
    obj->flags = flags;
    obj->chanl = chanl;
    obj->light = &light_matrix;
    part = obj->parts;
    for (n = kmd->n_parts; n > 0; n--) {
        part->model = model;
        if (model->next_part < 0) {
            part->next = 0;
        } else {
            part->next = &obj->parts[model->next_part];
        }
        part->ot_offset = dgobj_part_depth(model);
        part->polys = model->n_polys;
        part++;
        model++;
    }
    return obj;
}

// An object freed, with its parts' packets and its shading.
void dgobj_free(dg_obj *obj)
{
    dg_part *part;
    int n;

    for (n = obj->n_parts, part = obj->parts; n > 0; n--, part++) {
        opack_free(part, 0);
        opack_free(part, 1);
    }
    pshade_free(obj);
    mem_free_area2((char *)obj);
}

// Each part's angles at its joint.
void dgobj_set_rots(dg_obj *obj, SVECTOR *rots)
{
    obj->rots = rots;
}

// Without angles, each part's offset from its parent.
void dgobj_set_movs(dg_obj *obj, SVECTOR *movs)
{
    obj->movs = movs;
}

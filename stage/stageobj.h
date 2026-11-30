// stageobj.c: a model's object for stage code, made with a map's lights (a count, then the lights), shaded, freed.
#ifndef STAGEOBJ_H
#define STAGEOBJ_H

#include "dg.h"

dg_obj *stageobj_make(int model, int *lights, int flags);
dg_obj *stageobj_new(int model, int *lights);           // flags 0x57
dg_obj *stageobj_new_flat(int model, int *lights);      // the same at the identity matrix
void stageobj_free(dg_obj *obj);
void stageobj_shade(dg_obj *obj, int *lights);
void stageobj_part_colors(dg_obj *obj);

#endif

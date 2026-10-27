#ifndef DGOBJ_H
#define DGOBJ_H

#include "sdk.h"
#include "dg.h"

int dgobj_part_depth(dg_model *m);
dg_obj *dgobj_make(dg_kmd *kmd, int flags, int chanl);
void dgobj_free(dg_obj *obj);
void dgobj_set_rots(dg_obj *obj, SVECTOR *rots);
void dgobj_set_movs(dg_obj *obj, SVECTOR *movs);

#endif

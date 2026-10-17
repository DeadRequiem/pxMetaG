#ifndef PRIM_H
#define PRIM_H

#include "dg.h"
#include "chanl.h"

extern MATRIX prim_identity;

void prim_render(dg_chanl *chanl, int buffer);
dg_prim *prim_make(int flags, int n, int chanl, SVECTOR *verts, void *extra);
void prim_free(dg_prim *prim);
void prim_set_kind(int size, int points, int xy, int step);

#endif

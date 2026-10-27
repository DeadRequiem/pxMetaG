// ptsprite.c: point sprites.
#ifndef PTSPRITE_H
#define PTSPRITE_H

#include "dg.h"

// A primitive of n squares, one on each point of verts (their pads give the sizes), queued in channel 1.
dg_prim *ptsprite_new(int n, SVECTOR *verts);

#endif

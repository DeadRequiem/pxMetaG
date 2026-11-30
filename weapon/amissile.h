// amissile.c: the Stinger's missile.
#ifndef AMISSILE_H
#define AMISSILE_H

#include "sdk.h"

extern int amissile_flying;             // 1 while a missile flies
extern SVECTOR amissile_pos;            // where it is
extern int amissile_blow;               // while set, the missile blows up

void *amissile_new(MATRIX *m, int side);

#endif

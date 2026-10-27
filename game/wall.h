#ifndef WALL_H
#define WALL_H

#include "sdk.h"

int wall_push(SVECTOR *walls, int n, int r, SVECTOR *out);
void wall_normal(short *s, SVECTOR *out);

#endif

// drumsmke.c: smoke let out at a point in a matrix's space.
#ifndef DRUMSMKE_H
#define DRUMSMKE_H

#include "sdk.h"

void *drumsmke_new(MATRIX *follow, int flags, int time);
void *drumsmke_new_at(MATRIX *follow, SVECTOR *offset, int flags, int time);

#endif

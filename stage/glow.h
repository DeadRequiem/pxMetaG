// glow.c: a glow sprite some stage files make.
#ifndef GLOW_H
#define GLOW_H

#include "sdk.h"

void glow_at_matrix(MATRIX *m);
void glow_blink_at_matrix(MATRIX *m);
void glow_at(SVECTOR *pos);

#endif

// stagegeom.c: geometry helpers some stage files call.
#ifndef STAGEGEOM_H
#define STAGEGEOM_H

#include "sdk.h"

void stagegeom_y_turn(MATRIX *m, SVECTOR *rot);
void stagegeom_y_turn_raw(MATRIX *m, SVECTOR *rot);
int stagegeom_clip_line(SVECTOR *from, VECTOR *to, SVECTOR *out, int max);
void stagegeom_to_local(MATRIX *m, SVECTOR *pos, VECTOR *out);

#endif

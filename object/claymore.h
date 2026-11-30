// claymore.c: the Claymore's shots.
#ifndef CLAYMORE_H
#define CLAYMORE_H

#include "sdk.h"

// n shots from pos along rot; shot 8 (the first) also sounds, makes a noise and the flash. Returns the last, or 0.
void *claymore_new(SVECTOR *pos, SVECTOR *rot, int n, int shot);

#endif

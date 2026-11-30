// sgtrect3.c: the missile sights' target boxes and lock.
#ifndef SGTRECT3_H
#define SGTRECT3_H

#include "target.h"

extern target *sgtrect3_target;         // the locked target, or 0

// colors: [0] every target's, [1] the lock's. show: the lock drawn, and its beep every frame (the Stinger's sight).
void *sgtrect3_new(short *watch, short value, int *colors, int show);

#endif

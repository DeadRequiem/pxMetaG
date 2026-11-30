// lens_fl2.c: a lens flare; snake_e1.c makes one.
#ifndef LENS_FL2_H
#define LENS_FL2_H

#include "sdk.h"

// vel is kept, not copied: the second place's move each frame. time: frames.
void *lens_fl2_new(SVECTOR *pos, SVECTOR *vel, int time);

#endif

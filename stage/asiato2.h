// asiato2.c: footprints for a walker its maker gives (the doll's).
#ifndef ASIATO2_H
#define ASIATO2_H

#include "control.h"
#include "object.h"

// life: the prints' (each ends at life - 300); steps: a word whose bits 0 and 1 give the foot stepping this frame.
void *asiato2_new(control *ctrl, gm_object *obj, int life, int *steps);

#endif

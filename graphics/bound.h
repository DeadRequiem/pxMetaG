#ifndef BOUND_H
#define BOUND_H

#include "chanl.h"

extern int dg_shown_groups;             // an object with groups set is drawn only while one of them is set here

void bound_render(dg_chanl *chanl, int buffer);

#endif

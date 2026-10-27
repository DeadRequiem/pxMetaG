// gglsight.c: the goggles' view.
#ifndef GGLSIGHT_H
#define GGLSIGHT_H

#include "actor.h"

extern short gglsight_on;               // 1 while the view is up

// Item 5 for the goggles, 6 for goggleir.c's; 0 for another.
actor *gglsight_new(int item);

#endif

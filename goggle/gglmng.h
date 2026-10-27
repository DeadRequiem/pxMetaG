// gglmng.c: the goggles' view keeper.
#ifndef GGLMNG_H
#define GGLMNG_H

#include "actor.h"

// Keeps gglsight.c's view on while the view is first-person; item 5 for the goggles, 6 for goggleir.c's.
actor *gglmng_new(int item);

#endif

// chafgrnd.c: the chaff grenade.
#ifndef CHAFGRND_H
#define CHAFGRND_H

#include "sdk.h"

// The chaff at m's place; while one is on, only its time started again (and 0 returned).
void *chaff_new(MATRIX *m);

#endif

// stngrnd.c: the stun grenade's flash.
#ifndef STNGRND_H
#define STNGRND_H

#include "sdk.h"

// The flash at m's place; 0 while one is on.
void *stngrnd_new(MATRIX *m);

// One sprite of the flash at pos.
void stngrnd_flash_1(SVECTOR *pos);

#endif

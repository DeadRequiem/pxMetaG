// blood.c: blood drops and their splash.
#ifndef BLOOD_H
#define BLOOD_H

#include "sdk.h"

// mode: below 11 a splash and mode actors of 16 drops; from 11 on, mode actors of mode - 10 drops.
void *blood_new(MATRIX *m, int mode);

#endif

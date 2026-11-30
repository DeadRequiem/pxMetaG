// smokefx.c: smoke at a matrix's place, from anime.c's presets.
#ifndef SMOKEFX_H
#define SMOKEFX_H

#include "sdk.h"

void smoke_drift(MATRIX *m);            // drifting 10 a frame in x and y
void smoke_drift_slow(MATRIX *m);       // 3 a frame, the preset's second script
void smoke_rise(MATRIX *m);             // rising about 20 a frame, drifting at random

#endif

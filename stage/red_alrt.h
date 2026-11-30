// red_alrt.c: a tint over the whole screen, fading between two colours, and fading out when told.
#ifndef RED_ALRT_H
#define RED_ALRT_H

#include "sdk.h"

void *red_alrt_new(int name, int map);
// On from the start, for life frames; mode the blending (2: subtracted, the colours inverted).
void *red_alrt_new_timed(int name, int time, SVECTOR *a, SVECTOR *b, int mode, int life);
void red_alrt_off(void);                // fades out the last one made

#endif

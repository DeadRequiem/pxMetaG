// smkburst.c: puffs of smoke.
#ifndef SMKBURST_H
#define SMKBURST_H

#include "sdk.h"

void smkburst_at(SVECTOR *pos);         // a dark puff near pos, and a light one on every fourth frame
void smkburst_spread(SVECTOR *pos);     // a light puff up to 2048 from pos in x and z

#endif

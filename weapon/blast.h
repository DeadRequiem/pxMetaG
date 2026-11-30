// blast.c: an explosion's hit, sound and fire.
#ifndef BLAST_H
#define BLAST_H

#include "sdk.h"

// Each record: damage (halved for each of the two hits), f2A, the inner and outer hit's half size, f44.
extern int blast_settings[8][5];

void *blast_new(MATRIX *m, int *blast);
void *blast_new2(MATRIX *m, int *blast, int noise, int player);

#endif

// smokeset.c: smoke makers, each part of texture "smoke" at a place.
#ifndef SMOKESET_H
#define SMOKESET_H

#include "sdk.h"

void smokeset_big(SVECTOR *pos);
void smokeset_dark(SVECTOR *pos);
void smokeset_puff(SVECTOR *pos, SVECTOR *step, int kind, int script);                 // kind 0 or 1
void smokeset_pair(SVECTOR *pos);                                                       // two parts
void smokeset_tinted(SVECTOR *pos, SVECTOR *step, int kind, int script, unsigned char r, unsigned char g,
                     unsigned char b);                                                  // kind 0 to 2; 2 coloured
void smokeset_low(SVECTOR *pos);
void smokeset_puff_2(SVECTOR *pos, SVECTOR *step, int kind, int script);               // kind 0 or 1
void smokeset_tiny(SVECTOR *pos);

#endif

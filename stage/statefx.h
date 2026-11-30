// statefx/: effects at a place, from anime.c's presets; each version (one C file per version) holds some of them.
#ifndef STATEFX_H
#define STATEFX_H

#include "sdk.h"

void statefx_puff(SVECTOR *pos);        // a puff 400 up, growing and darkening for 9 frames (e.g. on a hit of kind 3)
void statefx_stars(SVECTOR *pos);       // three stars circling 500 up (e.g. going down with no f2A left)
void statefx_smoke(SVECTOR *pos);       // smoke rising 10 a frame (no caller found: each stage's relocations searched)
void statefx_zzz(SVECTOR *pos);         // three Zs, 10 frames apart, rising as they grow (e.g. a dozing pose's)

#endif

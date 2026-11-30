// shotfx.c: a gun's shot (the muzzle flash, a thrown shell, smoke) and puffs of smoke, from anime.c's kind of presets.
#ifndef SHOTFX_H
#define SHOTFX_H

#include "sdk.h"

void shotfx_shot(MATRIX *m);
void shotfx_shot_at(SVECTOR *pos, SVECTOR *rot);
void shotfx_smoke(SVECTOR *pos);
void shotfx_smoke2(SVECTOR *pos);
void shotfx_smoke_dark(SVECTOR *pos, int script);
void shotfx_smoke_coloured(SVECTOR *pos, unsigned char r, unsigned char g, unsigned char b);

#endif

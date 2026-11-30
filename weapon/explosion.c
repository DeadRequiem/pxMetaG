// Explosion sprites (0x80070660-0x80071064; our file): presets of anime.c's sprites, 4 by 4 cells of texture
// 0xAC92, made at a place. The presets are kept by the build's data files.

#include "sdk.h"
#include "anime.h"
#include "util.h"

extern anime_def explosion_def_large;          // each 1000 across, scripts of their own
extern anime_def explosion_def_large2;
extern anime_def explosion_def_medium;
extern anime_def explosion_def_small;
extern anime_def explosion_def_rising;
extern SVECTOR zero_vector;

// One sprite 1000 across at pos (blast_act's fire).
void explosion_large(SVECTOR *pos)
{
    anime_part part;
    anime_def *def;

    part.pos = *pos;
    part.step = zero_vector;
    part.frame = 0;
    part.script = 0;
    def = &explosion_def_large;
    def->parts = &part;
    anime_new(0, 0, def);
}

// One 500 across.
void explosion_medium(SVECTOR *pos)
{
    anime_part part;
    anime_def *def;

    part.pos = *pos;
    part.step = zero_vector;
    part.frame = 0;
    def = &explosion_def_medium;
    def->parts = &part;
    part.script = 0;
    anime_new(0, 0, def);
}

// One 200 across.
void explosion_small(SVECTOR *pos)
{
    anime_part part;
    anime_def *def;

    part.pos = *pos;
    part.step = zero_vector;
    part.frame = 0;
    def = &explosion_def_small;
    def->parts = &part;
    part.script = 0;
    anime_new(0, 0, def);
}

// One within 128 of pos, drifting up or down by up to 64, from either 1000-across preset (the second three times
// in four).
// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
void explosion_random(SVECTOR *pos)
{
    anime_part part;
    anime_def *def;
    int r;

    part.pos = *pos;
    part.pos.vx += rand_around(128);
    part.pos.vy += rand_around(128);
    part.pos.vz += rand_around(128);
    part.step = zero_vector;
    part.step.vy += rand_around(64);
    part.frame = 0;
    r = rand_below(4);
    def = &explosion_def_large2;
    if (!r) {
        def = &explosion_def_large;
    }
    def->parts = &part;
    part.script = 0;
    anime_new(0, 0, def);
}

// Four stacked 600, 400, 200 and 0 above pos, rising 200, 150, 100 and 50 a frame, scripts 0 to 3.
void explosion_rising(SVECTOR *pos)
{
    anime_part part;
    anime_def *def;

    part.pos = *pos;
    part.pos.vy += 600;
    part.step = zero_vector;
    part.step.vy += 200;
    part.frame = 0;
    def = &explosion_def_rising;
    def->parts = &part;
    part.script = 0;
    anime_new(0, 0, def);
    part.pos = *pos;
    part.pos.vy += 400;
    part.step = zero_vector;
    part.step.vy += 150;
    part.frame = 0;
    def = &explosion_def_rising;
    def->parts = &part;
    part.script = 1;
    anime_new(0, 0, def);
    part.pos = *pos;
    part.pos.vy += 200;
    part.step = zero_vector;
    part.step.vy += 100;
    part.frame = 0;
    def = &explosion_def_rising;
    def->parts = &part;
    part.script = 2;
    anime_new(0, 0, def);
    part.pos = *pos;
    part.step = zero_vector;
    part.step.vy += 50;
    part.frame = 0;
    def = &explosion_def_rising;
    def->parts = &part;
    part.script = 3;
    anime_new(0, 0, def);
}

// Four along dir from pos: at dir, three quarters, half and pos itself, moving on by a third of dir and the same
// fractions of it, scripts 0 to 3.
void explosion_along(SVECTOR *pos, SVECTOR *dir)
{
    anime_part part;
    anime_def *def;

    part.pos = *pos;
    part.pos.vx += dir->vx;
    part.pos.vy += dir->vy;
    part.pos.vz += dir->vz;
    part.step = zero_vector;
    part.step.vx += dir->vx / 3;
    part.step.vy += dir->vy / 3;
    part.step.vz += dir->vz / 3;
    part.frame = 0;
    def = &explosion_def_rising;
    def->parts = &part;
    part.script = 0;
    anime_new(0, 0, def);
    part.pos = *pos;
    part.pos.vx += (dir->vx * 3) >> 2;
    part.pos.vy += (dir->vy * 3) >> 2;
    part.pos.vz += (dir->vz * 3) >> 2;
    part.step = zero_vector;
    part.step.vx += ((short)(dir->vx / 3) * 3) >> 2;
    part.step.vy += ((short)(dir->vy / 3) * 3) >> 2;
    part.step.vz += ((short)(dir->vz / 3) * 3) >> 2;
    part.frame = 0;
    def = &explosion_def_rising;
    def->parts = &part;
    part.script = 1;
    anime_new(0, 0, def);
    part.pos = *pos;
    part.pos.vx += dir->vx >> 1;
    part.pos.vy += dir->vy >> 1;
    part.pos.vz += dir->vz >> 1;
    part.step = zero_vector;
    part.step.vx += (short)(dir->vx / 3) >> 1;
    part.step.vy += (short)(dir->vy / 3) >> 1;
    part.step.vz += (short)(dir->vz / 3) >> 1;
    part.frame = 0;
    def = &explosion_def_rising;
    def->parts = &part;
    part.script = 2;
    anime_new(0, 0, def);
    part.pos = *pos;
    part.step = zero_vector;
    part.step.vx += (short)(dir->vx / 3) >> 2;
    part.step.vy += (short)(dir->vy / 3) >> 2;
    part.step.vz += (short)(dir->vz / 3) >> 2;
    part.frame = 0;
    def = &explosion_def_rising;
    def->parts = &part;
    part.script = 3;
    anime_new(0, 0, def);
}

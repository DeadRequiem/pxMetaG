// A puff of smoke where something breaks (a monitor, a panel), from one of anime.c's presets, drifting at random.
#include "sdk.h"
#include "util.h"
#include "anime.h"
#include "brksmoke.h"

extern SVECTOR zero_vector;
// In each stage's data:
extern anime_def brksmoke_def;          // "smoke" in 8 by 4 cells, 100 across; grows, rises, then fades over 83 frames

void brksmoke_at(SVECTOR *pos)
{
    anime_part part;
    anime_def *def;

    part.pos = *pos;
    part.step = zero_vector;
    part.step.vx = rand_below(4) - 2;
    part.step.vy = rand_below(4) - 2;
    part.step.vz = rand_below(4) - 2;
    part.frame = 0;
    def = &brksmoke_def;
    def->parts = &part;
    part.script = 0;
    anime_new(0, 0, def);
}

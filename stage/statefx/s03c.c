// Effects at a place, each from one of anime.c's presets with no step: a puff and three Zs.
// This version, the first and last of the four, is carried by s03c, s03d, s11a, s11i, s14e and s19a.
#include "sdk.h"
#include "anime.h"
#include "statefx.h"

extern SVECTOR zero_vector;
// In each stage's data:
extern anime_def statefx_puff_def;      // texture 0xF314 (word not found), 600 across
extern anime_def statefx_zzz_def;       // "zzz"; three scripts, one a Z

void statefx_puff(SVECTOR *pos)
{
    anime_part part;
    anime_def *def;

    part.pos = *pos;
    part.step = zero_vector;
    part.frame = 0;
    def = &statefx_puff_def;
    def->parts = &part;
    part.script = 0;
    anime_new(0, 0, def);
}

void statefx_zzz(SVECTOR *pos)
{
    anime_part part;
    anime_def *def;

    part.pos = *pos;
    part.step = zero_vector;
    part.frame = 0;
    def = &statefx_zzz_def;
    def->parts = &part;
    part.script = 0;
    anime_new(0, 0, def);
    part.script = 1;
    anime_new(0, 0, def);
    part.script = 2;
    anime_new(0, 0, def);
}

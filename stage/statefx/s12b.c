// Effects at a place, from anime.c's presets with no step: three Zs.
// This version, the last of the four alone, is carried by s12b and s12c.
#include "sdk.h"
#include "anime.h"
#include "statefx.h"

extern SVECTOR zero_vector;
// In each stage's data:
extern anime_def statefx_zzz_def;       // "zzz"; three scripts, one a Z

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

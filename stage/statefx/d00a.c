// Effects at a place, each from one of anime.c's presets with no step: a puff, three stars, smoke and three Zs.
// This version, all four, is carried by 30 stages; the others hold fewer.
#include "sdk.h"
#include "anime.h"
#include "statefx.h"

extern SVECTOR zero_vector;
// In each stage's data:
extern anime_def statefx_puff_def;      // texture 0xF314 (word not found), 600 across
extern anime_def statefx_stars_def;     // "hosi", 200 across; three scripts, one a star
extern anime_def statefx_smoke_def;     // "smoke" in 8 by 4 cells, 10 across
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

void statefx_stars(SVECTOR *pos)
{
    anime_part part;
    anime_def *def;

    part.pos = *pos;
    part.step = zero_vector;
    part.frame = 0;
    def = &statefx_stars_def;
    def->parts = &part;
    part.script = 0;
    anime_new(0, 0, def);
    part.script = 1;
    anime_new(0, 0, def);
    part.script = 2;
    anime_new(0, 0, def);
}

void statefx_smoke(SVECTOR *pos)
{
    anime_part part;
    anime_def *def;

    part.pos = *pos;
    part.step = zero_vector;
    part.frame = 0;
    def = &statefx_smoke_def;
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

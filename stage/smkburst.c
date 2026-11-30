// Puffs of smoke from two of anime.c's presets ("smoke"): a dark one near a place, with a light one on every fourth
// frame, and a light one up to 2048 from a place in x and z.
#include "sdk.h"
#include "util.h"
#include "anime.h"
#include "smkburst.h"

extern int gv_frame_count;
// In each stage's data:
extern anime_def smkburst_dark_def;     // 1500 across, darkening what is behind; grows 200 a frame for 7 frames
extern anime_def smkburst_def;          // 800 across, lightening; script 1 grows 500, then 200 a frame for 15

void smkburst_at(SVECTOR *pos)
{
    anime_part part;
    anime_def *def;

    part.pos.vx = pos->vx + rand_around(512) - 64;
    part.pos.vy = pos->vy + rand_around(256) - 128;
    part.pos.vz = pos->vz;
    part.step.vx = rand_around(64);
    part.step.vy = rand_below(128) + 64;
    part.step.vz = 0;
    part.script = 0;
    part.frame = 0;
    def = &smkburst_dark_def;
    def->parts = &part;
    anime_new(0, 0, def);
    if ((gv_frame_count & 3) == 0) {
        part.pos.vx = pos->vx + rand_around(512) - 64;
        part.pos.vy = pos->vy + rand_around(256) - 128;
        part.pos.vz = pos->vz;
        part.step.vx = rand_around(64);
        part.step.vy = rand_around(128) + 64;
        part.step.vz = 0;
        part.script = 0;
        part.frame = 0;
        def = &smkburst_def;
        def->parts = &part;
        anime_new(0, 0, def);
    }
}

void smkburst_spread(SVECTOR *pos)
{
    anime_part part;
    anime_def *def;

    part.pos.vx = pos->vx + rand_around(2048);
    part.pos.vy = pos->vy;
    part.pos.vz = pos->vz + rand_around(2048);
    part.step.vx = 0;
    part.step.vy = rand_below(128) + 64;
    part.step.vz = 0;
    part.script = 1;
    part.frame = 0;
    def = &smkburst_def;
    def->parts = &part;
    anime_new(0, 0, def);
}

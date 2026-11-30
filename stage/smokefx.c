// Smoke at a matrix's place: one part of texture "smoke", drifting or rising.
#include "sdk.h"
#include "util.h"
#include "anime.h"
#include "smokefx.h"

// In each stage's data:
extern anime_def smokefx_def;           // "smoke" in 8 by 4 cells, one part; two scripts
extern anime_def smokefx_def_rise;      // the same texture, its own script

void smoke_drift(MATRIX *m)
{
    anime_part part;
    anime_def *def;

    part.pos.vx = m->t[0];
    part.pos.vy = m->t[1];
    part.pos.vz = m->t[2];
    part.step.vx = 10;
    part.step.vy = 10;
    part.step.vz = 0;
    part.script = 0;
    part.frame = 0;
    def = &smokefx_def;
    def->parts = &part;
    anime_new(0, 0, def);
}

void smoke_drift_slow(MATRIX *m)
{
    anime_part part;
    anime_def *def;

    part.pos.vx = m->t[0];
    part.pos.vy = m->t[1];
    part.pos.vz = m->t[2];
    part.step.vx = 3;
    part.step.vy = 3;
    part.step.vz = 0;
    part.script = 1;
    part.frame = 0;
    def = &smokefx_def;
    def->parts = &part;
    anime_new(0, 0, def);
}

void smoke_rise(MATRIX *m)
{
    anime_part part;
    anime_def *def;

    part.pos.vx = m->t[0];
    part.pos.vy = m->t[1];
    part.pos.vz = m->t[2];
    part.step.vx = rand_below(16);
    part.step.vy = rand_around(16) + 20;
    part.step.vz = rand_around(8);
    part.script = 0;
    part.frame = 0;
    def = &smokefx_def_rise;
    def->parts = &part;
    anime_new(0, 0, def);
}

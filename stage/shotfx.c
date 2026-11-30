// A gun's shot, from anime.c's kind of presets: the flash ("socom_f") at the muzzle and 420 ahead, sometimes a shell
// thrown out 800 behind and sometimes smoke 500 behind; and smoke ("smoke") at a point, four ways.
#include "sdk.h"
#include "util.h"
#include "geom.h"
#include "anime.h"
#include "shotfx.h"

extern SVECTOR zero_vector;
extern anime_def anime_def_shell;
extern anime_def anime_def_smoke;
// In each stage's data:
extern anime_def shotfx_def_flash;      // "socom_f" in 2 by 2 cells, 800 wide, additive
extern anime_def shotfx_def_smoke;      // "smoke" in 8 by 4 cells, 400 wide, additive
extern anime_def shotfx_def_smoke2;     // the same, its own scripts
extern anime_def shotfx_def_coloured;   // the same; its scripts take a colour
extern anime_def shotfx_def_dark;       // the same, subtractive

// At m's place, with m's turn.
void shotfx_shot(MATRIX *m)
{
    anime_part part;
    SVECTOR v;
    MATRIX rot;
    SVECTOR *pos;
    SVECTOR *step;
    anime_part *p;
    int r;
    anime_def *def;

    pos = &part.pos;
    step = &part.step;
    part.step = zero_vector;
    r = rand_below(16);
    if (r >= 7) {
        part.frame = 3;
    } else if (r >= 5) {
        part.frame = 2;
    } else if (r >= 3) {
        part.frame = 1;
    } else {
        part.frame = 0;
    }
    p = &part;
    def = &shotfx_def_flash;
    def->parts = p;
    pos->vx = m->t[0];
    pos->vy = m->t[1];
    pos->vz = m->t[2];
    part.script = 0;
    anime_new(0, 0, def);
    v.vx = 0;
    v.vy = 0;
    v.vz = 420;
    geom_set_matrix(m);
    geom_move(&v);
    ReadRotMatrix(&rot);
    pos->vx = rot.t[0];
    pos->vy = rot.t[1];
    pos->vz = rot.t[2];
    part.script = 2;
    anime_new(0, 0, def);
    if (rand_below(16) >= 5) {
        v.vx = 0;
        v.vy = 0;
        v.vz = -800;
        geom_set_matrix(m);
        geom_move(&v);
        ReadRotMatrix(&rot);
        pos->vx = rot.t[0];
        pos->vy = rot.t[1];
        pos->vz = rot.t[2];
        v.vx = rand_below(32) - 100;
        v.vy = rand_below(32) + 15;
        v.vz = rand_below(64) + 100;
        geom_move(&v);
        ReadRotMatrix(&rot);
        step->vx = pos->vx - rot.t[0];
        step->vy = pos->vy - rot.t[1];
        step->vz = rot.t[2] - pos->vz;  // the other way round from x and y
        part.script = 2;
        part.frame = 0;
        def = &anime_def_shell;
        def->parts = p;
        anime_new(0, 0, def);
    }
    if (rand_below(16) >= 9) {
        v.vx = 0;
        v.vy = 0;
        v.vz = -500;
        geom_set_matrix(m);
        geom_move(&v);
        ReadRotMatrix(&rot);
        pos->vx = rot.t[0];
        pos->vy = rot.t[1];
        pos->vz = rot.t[2];
        v.vx = 0;
        v.vy = 0;
        v.vz = -rand_below(32);
        geom_move(&v);
        ReadRotMatrix(&rot);
        step->vx = pos->vx - rot.t[0];
        step->vy = pos->vy - rot.t[1];
        step->vz = pos->vz - rot.t[2];
        part.frame = 0;
        part.script = 3;
        def = &anime_def_smoke;
        def->parts = p;
        anime_new(0, 0, def);
    }
}

// The same at pos, turned by rot (the first flash's point, 250 ahead, is worked out and not used).
void shotfx_shot_at(SVECTOR *pos, SVECTOR *rot)
{
    anime_part part;
    SVECTOR pts[4];
    SVECTOR steps[2];
    MATRIX unused;                      // never used; the original's frame has room for it
    SVECTOR *at;
    SVECTOR *step;
    anime_part *p;
    int r;
    anime_def *def;

    pts[0].vx = 0;
    pts[0].vy = 0;
    pts[0].vz = 250;
    pts[1].vx = 0;
    pts[1].vy = 0;
    pts[1].vz = 420;
    pts[2].vx = -100;
    pts[2].vy = 0;
    pts[2].vz = -800;
    pts[3].vx = 0;
    pts[3].vy = 0;
    pts[3].vz = -500;
    geom_place(pos, rot);
    geom_transform(pts, pts, 4);
    steps[0].vx = -100 - rand_below(32);
    steps[0].vy = rand_below(32) + 15;
    steps[0].vz = rand_around(4);
    steps[1].vx = 0;
    steps[1].vy = 0;
    steps[1].vz = -rand_below(32);
    geom_place(&zero_vector, rot);
    geom_transform(steps, steps, 2);
    at = &part.pos;
    step = &part.step;
    part.step = zero_vector;
    r = rand_below(16);
    if (r >= 7) {
        part.frame = 3;
    } else if (r >= 5) {
        part.frame = 2;
    } else if (r >= 3) {
        part.frame = 1;
    } else {
        part.frame = 0;
    }
    p = &part;
    def = &shotfx_def_flash;
    def->parts = p;
    *at = *pos;
    part.script = 0;
    anime_new(0, 0, def);
    *at = pts[1];
    part.script = 2;
    anime_new(0, 0, def);
    if (rand_below(16) >= 5) {
        *at = pts[2];
        *step = steps[0];
        part.script = 2;
        part.frame = 0;
        def = &anime_def_shell;
        def->parts = p;
        anime_new(0, 0, def);
    }
    if (rand_below(16) >= 9) {
        *at = pts[3];
        *step = steps[1];
        part.frame = 0;
        part.script = 3;
        def = &anime_def_smoke;
        def->parts = p;
        anime_new(0, 0, def);
    }
}

void shotfx_smoke(SVECTOR *pos)
{
    anime_part part;
    anime_def *def;

    part.pos = *pos;
    part.step = zero_vector;
    part.script = 0;
    part.frame = rand_below(1024) % 30;
    def = &shotfx_def_smoke;
    def->parts = &part;
    anime_new(0, 0, def);
}

void shotfx_smoke2(SVECTOR *pos)
{
    anime_part part;
    anime_def *def;

    part.pos = *pos;
    part.step = zero_vector;
    part.script = 0;
    part.frame = rand_below(1024) % 30;
    def = &shotfx_def_smoke2;
    def->parts = &part;
    anime_new(0, 0, def);
}

void shotfx_smoke_dark(SVECTOR *pos, int script)
{
    anime_part part;
    anime_def *def;

    part.pos = *pos;
    part.step = zero_vector;
    part.script = script;
    part.frame = rand_below(1024) % 30;
    def = &shotfx_def_dark;
    def->parts = &part;
    anime_new(0, 0, def);
}

// The colour goes into the preset's scripts at bytes 12, 35, 63 and 91, and its step of -(c - 1) / 7 at bytes
// 26, 54, 82 and 110.
void shotfx_smoke_coloured(SVECTOR *pos, unsigned char r, unsigned char g, unsigned char b)
{
    anime_part part;
    anime_def *def;

    part.pos = *pos;
    part.step = zero_vector;
    part.script = 0;
    part.frame = rand_below(1024) % 30;
    def = &shotfx_def_coloured;
    def->parts = &part;
    shotfx_def_coloured.scripts[12] = r;
    shotfx_def_coloured.scripts[13] = g;
    shotfx_def_coloured.scripts[14] = b;
    shotfx_def_coloured.scripts[35] = r;
    shotfx_def_coloured.scripts[36] = g;
    shotfx_def_coloured.scripts[37] = b;
    shotfx_def_coloured.scripts[63] = r;
    shotfx_def_coloured.scripts[64] = g;
    shotfx_def_coloured.scripts[65] = b;
    shotfx_def_coloured.scripts[91] = r;
    shotfx_def_coloured.scripts[92] = g;
    shotfx_def_coloured.scripts[93] = b;
    shotfx_def_coloured.scripts[26] = -((r - 1) / 7);
    shotfx_def_coloured.scripts[27] = -((g - 1) / 7);
    shotfx_def_coloured.scripts[28] = -((b - 1) / 7);
    shotfx_def_coloured.scripts[54] = -((r - 1) / 7);
    shotfx_def_coloured.scripts[55] = -((g - 1) / 7);
    shotfx_def_coloured.scripts[56] = -((b - 1) / 7);
    shotfx_def_coloured.scripts[82] = -((r - 1) / 7);
    shotfx_def_coloured.scripts[83] = -((g - 1) / 7);
    shotfx_def_coloured.scripts[84] = -((b - 1) / 7);
    shotfx_def_coloured.scripts[110] = -((r - 1) / 7);
    shotfx_def_coloured.scripts[111] = -((g - 1) / 7);
    shotfx_def_coloured.scripts[112] = -((b - 1) / 7);
    anime_new(0, 0, def);
}

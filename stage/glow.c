// A glow sprite (additive, 40 by 40, texture 0x479F) made by anime.c from a preset: at a point 18 up and 130 on in a
// matrix's frame, or at a place. A file of ours (no name found), always between other files.
#include "sdk.h"
#include "geom.h"
#include "anime.h"
#include "glow.h"

// In each stage's data:
extern anime_def glow_defs[2];          // the same sprite, ordering offsets 250 and 2500; two scripts

void glow_at_matrix(MATRIX *m)
{
    anime_part part;
    MATRIX mat;
    SVECTOR off;
    anime_def *def;

    off.vx = 0;
    off.vy = 18;
    off.vz = 130;
    part.step.vx = 0;
    part.step.vy = 0;
    part.step.vz = 0;
    geom_set_matrix(m);
    geom_move(&off);
    ReadRotMatrix(&mat);
    part.pos.vx = mat.t[0];
    part.pos.vy = mat.t[1];
    part.pos.vz = mat.t[2];
    part.script = 0;
    part.frame = 0;
    def = &glow_defs[0];
    def->parts = &part;
    anime_new(0, 0, def);
}

// As glow_at_matrix, the preset's second script.
void glow_blink_at_matrix(MATRIX *m)
{
    anime_part part;
    MATRIX mat;
    SVECTOR off;
    anime_def *def;

    off.vx = 0;
    off.vy = 18;
    off.vz = 130;
    part.step.vx = 0;
    part.step.vy = 0;
    part.step.vz = 0;
    geom_set_matrix(m);
    geom_move(&off);
    ReadRotMatrix(&mat);
    part.pos.vx = mat.t[0];
    part.pos.vy = mat.t[1];
    part.pos.vz = mat.t[2];
    part.script = 1;
    part.frame = 0;
    def = &glow_defs[0];
    def->parts = &part;
    anime_new(0, 0, def);
}

// The second preset at pos (the offset is set and not used).
void glow_at(SVECTOR *pos)
{
    anime_part part;
    MATRIX mat;                         // unused
    SVECTOR off;                        // set, never read
    anime_def *def;

    part.pos.vx = pos->vx;
    part.pos.vy = pos->vy;
    part.pos.vz = pos->vz;
    off.vx = 0;
    off.vy = 18;
    off.vz = 130;
    part.step.vx = 0;
    part.step.vy = 0;
    part.step.vz = 0;
    part.script = 0;
    part.frame = 0;
    def = &glow_defs[1];
    def->parts = &part;
    anime_new(0, 0, def);
}

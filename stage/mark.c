// A mark over a character's head, following its matrix: kinds 0 to 5 the "!" and "?" of each of three looks,
// 6 the heart (scn_mark.c's B_MARK to HEART_MARK), from anime.c's presets, at three heights.
#include "sdk.h"
#include "anime.h"
#include "mark.h"

extern SVECTOR zero_vector;
// In each stage's data:
extern anime_def mark_defs[3];          // one texture cell each, ot 500, additive, 80 by 80; their own scripts
extern unsigned short mark_tex[3];      // texture codes: the "!" (0xDCD3), the "?" (0xFAD3), the heart (0x1968)

void *mark_show(MATRIX *follow, int kind)
{
    anime_part part;
    anime_def *def;

    part.pos.vx = 0;
    part.pos.vy = 800;
    part.pos.vz = 0;
    part.step = zero_vector;
    def = 0;
    part.script = 0;
    part.frame = 0;
    switch (kind) {
    case 0:
        def = &mark_defs[0];
        def->tex = mark_tex[0];
        break;
    case 1:
        def = &mark_defs[0];
        def->tex = mark_tex[1];
        break;
    case 2:
        def = &mark_defs[1];
        def->tex = mark_tex[0];
        break;
    case 3:
        def = &mark_defs[1];
        def->tex = mark_tex[1];
        break;
    case 4:
        def = &mark_defs[2];
        def->tex = mark_tex[0];
        break;
    case 5:
        def = &mark_defs[2];
        def->tex = mark_tex[1];
        break;
    case 6:
        def = &mark_defs[0];
        def->tex = mark_tex[2];
        part.script = 1;
        break;
    }
    def->parts = &part;
    return anime_new(follow, 0, def);
}

void mark_show_mid(MATRIX *follow, int kind)
{
    anime_part part;
    anime_def *def;

    part.pos.vx = 0;
    part.pos.vy = 600;
    part.pos.vz = 0;
    part.step = zero_vector;
    def = 0;
    part.script = 1;
    part.frame = 0;
    switch (kind) {
    case 0:
        def = &mark_defs[0];
        def->tex = mark_tex[0];
        break;
    case 1:
        def = &mark_defs[0];
        def->tex = mark_tex[1];
        break;
    case 2:
        def = &mark_defs[1];
        def->tex = mark_tex[0];
        break;
    case 3:
        def = &mark_defs[1];
        def->tex = mark_tex[1];
        break;
    case 4:
        def = &mark_defs[2];
        def->tex = mark_tex[0];
        break;
    case 5:
        def = &mark_defs[2];
        def->tex = mark_tex[1];
        break;
    case 6:
        def = &mark_defs[0];
        def->tex = mark_tex[2];
        part.script = 2;
        break;
    }
    def->parts = &part;
    anime_new(follow, 0, def);
}

void mark_show_low(MATRIX *follow, int kind)
{
    anime_part part;
    anime_def *def;

    part.pos.vx = 0;
    part.pos.vy = 120;
    part.pos.vz = 0;
    part.step = zero_vector;
    def = 0;
    part.script = 2;
    part.frame = 0;
    switch (kind) {
    case 0:
        def = &mark_defs[0];
        def->tex = mark_tex[0];
        part.script = 3;
        break;
    case 1:
        def = &mark_defs[0];
        def->tex = mark_tex[1];
        break;
    case 2:
        def = &mark_defs[1];
        def->tex = mark_tex[0];
        break;
    case 3:
        def = &mark_defs[1];
        def->tex = mark_tex[1];
        break;
    case 4:
        def = &mark_defs[2];
        def->tex = mark_tex[0];
        break;
    case 5:
        def = &mark_defs[2];
        def->tex = mark_tex[1];
        break;
    case 6:
        def = &mark_defs[0];
        def->tex = mark_tex[2];
        part.script = 3;
        break;
    }
    def->parts = &part;
    anime_new(follow, 0, def);
}

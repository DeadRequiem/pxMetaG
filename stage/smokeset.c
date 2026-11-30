// Smoke makers: parts of texture "smoke" at a place, each maker with definitions of its own; some also take a step,
// a script and a kind (which definition), one a colour for its third kind.
#include "sdk.h"
#include "anime.h"
#include "smokeset.h"

extern SVECTOR zero_vector;
// In each stage's data, all "smoke" in 8 by 4 cells (size, blending: 2 taken away, 3 a quarter added; shade):
extern anime_def smokeset_big_def;      // 4000, 3, 255
extern anime_def smokeset_dark_def;     // 1500, 2, 128
extern anime_def smokeset_puff_def_0;   // 500, 2, 8
extern anime_def smokeset_puff_def_1;   // 500, 2, 16
extern anime_def smokeset_pair_def_0;   // 1000, 2, 32; order-table offset 3000 (the others' 1000)
extern anime_def smokeset_pair_def_1;   // 3000, 3, 32
extern anime_def smokeset_tinted_def_0; // 500, 3, 255
extern anime_def smokeset_tinted_def_1; // 500, 2, 16
extern anime_def smokeset_tinted_def_2; // 500, 3, 0; its four scripts' colours set by smokeset_tinted
extern anime_def smokeset_low_def;      // as smokeset_pair_def_0
extern anime_def smokeset_puff_2_def_0; // 500, 3, 255
extern anime_def smokeset_puff_2_def_1; // 500, 2, 16
extern anime_def smokeset_tiny_def;     // 1, 3, 255

void smokeset_big(SVECTOR *pos)
{
    anime_part part;
    anime_def *def;

    memset(&part, 0, sizeof(part));
    part.pos = *pos;
    def = &smokeset_big_def;
    def->parts = &part;
    anime_new(0, 0, def);
}

void smokeset_dark(SVECTOR *pos)
{
    anime_part part;
    anime_def *def;

    memset(&part, 0, sizeof(part));
    part.pos = *pos;
    def = &smokeset_dark_def;
    def->parts = &part;
    anime_new(0, 0, def);
}

void smokeset_puff(SVECTOR *pos, SVECTOR *step, int kind, int script)
{
    anime_part part;
    anime_def *def;

    memset(&part, 0, sizeof(part));
    part.pos = *pos;
    part.step = *step;
    part.script = script;
    def = 0;
    switch (kind) {
    case 0:
        def = &smokeset_puff_def_0;
        break;
    case 1:
        def = &smokeset_puff_def_1;
        break;
    }
    def->parts = &part;
    anime_new(0, 0, def);
}

void smokeset_pair(SVECTOR *pos)
{
    anime_part part;
    anime_def *def;

    memset(&part, 0, sizeof(part));
    part.pos = *pos;
    def = &smokeset_pair_def_0;
    def->parts = &part;
    anime_new(0, 0, def);
    def = &smokeset_pair_def_1;
    def->parts = &part;
    anime_new(0, 0, def);
}

// Kind 2: its definition's colour set to r, g, b, taken away in 15 steps over its last 15 frames.
void smokeset_tinted(SVECTOR *pos, SVECTOR *step, int kind, int script, unsigned char r, unsigned char g,
                     unsigned char b)
{
    anime_part part;
    anime_def *def;

    memset(&part, 0, sizeof(part));
    part.pos = *pos;
    part.step = *step;
    part.script = script;
    def = 0;
    switch (kind) {
    case 0:
        def = &smokeset_tinted_def_0;
        break;
    case 1:
        def = &smokeset_tinted_def_1;
        break;
    case 2:
        smokeset_tinted_def_2.scripts[12] = r;
        smokeset_tinted_def_2.scripts[13] = g;
        smokeset_tinted_def_2.scripts[14] = b;
        smokeset_tinted_def_2.scripts[55] = r;
        smokeset_tinted_def_2.scripts[56] = g;
        smokeset_tinted_def_2.scripts[57] = b;
        smokeset_tinted_def_2.scripts[108] = r;
        smokeset_tinted_def_2.scripts[109] = g;
        smokeset_tinted_def_2.scripts[110] = b;
        smokeset_tinted_def_2.scripts[151] = r;
        smokeset_tinted_def_2.scripts[152] = g;
        smokeset_tinted_def_2.scripts[153] = b;
        smokeset_tinted_def_2.scripts[46] = -((r - 1) / 15);
        smokeset_tinted_def_2.scripts[47] = -((g - 1) / 15);
        smokeset_tinted_def_2.scripts[48] = -((b - 1) / 15);
        smokeset_tinted_def_2.scripts[94] = -((r - 1) / 15);
        smokeset_tinted_def_2.scripts[95] = -((g - 1) / 15);
        smokeset_tinted_def_2.scripts[96] = -((b - 1) / 15);
        smokeset_tinted_def_2.scripts[142] = -((r - 1) / 15);
        smokeset_tinted_def_2.scripts[143] = -((g - 1) / 15);
        smokeset_tinted_def_2.scripts[144] = -((b - 1) / 15);
        smokeset_tinted_def_2.scripts[190] = -((r - 1) / 15);
        smokeset_tinted_def_2.scripts[191] = -((g - 1) / 15);
        smokeset_tinted_def_2.scripts[192] = -((b - 1) / 15);
        def = &smokeset_tinted_def_2;
        break;
    }
    def->parts = &part;
    anime_new(0, 0, def);
}

void smokeset_low(SVECTOR *pos)
{
    anime_part part;
    anime_def *def;

    memset(&part, 0, sizeof(part));
    part.pos = *pos;
    def = &smokeset_low_def;
    def->parts = &part;
    anime_new(0, 0, def);
}

void smokeset_puff_2(SVECTOR *pos, SVECTOR *step, int kind, int script)
{
    anime_part part;
    anime_def *def;

    memset(&part, 0, sizeof(part));
    part.pos = *pos;
    part.step = *step;
    part.script = script;
    def = 0;
    switch (kind) {
    case 0:
        def = &smokeset_puff_2_def_0;
        break;
    case 1:
        def = &smokeset_puff_2_def_1;
        break;
    }
    def->parts = &part;
    anime_new(0, 0, def);
}

void smokeset_tiny(SVECTOR *pos)
{
    anime_part part;
    anime_def *def;

    memset(&part, 0, sizeof(part));
    part.pos = *pos;
    part.step = zero_vector;
    part.script = 0;
    part.frame = 0;
    def = &smokeset_tiny_def;
    def->parts = &part;
    anime_new(0, 0, def);
}

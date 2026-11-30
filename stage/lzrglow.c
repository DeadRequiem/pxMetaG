// Glow sprites made by anime.c from presets of their own (texture 0x479F at five sizes, and 0xA9CD for the spark). A
// file of ours (no name found), always between other files.
#include "sdk.h"
#include "anime.h"
#include "lzrglow.h"

typedef struct {
    unsigned char b[32];
} lzrglow_script;

extern SVECTOR zero_vector;
// In each stage's data:
extern anime_def lzrglow_defs[6];       // 300, 1000, 200, 2000 and 20 across, and the spark's

void lzrglow_at_matrix(MATRIX *m)
{
    anime_part part;
    anime_def *def;

    part.pos.vx = m->t[0];
    part.pos.vy = m->t[1];
    part.pos.vz = m->t[2];
    part.step.vx = 0;
    part.step.vy = 0;
    part.step.vz = 0;
    part.script = 1;
    part.frame = 0;
    def = &lzrglow_defs[0];
    def->parts = &part;
    anime_new(0, 0, def);
}

void lzrglow_at(SVECTOR *pos, int script)
{
    anime_part part;
    anime_def *def;

    part.pos = *pos;
    part.step = zero_vector;
    part.script = script;
    part.frame = 0;
    def = &lzrglow_defs[0];
    def->parts = &part;
    anime_new(0, 0, def);
}

void lzrglow_small(SVECTOR *pos)
{
    anime_part part;
    anime_def *def;

    part.pos = *pos;
    part.step = zero_vector;
    part.script = 0;
    part.frame = 0;
    def = &lzrglow_defs[2];
    def->parts = &part;
    anime_new(0, 0, def);
}

void lzrglow_large(SVECTOR *pos, int script)
{
    anime_part part;
    anime_def *def;

    part.pos = *pos;
    part.step = zero_vector;
    part.script = script;
    part.frame = 0;
    def = &lzrglow_defs[3];
    def->parts = &part;
    anime_new(0, 0, def);
}

void lzrglow_dot(SVECTOR *pos)
{
    anime_part part;
    anime_def *def;

    part.pos = *pos;
    part.step = zero_vector;
    part.script = 0;
    part.frame = 0;
    def = &lzrglow_defs[4];
    def->parts = &part;
    anime_new(0, 0, def);
}

void lzrglow_faint(SVECTOR *pos)
{
    anime_part part;
    anime_def *def;

    part.pos = *pos;
    part.step = zero_vector;
    part.script = 0;
    part.frame = 0;
    def = &lzrglow_defs[1];
    def->parts = &part;
    anime_new(0, 0, def);
}

// The spark preset at m's place, size across, its script copied into out with bytes 6 to 8 (r, g, b), 14 (life)
// and 16 to 18 (f6 to f8) given.
void lzrglow_spark(MATRIX *m, int size, unsigned char r, unsigned char g, unsigned char b, unsigned char life,
                   unsigned char f6, unsigned char f7, unsigned char f8, unsigned char *out)
{
    anime_def def;
    anime_part part;

    memset(&part, 0, sizeof(part));
    part.pos.vx = m->t[0];
    part.pos.vy = m->t[1];
    part.pos.vz = m->t[2];
    def = lzrglow_defs[5];
    *(lzrglow_script *)out = *(lzrglow_script *)def.scripts;
    def.scripts = out;
    def.parts = &part;
    def.w = size;
    def.h = size;
    def.scripts[6] = r;
    def.scripts[7] = g;
    def.scripts[8] = b;
    def.scripts[14] = life;
    def.scripts[16] = f6;
    def.scripts[17] = f7;
    def.scripts[18] = f8;
    anime_new(0, 0, &def);
}

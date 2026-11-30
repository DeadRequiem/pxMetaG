// Explosions along a line: one a frame from one point to the other over the frames given, each off the line at
// random by up to the spread on each axis.
#include "sdk.h"
#include "actor.h"
#include "util.h"

typedef struct {
    actor head;
    int map;
    SVECTOR from;
    SVECTOR to;
    int spread;
    int kind;                           // 0 small, 1 medium, 2 large, 3 rising, 4 large or medium, 5 medium or small
    int left;
    int total;
    int step;
} blst_ln_work;

extern int GM_CurrentMap;
// In each stage's data:
extern char blst_ln_file[];             // "blst_ln.c"

void explosion_large(SVECTOR *pos);     // explosion.c's
void explosion_medium(SVECTOR *pos);
void explosion_small(SVECTOR *pos);
void explosion_rising(SVECTOR *pos);

void blst_ln_act(blst_ln_work *work)
{
    SVECTOR pos;

    GM_CurrentMap = work->map;
    pos.vx = work->from.vx + (work->to.vx - work->from.vx) * work->step / work->total +
             rand_around(0x8000) * work->spread / 32768;
    pos.vy = work->from.vy + (work->to.vy - work->from.vy) * work->step / work->total +
             rand_around(0x8000) * work->spread / 32768;
    pos.vz = work->from.vz + (work->to.vz - work->from.vz) * work->step / work->total +
             rand_around(0x8000) * work->spread / 32768;
    switch (work->kind) {
    case 3:
        explosion_rising(&pos);
        break;
    case 4:
        if (rand_below(2)) {
            explosion_large(&pos);
        } else {
            explosion_medium(&pos);
        }
        break;
    case 2:
        explosion_large(&pos);
        break;
    case 5:
        if (rand_below(2)) {
            explosion_medium(&pos);
        } else {
            explosion_small(&pos);
        }
        break;
    case 1:
        explosion_medium(&pos);
        break;
    case 0:
        explosion_small(&pos);
        break;
    }
    if (--work->left < 0) {
        GV_DestroyActor(&work->head);
    }
    work->step++;
}

void blst_ln_die(blst_ln_work *work)
{
}

int blst_ln_init(blst_ln_work *work, int kind, int frames, int spread, SVECTOR *from, SVECTOR *to)
{
    work->map = GM_CurrentMap;
    work->kind = kind;
    work->left = frames;
    work->spread = spread;
    work->from = *from;
    work->to = *to;
    work->total = frames;
    work->step = 0;
    return 0;
}

void *blst_ln_new(int kind, int frames, int spread, SVECTOR *from, SVECTOR *to)
{
    blst_ln_work *work;

    work = actor_new(4, sizeof(blst_ln_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)blst_ln_act, (actor_routine)blst_ln_die, blst_ln_file);
        blst_ln_init(work, kind, frames, spread, from, to);
    }
    return work;
}

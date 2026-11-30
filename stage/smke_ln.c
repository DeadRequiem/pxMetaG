// A line of smoke: seven frames in eight a puff at a point going from one end to the other over the line's life,
// spread at random.
#include "sdk.h"
#include "actor.h"
#include "util.h"
#include "smokeset.h"

typedef struct {
    actor head;
    int map;
    SVECTOR from;
    SVECTOR to;
    SVECTOR dir;                        // each puff's motion
    int spread;                         // the most a puff lies off the line on each axis
    int kind;                           // 0 to 11: the puff's type (kind / 4) and its second number (kind % 4)
    int life;                           // frames left
    int time;                           // the life given
    int count;
    unsigned char rgb[3];               // kinds 8 to 11
} smke_ln_work;

extern int GM_CurrentMap;
// In each stage's data:
extern char smke_ln_file[];             // "smke_ln.c"


void smke_ln_act(smke_ln_work *work)
{
    SVECTOR pos;

    GM_CurrentMap = work->map;
    if (--work->life < 0) {
        GV_DestroyActor(&work->head);
    }
    if ((++work->count & 7) == 0) {
        return;
    }
    pos.vx = work->from.vx + (work->to.vx - work->from.vx) * work->count / work->time +
             rand_around(0x8000) * work->spread / 32768;
    pos.vy = work->from.vy + (work->to.vy - work->from.vy) * work->count / work->time +
             rand_around(0x8000) * work->spread / 32768;
    pos.vz = work->from.vz + (work->to.vz - work->from.vz) * work->count / work->time +
             rand_around(0x8000) * work->spread / 32768;
    switch (work->kind) {
    case 0:
        smokeset_tinted(&pos, &work->dir, 0, 0, 0, 0, 0);
        break;
    case 1:
        smokeset_tinted(&pos, &work->dir, 0, 1, 0, 0, 0);
        break;
    case 2:
        smokeset_tinted(&pos, &work->dir, 0, 2, 0, 0, 0);
        break;
    case 3:
        smokeset_tinted(&pos, &work->dir, 0, 3, 0, 0, 0);
        break;
    case 4:
        smokeset_tinted(&pos, &work->dir, 1, 0, 0, 0, 0);
        break;
    case 5:
        smokeset_tinted(&pos, &work->dir, 1, 1, 0, 0, 0);
        break;
    case 6:
        smokeset_tinted(&pos, &work->dir, 1, 2, 0, 0, 0);
        break;
    case 7:
        smokeset_tinted(&pos, &work->dir, 1, 3, 0, 0, 0);
        break;
    case 8:
        smokeset_tinted(&pos, &work->dir, 2, 0, work->rgb[0], work->rgb[1], work->rgb[2]);
        break;
    case 9:
        smokeset_tinted(&pos, &work->dir, 2, 1, work->rgb[0], work->rgb[1], work->rgb[2]);
        break;
    case 10:
        smokeset_tinted(&pos, &work->dir, 2, 2, work->rgb[0], work->rgb[1], work->rgb[2]);
        break;
    case 11:
        smokeset_tinted(&pos, &work->dir, 2, 3, work->rgb[0], work->rgb[1], work->rgb[2]);
        break;
    }
}

void smke_ln_die(smke_ln_work *work)
{
}

int smke_ln_init(smke_ln_work *work, int kind, int life, int spread, SVECTOR *from, SVECTOR *to, SVECTOR *dir,
                 unsigned char r, unsigned char g, unsigned char b)
{
    work->kind = kind;
    work->life = life;
    work->spread = spread;
    work->map = GM_CurrentMap;
    work->from = *from;
    work->to = *to;
    work->dir = *dir;
    work->rgb[0] = r;
    work->rgb[1] = g;
    work->rgb[2] = b;
    work->time = life;
    work->count = 0;
    return 0;
}

void *smke_ln_new(int kind, int life, int spread, SVECTOR *from, SVECTOR *to, SVECTOR *dir, unsigned char r,
                  unsigned char g, unsigned char b)
{
    smke_ln_work *work;

    work = actor_new(4, sizeof(smke_ln_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)smke_ln_act, (actor_routine)smke_ln_die, smke_ln_file);
        smke_ln_init(work, kind, life, spread, from, to, dir, r, g, b);
    }
    return work;
}

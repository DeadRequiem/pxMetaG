// Paper (s08b and s08br): a target at 'p' that weapons reach; a hit plays sound 64 and lets falling paper go
// (pfall.c), turned to the hit's push, and the next 25 frames are not reached.
#include "sdk.h"
#include "actor.h"
#include "target.h"
#include "control.h"
#include "sound.h"
#include "prim.h"
#include "error.h"
#include "stageutil.h"

typedef struct {
    actor head;
    target *target;
    MATRIX world;
    SVECTOR pos;
    char unknown_4C[0x54 - 0x4C];
    int map;
    int timer;
} paper_work;

extern SVECTOR zero_vector;
// In each stage's data:
extern char paper_file[];               // "paper.c"

int GM_PushTarget(target *self);
// Units of no file:
void *pfall_new(MATRIX *m);

void paper_act(paper_work *work)
{
    MATRIX m;
    target *t;

    GM_CurrentMap = work->map;
    t = work->target;
    if (work->timer != 0) {
        work->timer--;
    } else {
        t->class = 4;
    }
    if (t->damaged & 4) {
        t->damaged &= ~4;
        if (t->life != 0) {
            t->life = 0;
            if (work->timer == 0) {
                sound_play_at(&work->pos, 64);
                m = prim_identity;
                m.t[0] = work->world.t[0];
                m.t[1] = work->world.t[1];
                m.t[2] = work->world.t[2];
                RotMatrixY(ratan2(t->hit_push.vx, t->hit_push.vz), &m);
                pfall_new(&m);
                work->timer = 25;
                t->class = 1;
            }
            t->hit_push = zero_vector;
        }
    }
    GM_MoveTarget(t, &work->pos);
    GM_PushTarget(t);
}

void paper_die(paper_work *work)
{
    GM_FreeTarget(work->target);
}

void paper_make_target(paper_work *work)
{
    SVECTOR zero;
    SVECTOR size;
    target *t;

    zero = zero_vector;
    size.vx = 300;
    size.vy = 500;
    size.vz = 300;
    work->target = t = target_alloc();
    if (!t) {
        assertion_failed(paper_file, 105);
    }
    t->hit_push = zero_vector;
    target_set(t, 4, 0, &size);
    target_set_weapon(t, 1, -1, 0, 0, &zero);
}

int paper_init(paper_work *work, int name, int map)
{
    option_vector0('p', &work->pos);
    paper_make_target(work);
    RotMatrix(&zero_vector, &work->world);
    work->world.t[0] = work->pos.vx;
    work->world.t[1] = work->pos.vy;
    work->world.t[2] = work->pos.vz;
    return 0;
}

void *paper_new(int name, int map)
{
    paper_work *work;

    work = actor_new(5, sizeof(paper_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)paper_act, (actor_routine)paper_die, paper_file);
        if (paper_init(work, name, map) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        work->timer = 0;
        work->map = map;
    }
    return work;
}

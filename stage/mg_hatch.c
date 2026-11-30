// A hatch cover of REX's (s17a, s17ar), model "rex_mhat": blown off with sparks, it spins, falls and bounces,
// blinks from frame 61 and is gone after frame 80.
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "object.h"
#include "geom.h"
#include "anime.h"
#include "util.h"

typedef struct {
    actor head;
    int map;
    gm_object obj;
    MATRIX light[2];
    char unknown_88[0xA8 - 0x88];
    SVECTOR spin;
    SVECTOR pos;
    SVECTOR rot;
    SVECTOR step;
    int frames;
} mg_hatch_work;

extern int GM_CurrentMap;
extern SVECTOR zero_vector;
extern SVECTOR mg_hatch_step;           // {0, 0, 300}, turned by the matrix it starts from
extern unsigned char mg_hatch_model[];  // "rex_mhat"
extern char mg_hatch_file[];            // "mg_hatch.c"

void *spark2_new(MATRIX *m);

// Explosions for the first 6 frames; slowed by an eighth a frame (x and z) and 40 down; below the floor it
// bounces with a quarter of its fall, or ends if it would stay below.
void mg_hatch_act(mg_hatch_work *work)
{
    GM_CurrentMap = work->map;
    if (work->frames < 6) {
        anime_small_explosion(&work->pos);
    }
    vec_add(&work->pos, &work->step, &work->pos);
    vec_add(&work->rot, &work->spin, &work->rot);
    work->step.vx -= work->step.vx / 8;
    work->step.vz -= work->step.vz / 8;
    work->step.vy -= 40;
    work->spin.vx -= work->spin.vx / 16;
    work->spin.vy -= work->spin.vy / 16;
    work->spin.vz -= work->spin.vz / 16;
    if (work->pos.vy < 0) {
        work->pos.vy = -work->pos.vy - 100;
        work->step.vy = -work->step.vy / 4;
        work->step.vx -= work->step.vx / 4;
        work->step.vz -= work->step.vz / 4;
        work->rot = zero_vector;
        work->spin.vx -= work->spin.vx / 2;
        work->spin.vy -= work->spin.vy / 2;
        work->spin.vz -= work->spin.vz / 2;
        if (work->pos.vy < 0) {
            GV_DestroyActor(&work->head);
        }
    }
    geom_place(&work->pos, &work->rot);
    object_act(&work->obj);
    if (work->frames > 60) {
        if (work->frames & 1) {
            work->obj.objs->flags &= ~0x80;
        } else {
            work->obj.objs->flags |= 0x80;
        }
    }
    if (work->frames > 80) {
        GV_DestroyActor(&work->head);
    }
    work->frames++;
}

void mg_hatch_die(mg_hatch_work *work)
{
    GM_FreeObject(&work->obj);
}

int mg_hatch_init(mg_hatch_work *work, MATRIX *m)
{
    object_init(&work->obj, name_code(mg_hatch_model), 109, 0);
    GM_ConfigObjectLight(&work->obj, work->light);
    ApplyMatrixSV(m, &mg_hatch_step, &work->step);
    work->pos.vx = m->t[0];
    work->pos.vy = m->t[1];
    work->pos.vz = m->t[2];
    work->spin.vx = rand_below(256);
    work->spin.vy = rand_around(256);
    work->spin.vz = rand_around(256);
    work->frames = 0;
    work->map = GM_CurrentMap;
    spark2_new(m);
    return 0;
}

// A hatch cover blown off at m (REX's).
void *mg_hatch_new(MATRIX *m)
{
    mg_hatch_work *work;

    work = actor_new(5, sizeof(mg_hatch_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)mg_hatch_act, (actor_routine)mg_hatch_die, mg_hatch_file);
        if (mg_hatch_init(work, m) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}

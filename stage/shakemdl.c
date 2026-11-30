// Shaking model: one axis of every point of a loaded model moved by 16 sine waves by a level easing toward a target;
// message 0xD368 sets the target and turns it on, 0x9873 off; the points are put back when it ends.
#include "sdk.h"
#include "actor.h"
#include "cache.h"
#include "dg.h"
#include "mem.h"
#include "message.h"
#include "util.h"
#include "approach.h"
#include "stageutil.h"

typedef struct {
    actor head;
    int name;                           // for messages
    int on;
    int level;                          // the shake's size now
    int axis;                           // 0 x, 1 y, 2 z
    int target;
    int speed;                          // level's step a frame
    dg_kmd *kmd;
    short phase[16];
    short rate[16];                     // added to each phase a frame
    short *saved;                       // the axis of every point, as loaded
} shakemdl_work;

// In each stage's data:
extern char shakemdl_file[];            // "shakemdl.c"


int shakemdl_save(shakemdl_work *work);
int shakemdl_apply(shakemdl_work *work, short *offsets);
int shakemdl_restore(shakemdl_work *work);

void shakemdl_act(shakemdl_work *work)
{
    message *msg;
    int n;
    int level;
    short *out;
    short *phase;
    short *rate;
    int i;

    n = message_receive(work->name, &msg);
    for (; n > 0; n--, msg++) {
        switch (msg->data[0]) {
        case 0x3223:                    // "kill"
            GV_DestroyActor(&work->head);
            return;
        case 0xD368:
            work->target = msg->data[1];
            work->speed = msg->data[2];
            work->on = 1;
            break;
        case 0x9873:
            work->on = 0;
            break;
        }
    }
    if (work->on) {
        phase = work->phase;
        rate = work->rate;
        out = (short *)getScratchAddr(0);
        level = approach_step(work->level, work->target, work->speed);
        work->level = level;
        for (i = 16; i > 0; i--) {
            *out++ = (rsin(*phase) * level) >> 12;
            *phase++ += *rate++;
        }
        shakemdl_apply(work, (short *)getScratchAddr(0));
        if (work->level == 0 && work->target == 0) {
            work->on = 0;
        }
    }
}

void shakemdl_die(shakemdl_work *work)
{
    shakemdl_restore(work);             // even when the init failed (open-items.md)
    if (work->saved) {
        mem_free_area2((char *)work->saved);
    }
}

int shakemdl_init(shakemdl_work *work, int model)
{
    short *phase;
    short *rate;
    int i;

    work->kmd = GV_GetCache(cache_id(model, 'k'));
    if (shakemdl_save(work)) {
        return -1;
    }
    phase = work->phase;
    rate = work->rate;
    for (i = 16; i > 0; i--) {
        *phase++ = rand_below(4096);
        *rate++ = rand_below(64) + 16;
    }
    return 0;
}

void *shakemdl_new(int name, int map)
{
    shakemdl_work *work;
    int model;

    work = actor_new(5, sizeof(shakemdl_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)shakemdl_act, (actor_routine)shakemdl_die, shakemdl_file);
        model = option_int0('m');
        work->axis = option_int0('a');
        if (shakemdl_init(work, model) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        work->name = name;
        work->on = option_int('f', 1);
        work->target = work->level = option_int('s', 50);
    }
    return work;
}

void *shakemdl_new_model(int model, int axis, int level)
{
    shakemdl_work *work;

    work = actor_new(5, sizeof(shakemdl_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)shakemdl_act, (actor_routine)shakemdl_die, shakemdl_file);
        work->axis = axis;
        if (shakemdl_init(work, model) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        work->name = 30531;
        work->on = 1;
        work->level = level;
        work->target = level;
    }
    return work;
}

// Keeps the axis of every point.
int shakemdl_save(shakemdl_work *work)
{
    dg_kmd *kmd;
    dg_model *m;
    short *buf;
    short *v;
    int n;
    int i;
    int j;

    kmd = work->kmd;
    n = 0;
    for (i = kmd->n_parts, m = kmd->parts; i > 0; m++, i--) {
        n += m->n_vertices;
    }
    buf = mem_alloc_area2(n * 2);
    work->saved = buf;
    if (!buf) {
        return -1;
    }
    for (i = kmd->n_parts, m = kmd->parts; i > 0; m++, i--) {
        v = &m->vertices->vx + work->axis;
        for (j = m->n_vertices; j > 0; j--) {
            *buf++ = *v;
            v += 4;
        }
    }
    return 0;
}

// The kept points moved by offsets[0..15] in turn.
// Not built: kept as assembly until it matches (open-items.md).
int shakemdl_apply(shakemdl_work *work, short *offsets)
{
    dg_kmd *kmd;
    dg_model *m;
    short *buf;
    short *v;
    int k;
    int i;
    int j;

    kmd = work->kmd;
    buf = work->saved;
    k = 0;
    for (i = kmd->n_parts, m = kmd->parts; i > 0; i--, m++) {
        v = &m->vertices->vx + work->axis;
        for (j = m->n_vertices; j > 0; j--) {
            *v = *buf++ + offsets[k];
            k = (k + 1) & 15;
            v += 4;
        }
    }
    return 0;
}

int shakemdl_restore(shakemdl_work *work)
{
    dg_kmd *kmd;
    dg_model *m;
    short *buf;
    short *v;
    int i;
    int j;

    kmd = work->kmd;
    buf = work->saved;
    for (i = kmd->n_parts, m = kmd->parts; i > 0; i--, m++) {
        v = &m->vertices->vx + work->axis;
        for (j = m->n_vertices; j > 0; j--) {
            *v = *buf++;
            v += 4;
        }
    }
    return 0;
}

// The ninja's afterimage (s08b, s08br): the frame lag frames back of its pose, on "njatrans", see-through. State
// word: 0 hidden, 1 shown, 2 two frames 500 off a random way on x and z, the ninja see-through too.
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "object.h"
#include "light.h"
#include "util.h"

typedef struct {
    actor head;
    gm_object_full obj;
    gm_object *src;
    SVECTOR *light_pos;                 // never set: the light is worked out at address 0
    SVECTOR rots[32][16];               // the source's last 32 frames
    MATRIX worlds[32];
    int now;
    int lag;
    int *state;
    unsigned char shown[32];
    int frames;
    int shake;
    MATRIX light[2];
} bunsin2_work;

// In each stage's data:
extern unsigned char bunsin2_model[];   // "njatrans"
extern char bunsin2_file[];             // "bunsin2.c"

void bunsin2_seethrough_on(dg_obj *objs)
{
    int i;

    for (i = 0; i < 16; i++) {
        objs->parts[i].model->flags |= 2;
    }
}

void bunsin2_seethrough_off(dg_obj *objs)
{
    int i;

    for (i = 0; i < 16; i++) {
        objs->parts[i].model->flags &= ~2;
    }
}

void bunsin2_record(bunsin2_work *work)
{
    SVECTOR *from;
    SVECTOR *to;
    int i;

    if (++work->now >= 32) {
        work->now = 0;
    }
    work->worlds[work->now] = work->src->objs->world;
    to = work->rots[work->now];
    from = work->src->objs->rots;
    for (i = 0; i < 16; i++) {
        *to = *from;
        to++;
        from++;
    }
}

void bunsin2_check(bunsin2_work *work)
{
    SVECTOR v;
    int state;

    state = *work->state;
    if (state == 2) {
        bunsin2_seethrough_on(work->src->objs);
        work->shake = state;
    }
    if (work->shake > 0) {
        vec_from_dir(rand_below(4096), 500, &v);
        work->worlds[work->now].t[0] += v.vx;
        work->worlds[work->now].t[2] += v.vz;
        work->shown[work->now] = 2;
        if (--work->shake == 0) {
            bunsin2_seethrough_off(work->src->objs);
        }
    } else if (state == 0) {
        work->shown[work->now] = 0;
    } else {
        work->shown[work->now] = 1;
    }
}

void bunsin2_show(bunsin2_work *work)
{
    dg_obj *objs;
    int i;

    i = work->now - work->lag;
    if (i < 0) {
        i += 32;
    }
    objs = work->obj.head.objs;
    objs->world = work->worlds[i];
    objs->rots = work->rots[i];
    if (work->shown[i]) {
        objs->flags &= ~0x80;
    } else {
        objs->flags |= 0x80;
    }
    work->frames++;
}

void bunsin2_act(bunsin2_work *work)
{
    bunsin2_record(work);
    bunsin2_check(work);
    bunsin2_show(work);
    DG_GetLightMatrix2(work->light_pos, work->light);
}

void bunsin2_die(bunsin2_work *work)
{
    GM_FreeObject(&work->obj.head);
}

int bunsin2_init(bunsin2_work *work, gm_object *src, int lag, int *state)
{
    gm_object_full *obj;
    int i;
    int t;

    obj = &work->obj;
    GM_InitObject(obj, name_code(bunsin2_model), 813, 0);
    GM_ConfigObjectJoint(&obj->head);
    GM_ConfigObjectLight(&obj->head, work->light);
    for (i = 0; i < 16; i++) {
        obj->head.objs->parts[i].model->flags |= 2;
    }
    work->src = src;
    work->lag = lag;
    work->now = 0;
    work->frames = 0;
    work->shake = 0;
    work->state = state;
    // Dimmer the further back; the act's DG_GetLightMatrix2 sets these anew before anything is drawn.
    t = (8 - lag) * 10 + 40;
    work->light[0].t[0] = t;
    work->light[0].t[1] = t;
    work->light[0].t[2] = t;
    return 0;
}

void *bunsin2_new(gm_object *src, int lag, int *state)
{
    bunsin2_work *work;

    work = actor_new(5, sizeof(bunsin2_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)bunsin2_act, (actor_routine)bunsin2_die, bunsin2_file);
        if (bunsin2_init(work, src, lag, state) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}

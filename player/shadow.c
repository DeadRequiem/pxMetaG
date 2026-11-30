// A shadow under a body (0x80061E70-0x80062554): its own object, placed at the floor under the body each frame and
// sized from four of the body's parts.

#include "sdk.h"
#include "actor.h"
#include "control.h"
#include "object.h"
#include "dg.h"
#include "prim.h"
#include "matrix.h"
#include "approach.h"
#include "util.h"
#include "shadow.h"

typedef struct {
    actor head;
    control *ctrl;
    gm_object *body;
    gm_object obj;
    MATRIX light[2];
    int color;                          // set, not read here
    int visible;
    SVECTOR parts;                      // the four parts' numbers
} shadow_work;

// The scratchpad's use.
typedef struct {
    SVECTOR pts[4];
    SVECTOR v;
    VECTOR out;
    MATRIX mat;
} shadow_scratch;

// The shadow's size: the four parts' spread in the body's own x and z, half of each, and 100 more
// across (200 more both ways while the spread in z is 500 or less).
// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
void shadow_size(shadow_work *work)
{
    shadow_scratch *s;
    dg_obj *objs;
    short *ind;
    SVECTOR *p;
    SVECTOR *q;
    int k;
    int t0;
    int t1;
    int t2;
    int x;
    int z;
    int maxx;
    int minx;
    int maxz;
    int minz;
    int w;
    int h;

    s = (shadow_scratch *)getScratchAddr(0);
    ind = &work->parts.vx;
    for (k = 4, p = s->pts; k > 0; k--, p++) {
        p->vx = work->body->objs->parts[*ind].world.t[0];
        p->vy = work->body->objs->parts[*ind].world.t[1];
        p->vz = work->body->objs->parts[*ind].world.t[2];
        ind++;
    }
    s->mat = work->body->objs->world;
    s->mat.t[0] = t0 = work->body->objs->parts[0].world.t[0];
    s->mat.t[1] = t1 = work->body->objs->parts[0].world.t[1];
    s->mat.t[2] = t2 = work->body->objs->parts[0].world.t[2];
    maxx = -32000;
    minx = 32000;
    maxz = -32000;
    minz = 32000;
    matrix_transpose(&s->mat, &s->mat);
    SetRotMatrix(&s->mat);
    for (k = 4, q = s->pts; k > 0; k--, q++) {
        s->v.vx = q->vx - t0;
        s->v.vy = q->vy - t1;
        s->v.vz = q->vz - t2;
        ApplyRotMatrix(&s->v, &s->out);
        x = s->out.vx;
        if (x > maxx) {
            maxx = x;
        }
        if (x < minx) {
            minx = x;
        }
        z = s->out.vz;
        if (z > maxz) {
            maxz = z;
        }
        if (z < minz) {
            minz = z;
        }
    }
    w = (maxx - minx) / 2;
    h = (maxz - minz) / 2;
    objs = work->obj.objs;
    objs->world = prim_identity;
    if (h > 500) {
        w += 100;
    } else {
        w += 200;
        h += 200;
    }
    objs->world.m[0][0] = w;
    objs->world.m[2][2] = h;
}

// Under the body at the floor's height, turned with the control; drawn in front (ot offset -500) while
// the body is less than 450 above the floor, else easing back to 150.
void shadow_place(shadow_work *work)
{
    dg_obj *objs;

    objs = work->obj.objs;
    RotMatrixY(work->ctrl->rot.vy, &objs->world);
    objs->world.t[0] = work->body->objs->world.t[0];
    objs->world.t[2] = work->body->objs->world.t[2];
    objs->world.t[1] = work->ctrl->floor;
    if (work->ctrl->pos.vy - work->ctrl->floor < 450) {
        objs->parts[0].ot_offset = -500;
    } else {
        objs->parts[0].ot_offset = approach_eighth(objs->parts[0].ot_offset, 150);
    }
}

// Hidden while the body is hidden or visible is 0.
void shadow_act(shadow_work *work)
{
    int map;

    if ((work->body->objs->flags & 0x80) || !work->visible) {
        work->obj.objs->flags |= 0x80;
        return;
    }
    work->obj.objs->flags &= ~0x80;
    shadow_size(work);
    shadow_place(work);
    map = work->body->map;
    work->obj.objs->groups = map;
}

void shadow_die(shadow_work *work)
{
    GM_FreeObject(&work->obj);
}

// Model "kage" with texture "shadow", lit by its own two matrices.
int shadow_init(shadow_work *work, control *ctrl, gm_object *body, SVECTOR parts)
{
    int map;

    object_init(&work->obj, name_code("kage"), 365, 0);
    GM_ConfigObjectLight(&work->obj, work->light);
    map = body->map;
    work->obj.objs->groups = map;
    work->light[0].m[1][1] = -4096;
    work->light[1].m[0][1] = 1152;
    work->light[1].m[1][1] = 1152;
    work->light[1].m[2][1] = 1152;
    work->light[0].t[0] = 0;
    work->light[0].t[1] = 0;
    work->light[0].t[2] = 0;
    work->obj.objs->parts[0].model->flags |= 2;
    work->obj.objs->parts[0].model->textures[0] = name_code("shadow");
    work->ctrl = ctrl;
    work->body = body;
    work->parts = parts;
    work->color = 0x2C484848;
    work->visible = 1;
    return 0;
}

void *shadow_new(control *ctrl, gm_object *body, SVECTOR parts)
{
    shadow_work *work;

    work = actor_new(5, sizeof(shadow_work));
    if (!work) {
        return 0;
    }
    actor_set_routines(&work->head, (actor_routine)shadow_act, (actor_routine)shadow_die, "shadow.c");
    if (shadow_init(work, ctrl, body, parts) < 0) {
        GV_DestroyActor(&work->head);
        return 0;
    }
    return work;
}

// visible, if given, gets the flag that shows or hides the shadow.
void *NewHumanShadow2(control *ctrl, gm_object *body, SVECTOR parts, int **visible)
{
    shadow_work *work;

    work = shadow_new(ctrl, body, parts);
    if (work && visible) {
        *visible = &work->visible;
    }
    return work;
}

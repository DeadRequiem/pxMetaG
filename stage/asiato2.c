// Footprints for another walker than the player (asiato.c's twin): its maker gives the walker's control and object,
// the prints' life and the word whose low bits tell which foot steps; 64 places are kept.
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "prim.h"
#include "chanl.h"
#include "geom.h"
#include "control.h"
#include "object.h"
#include "util.h"

typedef struct {
    actor head;
    dg_prim *prim;
    dg_texture *tex;
    SVECTOR verts[4];
    int time;                           // its age in frames
    int slot;                           // its place in asiato2_marks
    int unknown_50;
    int life;                           // it ends when time passes life - 300, fading from life - 690
} asiato2_print;

typedef struct {
    actor head;
    control *ctrl;                      // the walker's
    gm_object *obj;
    int age;                            // a new print's starting time: 0, or higher just after area 0xCA85
    int after;                          // frames left after leaving area 0xCA85
    int life;                           // the prints'
    int *steps;                         // bits 0 and 1: the foot stepping this frame (1 or 2)
} asiato2_work;

// The prints' places, newest at next - 1; each pad 1 while its print lasts.
typedef struct {
    SVECTOR at[64];
    short next;
    short count;                        // prints shown
} asiato2_list;

extern int GM_CurrentMap;
// In each stage's data:
extern asiato2_list asiato2_marks;      // emptied by asiato2_init
extern char asiato2_life_text[];        // "asiato time = %d \n"
extern char asiato2_count_text[];       // "asi1 num=%d\n"
extern char asiato2_file[];             // "asiato2.c", both actors'

void asiato2_shade(dg_prim *prim, dg_texture *tex, int r, int g, int b)
{
    POLY_FT4 *pack;

    pack = (POLY_FT4 *)prim->packs[0];
    pack->r0 = r;
    pack->g0 = g;
    pack->b0 = b;
    pack = (POLY_FT4 *)prim->packs[1];
    pack->r0 = r;
    pack->g0 = g;
    pack->b0 = b;
}

void asiato2_vector(SVECTOR *v, int x, int y, int z)
{
    v->vx = x;
    v->vy = y;
    v->vz = z;
}

void asiato2_print_act(asiato2_print *work)
{
    int left;
    int shade;

    if (++work->time > work->life - 300) {
        GV_DestroyActor(&work->head);
    }
    left = work->life - work->time;
    if (left < 690) {
        shade = 48 - (690 - left) * 48 / 690;
        asiato2_shade(work->prim, work->tex, shade, shade, shade);
    } else {
        asiato2_shade(work->prim, work->tex, 48, 48, 48);
    }
}

// abr 0 to 3 the blending; 4 or more none.
// Not built: kept as assembly until it matches (open-items.md).
void asiato2_quad(POLY_FT4 *p, dg_texture *tex, int abr, int r, int g, int b)
{
    int u;
    int v;
    int w;
    int h;

    setlen(p, 9);
    setcode(p, 0x2C);
    p->r0 = r;
    p->g0 = g;
    p->b0 = b;
    if (abr < 4) {
        setSemiTrans(p, 1);
        u = tex->u;
        w = tex->w;
        v = tex->v;
        h = tex->h;
        p->u0 = u;
        p->v0 = v;
        p->u1 = u + w;
        p->v1 = v;
        p->u2 = u;
        p->v2 = v + h;
        p->u3 = u + w;
        p->v3 = v + h;
        p->tpage = tex->tpage;
        p->clut = tex->clut;
        p->tpage = (p->tpage & ~0x60) | abr << 5;
    } else {
        u = tex->u;
        w = tex->w;
        v = tex->v;
        h = tex->h;
        p->u0 = u;
        p->v0 = v;
        p->u1 = u + w;
        p->v1 = v;
        p->u2 = u;
        p->v2 = v + h;
        p->u3 = u + w;
        p->v3 = v + h;
        p->tpage = tex->tpage;
        p->clut = tex->clut;
    }
}

// foot 1 or 2: which way the print is turned; floor its height, dir the walker's turn.
int asiato2_print_init(asiato2_print *work, MATRIX *m, int foot, int floor, int dir)
{
    SVECTOR rot;
    SVECTOR pos;
    dg_prim *prim;
    dg_texture *tex;

    asiato2_vector(&rot, 0, dir, 0);
    if (foot == 1) {
        asiato2_vector(&work->verts[1], -70, 0, -140);
        asiato2_vector(&work->verts[0], 70, 0, -140);
        asiato2_vector(&work->verts[3], -70, 0, 140);
        asiato2_vector(&work->verts[2], 70, 0, 140);
    } else {
        asiato2_vector(&work->verts[0], -70, 0, -140);
        asiato2_vector(&work->verts[1], 70, 0, -140);
        asiato2_vector(&work->verts[2], -70, 0, 140);
        asiato2_vector(&work->verts[3], 70, 0, 140);
    }
    prim = prim_make(0x12, 1, 0, work->verts, 0);
    if (prim) {
        chanl_queue_prim(prim);
        prim->groups = GM_CurrentMap;
    }
    work->prim = prim;
    if (!prim) {
        return -1;
    }
    pos.vx = m->t[0];
    pos.vy = m->t[1];
    pos.vz = m->t[2];
    pos.vy = floor;
    tex = text_get(0xDC55);             // "asiato"
    work->tex = tex;
    if (!tex) {
        return -1;
    }
    asiato2_quad((POLY_FT4 *)prim->packs[0], tex, 2, 48, 48, 48);
    asiato2_quad((POLY_FT4 *)prim->packs[1], tex, 2, 48, 48, 48);
    geom_place(&pos, &rot);
    geom_read_matrix_2(&work->prim->world);
    return 0;
}

void asiato2_print_die(asiato2_print *work)
{
    dg_prim *prim;

    prim = work->prim;
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
    asiato2_marks.at[work->slot].pad = 0;
    asiato2_marks.count--;
}

void *asiato2_print_new(MATRIX *m, int foot, int floor, int slot, int time, int dir, int life)
{
    asiato2_print *work;

    work = actor_new(4, sizeof(asiato2_print));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)asiato2_print_act, (actor_routine)asiato2_print_die,
                           asiato2_file);
        work->slot = slot;
        work->life = life;
        printf(asiato2_life_text, life);
        if (asiato2_print_init(work, m, foot, floor, dir) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        work->time = time;
    }
    return work;
}

// Whether the walker's control is in a named area with this code (its trap event's list).
int asiato2_in_area(asiato2_work *work, int code)
{
    int unused[1];
    trap_event *ev;
    int i;

    ev = &work->ctrl->event;
    for (i = 0; i < ev->n; i++) {
        if (ev->list[i] == code) {
            return 1;
        }
    }
    return 0;
}

// Whether the walker's ground takes prints: none inside area 0xCA85 (word not found), and for 360 frames after it,
// prints starting older; otherwise in "asiato".
int asiato2_ground(asiato2_work *work)
{
    work->age = 0;
    if (asiato2_in_area(work, 0xCA85)) {
        work->after = 360;
        return 0;
    }
    if (work->after > 0) {
        work->age = 360 - work->after;
        work->after--;
        return 1;
    }
    return asiato2_in_area(work, 0xDC55);
}

// The foot stepping this frame on ground that takes prints, or 0.
int asiato2_foot(asiato2_work *work)
{
    int foot;

    foot = *work->steps & 3;
    if (!foot) {
        return 0;
    }
    return asiato2_ground(work) ? foot : 0;
}

void asiato2_add(asiato2_work *work)
{
    printf(asiato2_count_text, asiato2_marks.count);
    asiato2_marks.at[asiato2_marks.next] = work->ctrl->pos;
    asiato2_marks.at[asiato2_marks.next].pad = 1;
    asiato2_marks.count++;
    if (++asiato2_marks.next >= 64) {
        asiato2_marks.next = 0;
    }
}

void asiato2_act(asiato2_work *work)
{
    MATRIX *m;
    int foot;

    foot = asiato2_foot(work);
    if (foot && asiato2_marks.count < 64) {
        if (foot == 1) {
            m = &work->obj->objs->parts[12].world;
        } else {
            m = &work->obj->objs->parts[15].world;
        }
        asiato2_add(work);
        GM_CurrentMap = work->ctrl->map->bits;
        asiato2_print_new(m, foot, work->ctrl->floor, asiato2_marks.next - 1, work->age, work->ctrl->rot.vy,
                          work->life);
    }
}

void asiato2_die(asiato2_work *work)
{
}

void asiato2_init(asiato2_work *work)
{
    int i;

    for (i = 0; i < 64; i++) {
        asiato2_vector(&asiato2_marks.at[i], 0, 0, 0);
        asiato2_marks.at[i].pad = 0;
    }
    asiato2_marks.next = 0;
    asiato2_marks.count = 0;
    work->after = 0;
}

void *asiato2_new(control *ctrl, gm_object *obj, int life, int *steps)
{
    asiato2_work *work;

    work = actor_new(4, sizeof(asiato2_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)asiato2_act, (actor_routine)asiato2_die, asiato2_file);
        work->ctrl = ctrl;
        work->obj = obj;
        work->life = life;
        work->steps = steps;
        asiato2_init(work);
    }
    return work;
}

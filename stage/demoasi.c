// Footprints in the demos (ending, s20a): asiato.c's prints, made by a demo event (demoplay.c, entry 0x0010) at a
// matrix's place and a floor's height. Each lasts its life less 299 frames, fading from 690 before its life's end.
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "prim.h"
#include "chanl.h"
#include "geom.h"
#include "control.h"

typedef struct {
    actor head;
    int groups;                         // GM_CurrentMap at its making (not read by this file)
    dg_prim *prim;
    dg_texture *tex;
    MATRIX *m;                          // the maker's; its t[1] is set to the floor
    char unknown_30[16];
    SVECTOR verts[4];
    int life;                           // 690 from demoasi_new
    int time;
} demoasi_work;

// In each stage's data:
extern char demoasi_file[];             // "demoasi.c"

void demoasi_shade(dg_prim *prim, dg_texture *tex, int r, int g, int b)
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

void demoasi_vector(SVECTOR *v, short x, short y, short z)
{
    v->vx = x;
    v->vy = y;
    v->vz = z;
}

void demoasi_act(demoasi_work *work)
{
    int left;
    int shade;

    if (++work->time > work->life - 300) {
        GV_DestroyActor(&work->head);
    }
    left = work->life - work->time;
    if (left < 690) {
        shade = 48 - (690 - left) * 48 / 690;
        demoasi_shade(work->prim, work->tex, shade, shade, shade);
    }
}

// abr 0 to 3 the blending; 4 or more none.
// Not built: kept as assembly until it matches (open-items.md).
void demoasi_quad(POLY_FT4 *p, dg_texture *tex, int abr, int r, int g, int b)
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

// foot 1 or 2: which way the print is turned.
int demoasi_init(demoasi_work *work, int foot, int floor, int life)
{
    dg_prim *prim;
    dg_texture *tex;

    work->life = life;
    if (foot == 1) {
        demoasi_vector(&work->verts[1], -70, 0, -140);
        demoasi_vector(&work->verts[0], 70, 0, -140);
        demoasi_vector(&work->verts[3], -70, 0, 140);
        demoasi_vector(&work->verts[2], 70, 0, 140);
    } else {
        demoasi_vector(&work->verts[0], -70, 0, -140);
        demoasi_vector(&work->verts[1], 70, 0, -140);
        demoasi_vector(&work->verts[2], -70, 0, 140);
        demoasi_vector(&work->verts[3], 70, 0, 140);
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
    work->groups = GM_CurrentMap;
    work->time = 0;
    work->m->t[1] = floor;
    tex = text_get(0xDC55);             // "asiato"
    work->tex = tex;
    if (!tex) {
        return -1;
    }
    demoasi_quad((POLY_FT4 *)prim->packs[0], tex, 2, 48, 48, 48);
    demoasi_quad((POLY_FT4 *)prim->packs[1], tex, 2, 48, 48, 48);
    geom_set_matrix(work->m);
    geom_read_matrix_2(&work->prim->world);
    return 0;
}

void demoasi_die(demoasi_work *work)
{
    dg_prim *prim;

    prim = work->prim;
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
}

void *demoasi_new(MATRIX *m, int foot, int floor)
{
    demoasi_work *work;

    work = actor_new(4, sizeof(demoasi_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)demoasi_act, (actor_routine)demoasi_die, demoasi_file);
        work->m = m;
        if (demoasi_init(work, foot, floor, 690) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}

// As demoasi_new with the life given; no caller found (searched: calls, the stages' data and entry tables).
void *demoasi_new_life(MATRIX *m, int foot, int floor, int life)
{
    demoasi_work *work;

    work = actor_new(4, sizeof(demoasi_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)demoasi_act, (actor_routine)demoasi_die, demoasi_file);
        work->m = m;
        if (demoasi_init(work, foot, floor, life) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}

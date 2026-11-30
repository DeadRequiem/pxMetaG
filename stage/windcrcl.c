// Wind ring: a "hind_wind01" ring at a copy of the given matrix that widens, wobbles and fades out.
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "prim.h"
#include "chanl.h"
#include "geom.h"
#include "approach.h"
#include "util.h"

typedef struct {
    actor head;
    int map;
    dg_prim *prim;
    SVECTOR verts[128];
    MATRIX world;
    int size;
    int grow;
    int wobble;
    int angle;
    int time;
} windcrcl_work;

extern int GM_CurrentMap;
// In each stage's data:
extern unsigned char windcrcl_texture[];    // "hind_wind01"
extern char windcrcl_file[];                // "windcrcl.c"

typedef struct {
    MATRIX m;
    SVECTOR inner[33];
    SVECTOR outer[33];
} windcrcl_ring_work;                   // scratchpad layout

#define WINDCRCL_RING ((windcrcl_ring_work *)getScratchAddr(0))

// The ring's 32 quads, each outer pair first: between a circle of radius size on the ground and one of radius x at
// height y.
void windcrcl_ring(SVECTOR *verts, int size, int x, int y)
{
    windcrcl_ring_work *w;
    SVECTOR *p;
    int i;
    int a;
    int c;
    int s;

    w = WINDCRCL_RING;
    a = 0;
    p = w->inner;
    for (i = 32; i > 0; i--) {
        c = rcos(a);
        s = rsin(a);
        p->vx = c;
        p->vy = 4096;
        p->vz = s;
        p[33] = *p;
        p++;
        a += 128;
    }
    *p = w->inner[0];
    p[33] = *p;
    w->m = prim_identity;
    w->m.m[0][0] = size;
    w->m.m[2][2] = size;
    w->m.m[1][1] = 0;
    SetRotMatrix(&w->m);
    p = w->inner;
    geom_rotate(p, p, 33);
    w->m.m[0][0] = x;
    w->m.m[2][2] = x;
    w->m.m[1][1] = y;
    SetRotMatrix(&w->m);
    p = w->outer;
    geom_rotate(p, p, 33);
    p = w->inner;
    for (i = 32; i > 0; i--) {
        verts[3] = p[0];
        verts[2] = p[1];
        verts[1] = p[33];
        verts[0] = p[34];
        verts += 4;
        p++;
    }
}

// n see-through quads of tex, in both buffers' packets.
void windcrcl_polys(POLY_FT4 *p0, POLY_FT4 *p1, int n, dg_texture *tex)
{
    int u0;
    int v0;
    int w0;
    int h0;
    int u1;
    int v1;
    int w1;
    int h1;

    while (--n >= 0) {
        setPolyFT4(p0);
        setSemiTrans(p0, 1);
        setPolyFT4(p1);
        setSemiTrans(p1, 1);
        u0 = tex->u;
        w0 = tex->w;
        v0 = tex->v;
        h0 = tex->h;
        p0->u0 = u0;
        p0->v0 = v0;
        p0->u1 = u0 + w0;
        p0->v1 = v0;
        p0->u2 = u0;
        p0->v2 = v0 + h0;
        p0->u3 = u0 + w0;
        p0->v3 = v0 + h0;
        p0->tpage = tex->tpage;
        p0->clut = tex->clut;
        u1 = tex->u;
        w1 = tex->w;
        v1 = tex->v;
        h1 = tex->h;
        p1->u0 = u1;
        p1->v0 = v1;
        p1->u1 = u1 + w1;
        p1->v1 = v1;
        p1->u2 = u1;
        p1->v2 = v1 + h1;
        p1->u3 = u1 + w1;
        p1->v3 = v1 + h1;
        p1->tpage = tex->tpage;
        p1->clut = tex->clut;
        p0++;
        p1++;
    }
}

// n packets of both buffers one grey.
void windcrcl_shade(POLY_FT4 *p0, POLY_FT4 *p1, int n, int shade)
{
    while (--n >= 0) {
        setRGB0(p0, shade, shade, shade);
        p0++;
        setRGB0(p1, shade, shade, shade);
        p1++;
    }
}

void windcrcl_act(windcrcl_work *work)
{
    dg_prim *prim;
    short time;
    int x;

    time = --work->time;
    GM_CurrentMap = work->map;
    if (time <= 0) {
        GV_DestroyActor(&work->head);
        return;
    }
    prim = work->prim;
    x = work->size + work->wobble * rcos(work->angle) / 4096;
    windcrcl_ring(work->verts, work->size, x, work->wobble * rsin(work->angle) / 4096);
    work->size += work->grow;
    work->grow -= work->grow / 8;
    work->angle = approach_eighth(work->angle, 0);
    geom_set_matrix(&work->world);
    geom_read_matrix_2(&prim->world);
    prim->flags &= ~0x100;
    windcrcl_shade((POLY_FT4 *)prim->packs[0], (POLY_FT4 *)prim->packs[1], 32, time * 8);
}

void windcrcl_die(windcrcl_work *work)
{
    dg_prim *prim;

    prim = work->prim;
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
}

int windcrcl_init(windcrcl_work *work, MATRIX *world, int size)
{
    dg_prim *prim;
    dg_texture *tex;

    work->angle = 600;
    work->map = GM_CurrentMap;
    prim = prim_make(18, 32, 0, work->verts, 0);
    if (prim) {
        chanl_queue_prim(prim);
        prim->groups = GM_CurrentMap;
    }
    work->prim = prim;
    if (!prim) {
        return -1;
    }
    tex = text_get(name_code(windcrcl_texture));
    if (!tex) {
        return -1;
    }
    windcrcl_polys((POLY_FT4 *)prim->packs[0], (POLY_FT4 *)prim->packs[1], 32, tex);
    prim->ot_offset = 1000;
    prim->flags |= 0x100;
    work->world = *world;
    work->time = 16;
    return 0;
}

void *windcrcl_new(MATRIX *world, int size)
{
    windcrcl_work *work;

    work = actor_new(5, sizeof(windcrcl_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)windcrcl_act, (actor_routine)windcrcl_die, windcrcl_file);
        work->size = size / 2;
        work->wobble = work->grow = work->size / 5;
        if (windcrcl_init(work, world, size) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}

void *windcrcl_new_full(MATRIX *world, int size, int wobble, int grow, int time)
{
    windcrcl_work *work;

    work = actor_new(5, sizeof(windcrcl_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)windcrcl_act, (actor_routine)windcrcl_die, windcrcl_file);
        work->size = size / 2;
        work->wobble = wobble;
        work->grow = grow;
        if (windcrcl_init(work, world, size) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        work->time = time;
    }
    return work;
}

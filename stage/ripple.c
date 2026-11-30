// Ripple: a ring of 8 "ripple" quads at a matrix's place, growing for 64 frames as it fades.
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "prim.h"
#include "chanl.h"
#include "geom.h"
#include "util.h"

typedef struct {
    actor head;
    int map;
    dg_prim *prim;
    SVECTOR verts[32];                  // 8 quads
    MATRIX m;                           // its place, its scale growing
    int time;
} ripple_work;

extern int GM_CurrentMap;
extern SVECTOR zero_vector;
// In each stage's data:
extern unsigned char ripple_tex[];          // "ripple"
extern char ripple_file[];                  // "ripple.c"

// n quads of a ring, each turned 512 (45 degrees) from the one before; size in 4096ths.
void ripple_ring(SVECTOR *verts, int n, int size)
{
    SVECTOR quad[4];
    MATRIX m;
    SVECTOR rot;

    quad[1].vx = -915;
    quad[1].vy = 0;
    quad[1].vz = 2100;
    quad[3].vx = 915;
    quad[3].vy = 0;
    quad[3].vz = 2100;
    quad[0].vx = -915;
    quad[0].vy = 0;
    quad[0].vz = 1748;
    quad[2].vx = 915;
    quad[2].vy = 0;
    quad[2].vz = 1748;
    m = prim_identity;
    m.m[0][0] = size;
    m.m[1][1] = size;
    m.m[2][2] = size;
    geom_set_matrix(&m);
    geom_rotate(quad, quad, 4);
    rot = zero_vector;
    while (--n >= 0) {
        RotMatrixYXZ(&rot, &m);
        geom_set_matrix(&m);
        geom_rotate(quad, verts, 4);
        verts += 4;
        rot.vy += 512;
    }
}

// n see-through quads of tex, in both buffers' packets.
void ripple_polys(POLY_FT4 *p0, POLY_FT4 *p1, int n, dg_texture *tex)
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
void ripple_shade(POLY_FT4 *p0, POLY_FT4 *p1, int n, int shade)
{
    while (--n >= 0) {
        setRGB0(p0, shade, shade, shade);
        p0++;
        setRGB0(p1, shade, shade, shade);
        p1++;
    }
}

void ripple_act(ripple_work *work)
{
    short t;
    int s;

    GM_CurrentMap = work->map;
    t = --work->time;
    if (t <= 0) {
        GV_DestroyActor(&work->head);
        return;
    }
    s = (80 - t) * 32;
    work->m.m[0][0] = s;
    work->m.m[1][1] = s;
    work->m.m[2][2] = s;
    geom_set_matrix(&work->m);
    geom_read_matrix_2(&work->prim->world);
    ripple_shade((POLY_FT4 *)work->prim->packs[0], (POLY_FT4 *)work->prim->packs[1], 8, t / 2);
}

void ripple_die(ripple_work *work)
{
    dg_prim *prim;

    prim = work->prim;
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
}

int ripple_init(ripple_work *work, MATRIX *place, int size)
{
    dg_prim *prim;
    dg_texture *tex;

    work->map = GM_CurrentMap;
    ripple_ring(work->verts, 8, size);
    prim = prim_make(18, 8, 0, work->verts, 0);
    if (prim) {
        chanl_queue_prim(prim);
        prim->groups = GM_CurrentMap;
    }
    work->prim = prim;
    if (!prim) {
        return -1;
    }
    tex = text_get(name_code(ripple_tex));
    if (!tex) {
        return -1;
    }
    ripple_polys((POLY_FT4 *)prim->packs[0], (POLY_FT4 *)prim->packs[1], 8, tex);
    work->m = *place;
    work->time = 64;
    return 0;
}

// size: the ring's, in 4096ths.
void *ripple_new(MATRIX *place, int size)
{
    ripple_work *work;

    work = actor_new(5, sizeof(ripple_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)ripple_act, (actor_routine)ripple_die, ripple_file);
        if (ripple_init(work, place, size) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}

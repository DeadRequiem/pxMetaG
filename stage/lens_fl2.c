// A lens flare: 8 sprites of "refrection6" on the screen along the line from a place to a second one near it that
// moves, with a flash at the first; for the frames given.
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "prim.h"
#include "chanl.h"
#include "util.h"
#include "stngrnd.h"
#include "lens_fl2.h"

typedef struct {
    actor head;
    RECT rects[8];                      // each sprite's: half its size, then its size
    dg_prim *prims[8];
    int ks[8];                          // where along the line, in 64ths from the first place
    SVECTOR verts[8];                   // on the screen
    SVECTOR src;
    SVECTOR pos;                        // near src, moved by *vel each frame
    SVECTOR *vel;
    int time;
    int unknown_F8;
    int total;
    int map;
    int unknown_104;
} lens_fl2_work;

extern int GM_CurrentMap;
// In each stage's data:
extern unsigned char lens_fl2_texture[]; // "refrection6"
extern char lens_fl2_file[];            // "lens_fl2.c"

void lens_fl2_set_pack(POLY_FT4 *p, dg_texture *tex, int r, int g, int b)
{
    int u, w, v, h;

    setlen(p, 9);
    setcode(p, 0x2E);
    p->r0 = r;
    p->g0 = g;
    p->b0 = b;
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

// Sprite i's place on the screen, ks[i] 64ths of the way from from to to.
void lens_fl2_place(lens_fl2_work *work, int i, DVECTOR from, DVECTOR to)
{
    work->verts[i].vx = from.vx - (from.vx - to.vx) * work->ks[i] / 64;
    work->verts[i].vy = from.vy - (from.vy - to.vy) * work->ks[i] / 64;
    work->verts[i].vz = 320;
}

void lens_fl2_act(lens_fl2_work *work)
{
    DVECTOR from;
    DVECTOR to;
    long p;
    long flag;
    int i;

    GM_CurrentMap = work->map;
    SetRotMatrix(&chanl_channels[1].view);
    SetTransMatrix(&chanl_channels[1].view);
    work->pos.vx += work->vel->vx;
    work->pos.vy += work->vel->vy;
    work->pos.vz += work->vel->vz;
    RotTransPers(&work->src, (long *)&from, &p, &flag);
    RotTransPers(&work->pos, (long *)&to, &p, &flag);
    for (i = 0; i < 8; i++) {
        lens_fl2_place(work, i, from, to);
    }
    if (--work->time <= 0) {
        GV_DestroyActor(&work->head);
    }
}

void lens_fl2_free_prims(lens_fl2_work *work, int n)
{
    dg_prim *prim;
    int i;

    for (i = 0; i < n; i++) {
        prim = work->prims[i];
        if (prim) {
            chanl_dequeue_prim(prim);
            prim_free(prim);
        }
    }
}

void lens_fl2_die(lens_fl2_work *work)
{
    lens_fl2_free_prims(work, 8);
}

static __inline__ dg_prim *lens_fl2_get_prim(int flags, int n, int chanl, SVECTOR *v, void *extra)
{
    dg_prim *prim;

    prim = prim_make(flags, n, chanl, v, extra);
    if (prim) {
        chanl_queue_prim(prim);
        prim->groups = GM_CurrentMap;
    }
    return prim;
}

int lens_fl2_init(lens_fl2_work *work, SVECTOR *pos, SVECTOR *vel, int time)
{
    DVECTOR from;
    DVECTOR to;
    int sizes[8][2];
    long p;
    long flag;
    dg_prim *prim;
    dg_texture *tex;
    int size;
    int i;

    work->unknown_104 = 0;
    sizes[0][0] = 8;
    sizes[0][1] = 8;
    sizes[1][0] = 34;
    sizes[1][1] = 11;
    sizes[2][0] = 6;
    sizes[2][1] = 20;
    sizes[3][0] = 25;
    sizes[3][1] = 33;
    sizes[4][0] = 12;
    sizes[4][1] = 37;
    sizes[5][0] = 70;
    sizes[5][1] = 50;
    sizes[6][0] = 11;
    sizes[6][1] = -7;
    sizes[7][0] = 50;
    sizes[7][1] = -9;
    work->vel = vel;
    work->map = GM_CurrentMap;
    GM_CurrentMap = work->map;
    work->src = *pos;
    work->pos.vx = work->src.vx + rand_around(3) * 1000 + rand_around(512);
    work->pos.vy = work->src.vy;
    work->pos.vz = work->src.vz + rand_around(3) * 1000 + rand_around(512);
    stngrnd_flash_1(&work->src);
    SetRotMatrix(&chanl_channels[1].view);
    SetTransMatrix(&chanl_channels[1].view);
    RotTransPers(&work->src, (long *)&from, &p, &flag);
    RotTransPers(&work->pos, (long *)&to, &p, &flag);
    for (i = 0; i < 8; i++) {
        size = sizes[i][0];
        work->rects[i].x = size / 2;
        work->rects[i].y = size / 2;
        work->rects[i].w = size;
        work->rects[i].h = size;
        work->ks[i] = sizes[i][1];
        lens_fl2_place(work, i, from, to);
        prim = lens_fl2_get_prim(0x612, 1, 0, &work->verts[i], &work->rects[i]);
        work->prims[i] = prim;
        if (!prim) {
            if (i) {
                lens_fl2_free_prims(work, i - 1);
            }
            return -1;
        }
        prim->follow = 0;
        prim->ot_offset = 320;
        tex = text_get(name_code(lens_fl2_texture));
        if (!tex) {
            if (i) {
                lens_fl2_free_prims(work, i - 1);
            }
            return -1;
        }
        lens_fl2_set_pack((POLY_FT4 *)prim->packs[0], tex, 30, 30, 30);
        lens_fl2_set_pack((POLY_FT4 *)prim->packs[1], tex, 25, 25, 25);
    }
    work->time = time;
    work->total = time;
    return 0;
}

void *lens_fl2_new(SVECTOR *pos, SVECTOR *vel, int time)
{
    lens_fl2_work *work;

    work = actor_new(5, sizeof(lens_fl2_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)lens_fl2_act, (actor_routine)lens_fl2_die, lens_fl2_file);
        if (lens_fl2_init(work, pos, vel, time) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}

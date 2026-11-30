// Falling paper (s08b, s08br): eight sheets of 210 by 290 at a matrix, each turned at random, swaying down for 64
// frames and fading as they go.
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "chanl.h"
#include "prim.h"
#include "geom.h"
#include "util.h"

// 428 bytes.
typedef struct {
    actor head;
    int map;
    dg_prim *prim;
    SVECTOR vel[8];                     // each sheet's step
    SVECTOR verts[8][4];
    SVECTOR sway[8];                    // added to vel's x and z, pulled back towards their sign
    int time;
} pfall_work;

extern int GM_CurrentMap;
extern unsigned char pfall_texture[];   // "paper"
extern char pfall_file[];               // "pfall.c"

// The sheets at the current matrix: corners turned at random about a point up to 128 off, steps of 0 to 31 down and
// up to 32 across (the first y is set twice), sways up to 8.
void pfall_make(SVECTOR *vel, SVECTOR *verts, SVECTOR *sway, int n)
{
    SVECTOR corners[4];
    MATRIX m;
    SVECTOR rot;

    corners[0].vx = -105;
    corners[0].vy = 0;
    corners[0].vz = 145;
    corners[1].vx = 105;
    corners[1].vy = 0;
    corners[1].vz = 145;
    corners[2].vx = -105;
    corners[2].vy = 0;
    corners[2].vz = -145;
    corners[3].vx = 105;
    corners[3].vy = 0;
    corners[3].vz = -145;
    m.t[1] = 0;
    while (--n >= 0) {
        rot.vx = rand_around(128);
        rot.vy = rand_around(256);
        rot.vz = rand_around(128);
        m.t[0] = rand_around(128);
        m.t[2] = rand_around(128);
        RotMatrixYXZ(&rot, &m);
        geom_set_matrix(&m);
        geom_transform(corners, verts, 4);
        vel->vy = rand_around(32) + 90;
        vel->vy = rand_around(64) + 150;
        vel->vx = rand_around(32);
        vel->vz = rand_below(32) + 32;
        sway->vx = rand_around(8);
        sway->vy = rand_below(8);
        sway->vz = 0;
        verts += 4;
        vel++;
        sway++;
    }
}

// Each sheet: its sway pulled 2 back against its step's sign and added in; falling 12 slower while the step's y is
// above 0 (x and z doubled), else 1 faster, and from -24 again with new sways once it passes 0.
void pfall_step(SVECTOR *vel, SVECTOR *verts, SVECTOR *sway, int n)
{
    int dx;
    int dz;
    int dy;

    while (--n >= 0) {
        dx = vel->vx;
        dz = vel->vz;
        dy = vel->vy;
        if (dx > 0) {
            sway->vx -= 2;
        } else {
            sway->vx += 2;
        }
        if (dz > 0) {
            sway->vz -= 2;
        } else {
            sway->vz += 2;
        }
        vel->vx += sway->vx;
        vel->vz += sway->vz;
        if (dy > 0) {
            dx *= 2;
            dz *= 2;
            vel->vy -= 12;
        } else if (++vel->vy > 0) {
            vel->vy = -24;
            sway->vx = rand_around(8);
            sway->vz = rand_around(8);
        }
        verts[0].vx += dx;
        verts[0].vy += dy;
        verts[0].vz += dz;
        verts[1].vx += dx;
        verts[1].vy += dy;
        verts[1].vz += dz;
        verts[2].vx += dx;
        verts[2].vy += dy;
        verts[2].vz += dz;
        verts[3].vx += dx;
        verts[3].vy += dy;
        verts[3].vz += dz;
        verts += 4;
        vel++;
        sway++;
    }
}

void pfall_set_packs(POLY_FT4 *p0, POLY_FT4 *p1, int n, dg_texture *tex)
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
        setPolyFT4(p1);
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

void pfall_shade(POLY_FT4 *p0, POLY_FT4 *p1, int n, int shade)
{
    while (--n >= 0) {
        setRGB0(p0, shade, shade, shade);
        p0++;
        setRGB0(p1, shade, shade, shade);
        p1++;
    }
}

void pfall_act(pfall_work *work)
{
    short time;
    short shade;

    time = --work->time;
    GM_CurrentMap = work->map;
    if (time <= 0) {
        GV_DestroyActor(&work->head);
        return;
    }
    pfall_step(work->vel, work->verts[0], work->sway, 8);
    shade = time * 4 + 50;
    if (shade > 128) {
        shade = 128;
    }
    pfall_shade((POLY_FT4 *)work->prim->packs[0], (POLY_FT4 *)work->prim->packs[1], 8, shade);
}

void pfall_die(pfall_work *work)
{
    dg_prim *prim;

    prim = work->prim;
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
}

int pfall_init(pfall_work *work, MATRIX *m)
{
    dg_prim *prim;
    dg_texture *tex;

    work->map = GM_CurrentMap;
    pfall_make(work->vel, work->verts[0], work->sway, 8);
    prim = prim_make(18, 8, 0, work->verts[0], 0);
    if (prim) {
        chanl_queue_prim(prim);
        prim->groups = GM_CurrentMap;
    }
    work->prim = prim;
    if (!prim) {
        return -1;
    }
    geom_set_matrix(m);
    geom_read_matrix_2(&prim->world);
    tex = text_get(name_code(pfall_texture));
    if (!tex) {
        return -1;
    }
    pfall_set_packs((POLY_FT4 *)prim->packs[0], (POLY_FT4 *)prim->packs[1], 8, tex);
    work->time = 64;
    return 0;
}

// Paper falling from m's place.
void *pfall_new(MATRIX *m)
{
    pfall_work *work;

    work = actor_new(5, sizeof(pfall_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)pfall_act, (actor_routine)pfall_die, pfall_file);
        if (pfall_init(work, m) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}

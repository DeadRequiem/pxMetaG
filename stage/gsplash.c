// Glass splash: a shattered pane's pieces (up to 64, from the "glass" texture), each moving after its own delay,
// falling and bouncing off a floor for 32 frames as they darken; made by glass.c.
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
    SVECTOR vel[64];                    // each piece's step
    SVECTOR verts[64][4];
    short delay[64];                    // frames before each piece moves
    SVECTOR spread;                     // the pane's half width and height less 64 (vx, vy)
    int n;
    int time;
    int floor;                          // the floor's height in the matrix's frame
} gsplash_work;

extern int GM_CurrentMap;
// In each stage's data:
extern unsigned char gsplash_texture[]; // "glass"
extern char gsplash_file[];             // "gsplash.c"

// The pieces at random on the pane, each a rough quad about its point, stepping sideways from the middle and out of
// the pane, faster and sooner the nearer the middle row (3 frames sooner where y > 0, 3 later elsewhere).
void gsplash_make(SVECTOR *vel, SVECTOR *verts, gsplash_work *work, int n)
{
    short *delay;
    short k;
    int x;
    int y;
    int a;
    int b;

    delay = work->delay;
    k = work->spread.vy / 8;
    while (--n >= 0) {
        x = (rand() * (work->spread.vx << 1) >> 15) - work->spread.vx;
        y = (rand() * (work->spread.vy << 1) >> 15) - work->spread.vy;
        verts[0].vz = verts[1].vz = verts[2].vz = verts[3].vz = 0;
        a = rand_below(128);
        b = rand_below(128);
        verts[0].vx = x + a;
        verts[0].vy = y + b;
        a = rand_below(64);
        b = rand_below(64);
        verts[3].vx = x - a;
        verts[3].vy = y - b;
        a = rand_below(128);
        b = rand_below(128);
        verts[1].vx = x + a;
        verts[1].vy = y - b;
        a = rand_below(128);
        b = rand_below(128);
        verts[2].vx = x - a;
        verts[2].vy = y + b;
        vel->vx = x / 64;
        if (y > 0) {
            vel->vz = 32 - (y >> 5);
        } else {
            vel->vz = y / 32 + 32;
        }
        vel->vy = 0;
        if (y > 0) {
            *delay = y / k - 3;
        } else {
            *delay = -y / k + 3;
        }
        verts += 4;
        vel++;
        delay++;
    }
}

// Each piece past its delay: falling 12 faster a frame; below the floor its fall turned back at a quarter, its
// other steps a quarter slower and two corners' depths shaken by up to 64.
void gsplash_step(SVECTOR *vel, SVECTOR *verts, short *delay, int n, int floor)
{
    int r;
    int dx;
    int dy;
    int dz;

    while (--n >= 0) {
        if (--*delay > 0) {
            delay++;
            verts += 4;
            vel++;
            continue;
        }
        vel->vy -= 12;
        if (verts[0].vy < floor) {
            vel->vx -= vel->vx / 4;
            vel->vz -= vel->vz / 4;
            vel->vy = -vel->vy / 4;
            dz = verts[0].vz;
            r = rand_around(64);
            verts[1].vz = dz + r;
            verts[2].vz = dz - r;
        }
        delay++;
        dx = vel->vx;
        dy = vel->vy;
        dz = vel->vz;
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
    }
}

// n packets of both buffers: see-through, the texture's last quarter across and all of it down.
void gsplash_set_packs(POLY_FT4 *p0, POLY_FT4 *p1, int n, dg_texture *tex)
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
        w0 = tex->w + 1;
        p0->u0 = p0->u2 = u0 + w0 * 3 / 4;
        p0->u1 = p0->u3 = u0 + w0 - 1;
        v0 = tex->v;
        h0 = tex->h + 1;
        p0->v0 = p0->v1 = v0;
        p0->v2 = p0->v3 = v0 + h0 - 1;
        p0->tpage = tex->tpage;
        p0->clut = tex->clut;
        u1 = tex->u;
        w1 = tex->w + 1;
        p1->u0 = p1->u2 = u1 + w1 * 3 / 4;
        p1->u1 = p1->u3 = u1 + w1 - 1;
        v1 = tex->v;
        h1 = tex->h + 1;
        p1->v0 = p1->v1 = v1;
        p1->v2 = p1->v3 = v1 + h1 - 1;
        p1->tpage = tex->tpage;
        p1->clut = tex->clut;
        p0++;
        p1++;
    }
}
// n packets of both buffers one grey.
void gsplash_shade(POLY_FT4 *p0, POLY_FT4 *p1, int n, int shade)
{
    while (--n >= 0) {
        setRGB0(p0, shade, shade, shade);
        p0++;
        setRGB0(p1, shade, shade, shade);
        p1++;
    }
}

void gsplash_act(gsplash_work *work)
{
    short time;
    short shade;
    dg_prim *prim;

    time = --work->time;
    GM_CurrentMap = work->map;
    if (time <= 0) {
        GV_DestroyActor(&work->head);
        return;
    }
    gsplash_step(work->vel, work->verts[0], work->delay, work->n, work->floor);
    shade = time * 3 + 100;
    prim = work->prim;
    if (shade >= 256) {
        gsplash_shade((POLY_FT4 *)prim->packs[0], (POLY_FT4 *)prim->packs[1], work->n, 255);
    } else {
        gsplash_shade((POLY_FT4 *)prim->packs[0], (POLY_FT4 *)prim->packs[1], work->n, shade);
    }
}

void gsplash_die(gsplash_work *work)
{
    dg_prim *prim;

    prim = work->prim;
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
}

static __inline__ dg_prim *gsplash_get_prim(int flags, int n, int chanl, SVECTOR *v, void *extra)
{
    dg_prim *prim;

    prim = prim_make(flags, n, chanl, v, extra);
    if (prim) {
        chanl_queue_prim(prim);
        prim->groups = GM_CurrentMap;
    }
    return prim;
}

int gsplash_init(gsplash_work *work, MATRIX *m)
{
    dg_prim *prim;
    dg_texture *tex;

    work->map = GM_CurrentMap;
    gsplash_make(work->vel, work->verts[0], work, work->n);
    work->prim = prim = gsplash_get_prim(18, work->n, 0, work->verts[0], 0);
    if (!prim) {
        return -1;
    }
    geom_set_matrix(m);
    geom_read_matrix_2(&prim->world);
    tex = text_get(name_code(gsplash_texture));
    if (!tex) {
        return -1;
    }
    gsplash_set_packs((POLY_FT4 *)prim->packs[0], (POLY_FT4 *)prim->packs[1], work->n, tex);
    return 0;
}

void *gsplash_new(MATRIX *m, SVECTOR *size, short floor, short n)
{
    gsplash_work *work;

    work = actor_new(5, sizeof(gsplash_work));
    if (work) {
        work->n = n;
        if (work->n > 64) {
            work->n = 64;
        }
        work->spread.vx = size->vx - 64;
        work->spread.vy = size->vy - 64;
        actor_set_routines(&work->head, (actor_routine)gsplash_act, (actor_routine)gsplash_die, gsplash_file);
        if (gsplash_init(work, m) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        work->time = 32;
        work->floor = floor;
    }
    return work;
}

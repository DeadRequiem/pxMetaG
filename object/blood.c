// Blood (0x800746FC-0x80075054): drops thrown out from a matrix's place, falling and darkening over 16 frames, and
// a splash sprite (anime.c's kind). The drops' size record and the splash's preset are kept by the build's data files.

#include "sdk.h"
#include "actor.h"
#include "anime.h"
#include "chanl.h"
#include "control.h"
#include "dg.h"
#include "geom.h"
#include "prim.h"
#include "util.h"
#include "blood.h"

typedef struct {
    actor head;
    int map;
    dg_prim *prim;
    SVECTOR moves[16];
    SVECTOR verts[16][4];               // each drop's four points
    int frames;                         // left
    int n;                              // drops
} blood_work;

extern short blood_prim_size[4];
extern anime_def blood_def;

void blood_spray(SVECTOR *pos, SVECTOR *step);

// For each drop a move and four points: a random direction across, up at 32 to 159 and across slower by as
// much, turned by the matrix (the points about its place: the move's start, either side of it by up to 64,
// and eight moves on). Modes 0 and 1 send the last five down at a quarter of the speed, mode 2 the last
// half down, others only the last; the first drop moves a quarter as fast.
void blood_make_drops(MATRIX *m, SVECTOR *moves, SVECTOR *verts, int n, int mode)
{
    SVECTOR v[4];
    int big;
    int count;
    int a, x, z, r, div, dx, dy, dz;

    geom_set_matrix(m);
    count = n;
    switch (mode) {
    case 0:
        big = 4;
        div = 4;
        break;
    case 1:
        big = 4;
        div = 4;
        break;
    case 2:
        big = n >> 1;
        div = 1;
        break;
    default:
        big = 0;
        div = 1;
        break;
    }
    while (--n >= 0) {
        a = rand_below(4096);
        x = rcos(a) >> 2;
        z = rsin(a) >> 2;
        r = rand_below(128) + 32;
        x /= r;
        z /= r;
        if (n <= big) {
            r = -r / div;
            x /= div;
            z /= div;
        }
        v[0].vx = x;
        v[0].vy = r;
        v[0].vz = z;
        v[3].vx = x * 8;
        v[3].vy = r * 8;
        v[3].vz = z * 8;
        dx = rand_around(64);
        dy = rand_around(64);
        dz = rand_around(64);
        v[1].vx = x + dx;
        v[1].vy = r + dy;
        v[1].vz = z + dz;
        v[2].vx = x - dx;
        v[2].vy = r - dy;
        v[2].vz = z - dz;
        geom_rotate(&v[0], moves, 1);
        geom_transform(&v[0], verts, 4);
        if (n >= count - 1) {
            moves->vx /= 4;
            moves->vy /= 4;
            moves->vz /= 4;
        }
        moves++;
        verts += 4;
    }
}

// Each drop's points by its move; then the move falls by 11.
void blood_step(SVECTOR *moves, SVECTOR *verts, int n)
{
    int x, y, z;

    while (--n >= 0) {
        x = moves->vx;
        y = moves->vy;
        z = moves->vz;
        verts[0].vx += x;
        verts[0].vy += y;
        verts[0].vz += z;
        verts[3].vx += x;
        verts[3].vy += y;
        verts[3].vz += z;
        verts[1].vx += x;
        verts[1].vy += y;
        verts[1].vz += z;
        verts[2].vx += x;
        verts[2].vy += y;
        verts[2].vz += z;
        verts += 4;
        moves->vx = x;
        moves->vy = y - 11;
        moves->vz = z;
        moves++;
    }
}

// Half see-through, blending 3. The original tests mode 2 for the blending with the same result either way
// (its code keeps the constant 2 it never uses).
void blood_init_polys(POLY_FT4 *p, int n, dg_texture *tex, int mode)
{
    int u, v, w, h;

    while (--n >= 0) {
        setlen(p, 9);
        setcode(p, 0x2E);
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
        if (mode == 2) {
            p->tpage |= 0x60;
        } else {
            p->tpage |= 0x60;
        }
        p++;
    }
}

void blood_set_shade(POLY_FT4 *p, int n, int c)
{
    while (--n >= 0) {
        p->r0 = c;
        p->g0 = c;
        p->b0 = c;
        p++;
    }
}

// 16 frames, darker each.
void blood_act(blood_work *work)
{
    dg_prim *prim;
    int n;
    int shade;

    n = work->frames - 1;
    GM_CurrentMap = work->map;
    work->frames = n;
    if (n <= 0) {
        GV_DestroyActor(&work->head);
        return;
    }
    blood_step(work->moves, work->verts[0], work->n);
    shade = n << 4;
    prim = work->prim;
    blood_set_shade((POLY_FT4 *)prim->packs[0], work->n, shade);
    blood_set_shade((POLY_FT4 *)prim->packs[1], work->n, shade);
}

void blood_die(blood_work *work)
{
    dg_prim *prim;

    prim = work->prim;
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
}

// prim_make, the primitive queued in its channel and shown in the current maps.
static __inline__ dg_prim *blood_get_prim(int flags, int n, int chanl, SVECTOR *v, void *extra)
{
    dg_prim *prim;

    prim = prim_make(flags, n, chanl, v, extra);
    if (prim) {
        chanl_queue_prim(prim);
        prim->groups = GM_CurrentMap;
    }
    return prim;
}

// 16 drops, or mode - 10 from mode 11 on: a primitive of kind 18 on their points in the current maps, texture
// 'blood_1'.
int blood_init(blood_work *work, MATRIX *m, int mode)
{
    dg_prim *prim;
    dg_texture *tex;

    work->map = GM_CurrentMap;
    if (mode < 11) {
        work->n = 16;
    } else {
        work->n = mode - 10;
    }
    blood_make_drops(m, work->moves, work->verts[0], work->n, mode);
    prim = blood_get_prim(18, work->n, 0, work->verts[0], blood_prim_size);
    work->prim = prim;
    if (!prim) {
        return -1;
    }
    tex = text_get(name_code("blood_1"));
    if (!tex) {
        return -1;
    }
    blood_init_polys((POLY_FT4 *)prim->packs[0], work->n, tex, mode);
    blood_init_polys((POLY_FT4 *)prim->packs[1], work->n, tex, mode);
    work->frames = 16;
    return 0;
}

// Level 5. Below mode 11 first a splash thrown up from the matrix's place; then mode actors of drops (none
// for mode 0).
void *blood_new(MATRIX *m, int mode)
{
    SVECTOR v;
    SVECTOR step;
    SVECTOR pos;
    blood_work *work;
    int a, i;
    short r;

    work = 0;
    if (mode < 11) {
        geom_set_matrix(m);
        a = rand_below(4096);
        v.vx = rcos(a) / 4;
        v.vz = rsin(a) / 4;
        r = rand_below(128) + 32;
        v.vx = v.vx / r;
        v.vz = v.vz / r;
        v.vy = r;
        geom_rotate(&v, &step, 1);
        geom_transform(&v, &pos, 1);
        step.vx /= 4;
        step.vy /= 4;
        step.vz /= 4;
        blood_spray(&pos, &step);
    }
    for (i = 0; i < mode; i++) {
        work = actor_new(5, sizeof(blood_work));
        if (work) {
            actor_set_routines(&work->head, (actor_routine)blood_act, (actor_routine)blood_die, "blood.c");
            if (blood_init(work, m, mode) < 0) {
                GV_DestroyActor(&work->head);
                return 0;
            }
        }
    }
    return work;
}

// One sprite of blood_def at pos, moving by step.
void blood_spray(SVECTOR *pos, SVECTOR *step)
{
    anime_part part;
    anime_def *def;

    part.pos.vx = pos->vx;
    part.pos.vy = pos->vy;
    part.pos.vz = pos->vz;
    part.step.vx = step->vx;
    part.step.vy = step->vy;
    part.step.vz = step->vz;
    part.script = 0;
    part.frame = 0;
    def = &blood_def;
    def->parts = &part;
    part.script = 0;
    anime_new(0, 0, def);
}

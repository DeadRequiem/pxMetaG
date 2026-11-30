// Sparks (0x800764C4-0x80076DC8): eight lines thrown out from a matrix's place in random directions, slowing and
// darkening over 12 frames, with a light at the place for the first three. The directions come from a table of 64
// random numbers, one renewed each time.

#include "sdk.h"
#include "actor.h"
#include "chanl.h"
#include "control.h"
#include "dg.h"
#include "geom.h"
#include "gte.h"
#include "gvd.h"
#include "light.h"
#include "prim.h"
#include "util.h"
#include "spark.h"

typedef struct {
    actor head;
    int map;
    dg_prim *prim;
    SVECTOR moves[8];
    SVECTOR verts[8][4];                // each spark's tip, two sides and tail
    SVECTOR light_pos;
    int time;                           // frames left
} spark_work;

int spark_rand_at = -1;                 // the table's last renewed entry; -1 before it is filled
int spark_rand_read = 0;                // the last entry read

extern unsigned short spark_rands[64];
extern SVECTOR zero_vector;

// One entry of the table renewed (rand), or all 64 the first time.
void spark_rand_step(void)
{
    short *p;
    int i;

    if (spark_rand_at != -1) {
        i = rand();
        spark_rand_at = (spark_rand_at + 1) & 63;
        spark_rands[spark_rand_at] = i;
    } else {
        spark_rand_at = 0;
        spark_rand_read = 0;
        p = spark_rands;
        for (i = 64; i > 0; i--) {
            *p++ = rand();
        }
    }
}

// The table's next entry.
static __inline__ unsigned short spark_rand(void)
{
    spark_rand_read = (spark_rand_read + 1) & 63;
    return spark_rands[spark_rand_read];
}

// For each spark a move upward, tilted by 0 to 511 and turned by 0 to 4095 at random, 16384 / (tilt + 64)
// long (half for mode 0), and its points: the tip at the move, the tail at four times it, the sides at
// three times it, up to 64 either way. The GTE's matrix is kept.
void spark_make(SVECTOR *moves, SVECTOR *verts, int n, int mode)
{
    MATRIX m;
    MATRIX saved;
    SVECTOR rot;
    SVECTOR v;
    SVECTOR d;
    int len, k, a, b, c, x, y, z;

    gte_ReadRotMatrix(&saved);
    v = zero_vector;
    rot.vz = 0;
    len = -16384;
    if (!mode) {
        len = -8192;
    }
    while (--n >= 0) {
        rot.vy = spark_rand() & 0xFFF;
        k = spark_rand() & 0x1FF;
        rot.vx = k;
        RotMatrixYXZ_gte(&rot, &m);
        v.vy = len / (k + 64);
        ApplyMatrixSV(&m, &v, &d);
        *moves++ = d;
        x = d.vx;
        y = d.vy;
        z = d.vz;
        verts[0].vx = x;
        verts[0].vy = y;
        verts[0].vz = z;
        verts[3].vx = x * 4;
        verts[3].vy = y * 4;
        verts[3].vz = z * 4;
        x = x * 4 - x;
        y = y * 4 - y;
        z = z * 4 - z;
        a = (spark_rand() & 0x7F) - 64;
        b = (spark_rand() & 0x7F) - 64;
        c = (spark_rand() & 0x7F) - 64;
        verts[1].vx = x + a;
        verts[1].vy = y + b;
        verts[1].vz = z + c;
        verts[2].vx = x - a;
        verts[2].vy = y - b;
        verts[2].vz = z - c;
        verts += 4;
    }
    gte_SetRotMatrix(&saved);
    gte_SetTransMatrix(&saved);
}

// Each spark's points by its move; then the move slowed by an eighth.
void spark_move(SVECTOR *moves, SVECTOR *verts, int n)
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
        moves->vx = x - x / 8;
        moves->vy = y - y / 8;
        moves->vz = z - z / 8;
        verts += 4;
        moves++;
    }
}

// One packet made in the scratchpad (textured four-cornered, half see-through), then copied to each.
void spark_init_polys(POLY_FT4 *p, int n, dg_texture *tex)
{
    POLY_FT4 *s;
    int u, v, w, h;

    s = (POLY_FT4 *)0x1F800000;
    setlen(s, 9);
    setcode(s, 0x2E);
    u = tex->u;
    w = tex->w;
    v = tex->v;
    h = tex->h;
    s->u0 = u;
    s->v0 = v;
    s->u1 = u + w;
    s->v1 = v;
    s->u2 = u;
    s->v2 = v + h;
    s->u3 = u + w;
    s->v3 = v + h;
    s->tpage = tex->tpage;
    s->clut = tex->clut;
    while (--n >= 0) {
        ((long *)p)[0] = ((long *)s)[0];
        ((long *)p)[1] = ((long *)s)[1];
        ((long *)p)[3] = ((long *)s)[3];
        ((long *)p)[5] = ((long *)s)[5];
        ((long *)p)[7] = ((long *)s)[7];
        ((long *)p)[9] = ((long *)s)[9];
        p++;
    }
}

// The packets' colour one grey, their code byte kept.
void spark_shade(POLY_FT4 *p, int n, int c)
{
    int rgb;

    rgb = c | c << 8 | c << 16;
    while (--n >= 0) {
        *(long *)&p->r0 = (*(long *)&p->r0 & 0xFF000000) | rgb;
        p++;
    }
}

// 12 frames, darker each (frames left * 16); a light at the place in the first three (radius 1,536, 1,024,
// 512; range 1,000).
void spark_act(spark_work *work)
{
    int t, n, r;

    t = work->time;
    n = t - 1;
    GM_CurrentMap = work->map;
    work->time = n;
    if (n <= 0) {
        GV_DestroyActor(&work->head);
        return;
    }
    spark_move(work->moves, work->verts[0], 8);
    spark_shade((POLY_FT4 *)work->prim->packs[gv_buffer], 8, n << 4);
    r = (t - 9) << 9;
    if (r > 0) {
        light_add(&work->light_pos, r, 1000);
    }
}

void spark_die(spark_work *work)
{
    dg_prim *prim;

    prim = work->prim;
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
}

// prim_make, the primitive queued in its channel and shown in the current maps.
static __inline__ dg_prim *spark_get_prim(int flags, int n, int chanl, SVECTOR *v, void *extra)
{
    dg_prim *prim;

    prim = prim_make(flags, n, chanl, v, extra);
    if (prim) {
        chanl_queue_prim(prim);
        prim->groups = GM_CurrentMap;
    }
    return prim;
}

// Eight sparks, a primitive of kind 18 on their points in the current maps at m, texture 'spark_fl', black at
// first.
int spark_init(spark_work *work, MATRIX *m, int mode)
{
    dg_prim *prim;
    dg_texture *tex;

    work->map = GM_CurrentMap;
    spark_rand_step();
    spark_make(work->moves, work->verts[0], 8, mode);
    prim = spark_get_prim(18, 8, 0, work->verts[0], 0);
    work->prim = prim;
    if (!prim) {
        return -1;
    }
    geom_set_matrix(m);
    geom_read_matrix_2(&prim->world);
    work->light_pos.vx = m->t[0];
    work->light_pos.vy = m->t[1];
    work->light_pos.vz = m->t[2];
    tex = text_get(name_code("spark_fl"));
    if (!tex) {
        return -1;
    }
    spark_init_polys((POLY_FT4 *)prim->packs[0], 8, tex);
    spark_init_polys((POLY_FT4 *)prim->packs[1], 8, tex);
    spark_shade((POLY_FT4 *)prim->packs[0], 8, 0);
    spark_shade((POLY_FT4 *)prim->packs[1], 8, 0);
    work->time = 12;
    return 0;
}

// Level 5. n + 1 actors of sparks at m (long ones unless n is 0), each set up with the stack in the scratchpad.
void *spark_new(MATRIX *m, int n)
{
    spark_work *work;
    int i;

    work = 0;
    for (i = 0; i <= n; i++) {
        work = actor_new(5, sizeof(spark_work));
        if (work) {
            actor_set_routines(&work->head, (actor_routine)spark_act, (actor_routine)spark_die, "spark.c");
            scratch_stack_to(0x1F8003FC);
            if (spark_init(work, m, n) < 0) {
                scratch_stack_back();
                GV_DestroyActor(&work->head);
                return 0;
            }
            scratch_stack_back();
        }
    }
    return work;
}

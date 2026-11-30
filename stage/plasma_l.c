// A plasma beam (s08b, s08br) from one point to another until a given frame: 17 points along it, each turned about
// the beam, along it and off it by amounts that wander each frame, drawn as a strip of 16 quads ("plasma").
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "chanl.h"
#include "prim.h"
#include "geom.h"
#include "util.h"

// 964 bytes.
typedef struct {
    actor head;
    int map;
    char unknown_24[0x28 - 0x24];
    dg_prim *prim;
    int len;                            // from 'from' to 'to'
    SVECTOR points[17];
    SVECTOR verts[17][4];               // the 17th quad is not set
    SVECTOR from;
    SVECTOR to;
    SVECTOR rot;                        // from 'from' towards 'to'
    int turn[17];                       // each point's, about the beam
    int along[17];                      // 0 to 4096 of len
    int off[17];                        // from the beam
    int time;
    int end;                            // the frame it ends after
} plasma_l_work;

extern int GM_CurrentMap;
extern SVECTOR zero_vector;
extern unsigned char plasma_l_texture[]; // "plasma"
extern char plasma_l_file[];            // "plasma_l.c"

// The distance from 'from' to 'to' (in steps of 16), and the turn towards it.
int plasma_l_aim(SVECTOR *from, SVECTOR *to, SVECTOR *rot)
{
    int dx;
    int dy;
    int dz;
    int len;
    int y;

    dx = (from->vx - to->vx) / 16;
    dy = (from->vy - to->vy) / 16;
    dz = (from->vz - to->vz) / 16;
    len = SquareRoot0(dx * dx + dy * dy + dz * dz) * 16;
    y = to->vy - from->vy;
    rot->vy = ratan2(to->vx - from->vx, to->vz - from->vz) & 0xFFF;
    rot->vx = ratan2(len, y) & 0xFFF;
    rot->vz = 0;
    return len;
}

void plasma_l_set_packs(plasma_l_work *work, POLY_FT4 *p, int n, dg_texture *tex)
{
    int u;
    int v;
    int w;
    int h;

    while (--n >= 0) {
        setPolyFT4(p);
        setSemiTrans(p, 1);
        setRGB0(p, 255, 255, 255);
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
        p->tpage |= 0x20;
        p++;
    }
}

// The ends and the key points (0, 4, 8, 12, 16): turns at random, each within 512 of the one before; places along
// in three quarters, sorted (by assignment, so values can be lost); distances off up to a quarter of len (half at 8).
void plasma_l_place(plasma_l_work *work, SVECTOR *from, SVECTOR *to)
{
    int r;

    work->from = *from;
    work->to = *to;
    work->len = plasma_l_aim(&work->from, &work->to, &work->rot);
    r = work->len / 4;
    work->turn[0] = rand_below(4096);
    work->turn[4] = rand_below(512);
    work->along[4] = rand_below(1024);
    work->off[4] = r * rand_below(4096) / 4096;
    work->turn[8] = work->turn[4] + rand_around(512);
    work->along[8] = rand_below(1024) + 1024;
    work->off[8] = r * (rand_below(4096) << 1) / 4096;
    work->turn[12] = work->turn[8] + rand_around(512);
    work->along[12] = rand_below(1024) + 2048;
    work->off[12] = r * rand_below(4096) / 4096;
    work->turn[16] = work->turn[12] + rand_around(512);
    if (work->along[8] < work->along[4]) {
        work->along[4] = work->along[8];
    }
    if (work->along[12] < work->along[4]) {
        work->along[4] = work->along[12];
    }
    if (work->along[12] < work->along[8]) {
        work->along[8] = work->along[12];
    }
    work->points[0] = work->from;
    work->points[16] = work->to;
    work->along[0] = 0;
    work->along[16] = 4096;
    work->off[0] = 0;
    work->off[16] = 0;
}

// The key points wander: turns by up to 64 (within 512 of the one before, else placed again), places by 32, kept in
// order, distances by 32 (64 and 16 more at 8) within 0 and a quarter of len (half at 12).
void plasma_l_wander(plasma_l_work *work)
{
    int r;
    int t;

    r = work->len / 4;
    work->turn[0] += rand_around(128);
    work->turn[4] += rand_around(64);
    work->along[4] += rand_around(32);
    work->off[4] += rand_around(32);
    if (work->off[4] < 0) {
        work->off[4] = 0;
    }
    if (work->off[4] > r) {
        work->off[4] = r;
    }
    work->turn[8] += rand_around(64);
    if (work->turn[8] > work->turn[4] + 512) {
        work->turn[8] = work->turn[4] + rand_around(512);
    }
    if (work->turn[8] < work->turn[4] - 512) {
        work->turn[8] = work->turn[4] + rand_around(512);
    }
    work->along[8] += rand_around(32);
    work->off[8] += rand_around(64) + 16;
    if (work->off[8] < 0) {
        work->off[8] = 0;
    }
    if (work->off[8] > r) {
        work->off[8] = r;
    }
    work->turn[12] += rand_around(64);
    if (work->turn[12] > work->turn[8] + 512) {
        work->turn[12] = work->turn[8] + rand_around(512);
    }
    if (work->turn[12] < work->turn[8] - 512) {
        work->turn[12] = work->turn[8] + rand_around(512);
    }
    work->along[12] += rand_around(32);
    work->off[12] += rand_around(32);
    if (work->off[12] < 0) {
        work->off[12] = 0;
    }
    if (work->off[12] > r * 2) {
        work->off[12] = r * 2;
    }
    if (work->along[8] < work->along[4]) {
        t = work->along[4];
        work->along[4] = work->along[8];
        work->along[8] = t;
    }
    if (work->along[12] < work->along[4]) {
        t = work->along[4];
        work->along[4] = work->along[12];
        work->along[12] = t;
    }
    if (work->along[12] < work->along[8]) {
        t = work->along[8];
        work->along[8] = work->along[12];
        work->along[12] = t;
    }
}

// Point i between i - d and i + d: three quarters along, half the turn and distance.
void plasma_l_between(plasma_l_work *work, int i, int d)
{
    int lo;
    int hi;

    lo = i - d;
    hi = i + d;
    work->along[i] = work->along[lo] + (work->along[hi] - work->along[lo]) * 3 / 4;
    work->off[i] = work->off[lo] + (work->off[hi] - work->off[lo]) / 2;
    work->turn[i] = work->turn[lo] + (work->turn[hi] - work->turn[lo]) / 2;
}

// Not built: kept as assembly until it matches (open-items.md).
void plasma_l_act(plasma_l_work *work)
{
    SVECTOR v;
    SVECTOR rot;
    SVECTOR a;
    SVECTOR b;
    SVECTOR *p;
    SVECTOR *src;
    SVECTOR *verts;
    int *turn;
    int *along;
    int *off;
    int i;

    GM_CurrentMap = work->map;
    if (work->time > work->end) {
        GV_DestroyActor(&work->head);
    }
    plasma_l_wander(work);
    plasma_l_between(work, 2, 2);
    plasma_l_between(work, 6, 2);
    plasma_l_between(work, 10, 2);
    plasma_l_between(work, 14, 2);
    for (i = 0; i < 8; i++) {
        plasma_l_between(work, i * 2 + 1, 1);
    }
    along = work->along;
    off = work->off;
    turn = work->turn;
    p = work->points;
    rot.vx = 0;
    rot.vz = 0;
    v.vx = 0;
    for (i = 0; i < 17; i++) {
        v.vy = *along * work->len / 4096;
        v.vz = *off++;
        rot.vy = *turn++;
        along++;
        geom_place(&zero_vector, &rot);
        geom_transform(&v, p, 1);
        p++;
    }
    geom_place(&work->from, &work->rot);
    geom_transform(work->points, work->points, 17);
    v.vx = rand_around(16) + 16;
    v.vy = rand_around(16) + 16;
    v.vz = 16;
    src = &work->points[1];
    verts = work->verts[0];
    a = work->points[0];
    vec_add(work->points, &v, &b);
    for (i = 0; i < 16; i++) {
        *verts++ = a;
        a = *verts = *src;
        verts++;
        *verts++ = b;
        vec_add(src, &v, verts);
        b = *verts++;
        src++;
    }
    work->time++;
}

void plasma_l_die(plasma_l_work *work)
{
    dg_prim *prim;

    prim = work->prim;
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
}

int plasma_l_init_prim(plasma_l_work *work)
{
    dg_texture *tex;
    dg_prim *prim;

    tex = text_get(name_code(plasma_l_texture));
    if (!tex) {
        return -1;
    }
    prim = prim_make(18, 17, 0, work->verts[0], 0);
    if (prim) {
        chanl_queue_prim(prim);
        prim->groups = GM_CurrentMap;
    }
    work->prim = prim;
    if (!prim) {
        return -1;
    }
    prim->ot_offset = 200;
    plasma_l_set_packs(work, (POLY_FT4 *)prim->packs[0], 17, tex);
    plasma_l_set_packs(work, (POLY_FT4 *)prim->packs[1], 17, tex);
    return 0;
}

int plasma_l_init(plasma_l_work *work, SVECTOR *from, SVECTOR *to, int end)
{
    work->end = end;
    work->map = GM_CurrentMap;
    if (plasma_l_init_prim(work) < 0) {
        return -1;
    }
    plasma_l_place(work, from, to);
    work->time = 0;
    return 0;
}

// A beam from 'from' to 'to', for end frames.
void *plasma_l_new(SVECTOR *from, SVECTOR *to, int end)
{
    plasma_l_work *work;

    work = actor_new(4, sizeof(plasma_l_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)plasma_l_act, (actor_routine)plasma_l_die, plasma_l_file);
        if (plasma_l_init(work, from, to, end) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}

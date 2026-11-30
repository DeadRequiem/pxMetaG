// REX's laser in the demos (s17a and s17ar): glows gather at a part's mouth while sparks rise, then the laser fires
// (mgrexlzr.c's) and a burst of foam flies off. Chara 65 (demo event 61), made with the part, a size and a time.
#include "sdk.h"
#include "actor.h"
#include "gvd.h"
#include "dg.h"
#include "prim.h"
#include "chanl.h"
#include "control.h"
#include "geom.h"
#include "camera.h"
#include "text.h"
#include "util.h"
#include "lzrglow.h"

typedef struct {
    unsigned char life;                 // frames left, 0 free
    unsigned char glow[32];             // lzrglow_spark's script
} ninjalzr_spark;

typedef struct {
    actor head;
    int map;
    dg_prim *prims[7];
    SVECTOR verts[28];                  // four corners for each glow
    SVECTOR glows[7];                   // each glow's place, falling in towards the mouth
    int glow_time[7];
    int total;                          // the time given, plus 30
    int size;
    int time;                           // frames left; at 30 the laser fires, at 10 the foam
    int laser_time;
    MATRIX *mouth;
    MATRIX m;                           // the mouth's turned and moved 350 on, its place shaken each frame
    ninjalzr_spark sparks[100];
    actor *laser;
} ninjalzr_work;

typedef struct {
    actor head;
    int map;
    dg_prim *prim;
    SVECTOR verts[32];                  // four corners for each
    SVECTOR steps[8];
    short colour[3];                    // at full; fades over the frames left
    int time;
} ninjalzr_foam_work;

extern SVECTOR zero_vector;
// In each stage's data:
extern unsigned char ninjalzr_glow_tex[];      // "blue_bonbori"
extern unsigned char ninjalzr_foam_tex[];      // "awa_3"
extern char ninjalzr_file[];            // "ninjalzr.c"
extern RECT ninjalzr_foam_rect;         // 50, 50, 100, 100
void ninjalzr_foam_die(ninjalzr_foam_work *work);      // this file's own, at its end

void *mgrexlzr_new(MATRIX *follow);

void ninjalzr_act(ninjalzr_work *work);
void ninjalzr_die(ninjalzr_work *work);
void ninjalzr_spark_new(ninjalzr_work *work, MATRIX *m, int size, unsigned char r, unsigned char g, unsigned char b,
                        unsigned char life, unsigned char f6, unsigned char f7, unsigned char f8);
void *ninjalzr_foam_new(MATRIX *m);
void ninjalzr_foam_act(ninjalzr_foam_work *work);

static __inline__ dg_prim *ninjalzr_get_prim(int flags, int n, int chanl, SVECTOR *v, void *extra)
{
    dg_prim *prim;

    prim = prim_make(flags, n, chanl, v, extra);
    if (prim) {
        chanl_queue_prim(prim);
        prim->groups = GM_CurrentMap;
    }
    return prim;
}

static __inline__ void ninjalzr_uv(POLY_FT4 *p, dg_texture *tex)
{
    int u;
    int v;
    int w;
    int h;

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

// Seven glows, black until the act lights them.
// Not built: kept as assembly until it matches (open-items.md).
void *ninjalzr_new(MATRIX *mouth, int size, int time)
{
    ninjalzr_work *work;
    dg_texture *tex;
    int i;
    int u;
    int v;
    int w;
    int h;
    int x;

    tex = text_get(name_code(ninjalzr_glow_tex));
    if (!tex) {
        return 0;
    }
    work = actor_new(5, sizeof(ninjalzr_work));
    if (!work) {
        return 0;
    }
    actor_set_routines(&work->head, (actor_routine)ninjalzr_act, (actor_routine)ninjalzr_die, ninjalzr_file);
    work->total = time + 30;
    work->size = size;
    work->mouth = mouth;
    work->map = GM_CurrentMap;
    work->time = work->total;
    for (i = 0; i < 7; i++) {
        work->prims[i] = ninjalzr_get_prim(18, 1, 0, &work->verts[i * 4], 0);
        u = tex->u;
        w = tex->w;
        v = tex->v;
        h = tex->h;
        ((POLY_FT4 *)work->prims[i]->packs[0])->u0 = u;
        ((POLY_FT4 *)work->prims[i]->packs[0])->v0 = v;
        x = u + w;
        ((POLY_FT4 *)work->prims[i]->packs[0])->u1 = x;
        ((POLY_FT4 *)work->prims[i]->packs[0])->v1 = v;
        ((POLY_FT4 *)work->prims[i]->packs[0])->u2 = u;
        v += h;
        ((POLY_FT4 *)work->prims[i]->packs[0])->v2 = v;
        ((POLY_FT4 *)work->prims[i]->packs[0])->u3 = x;
        ((POLY_FT4 *)work->prims[i]->packs[0])->v3 = v;
        ((POLY_FT4 *)work->prims[i]->packs[0])->tpage = tex->tpage;
        ((POLY_FT4 *)work->prims[i]->packs[0])->clut = tex->clut;
        u = tex->u;
        w = tex->w;
        v = tex->v;
        h = tex->h;
        ((POLY_FT4 *)work->prims[i]->packs[0] + 1)->u0 = u;
        ((POLY_FT4 *)work->prims[i]->packs[0] + 1)->v0 = v;
        x = u + w;
        ((POLY_FT4 *)work->prims[i]->packs[0] + 1)->u1 = x;
        ((POLY_FT4 *)work->prims[i]->packs[0] + 1)->v1 = v;
        ((POLY_FT4 *)work->prims[i]->packs[0] + 1)->u2 = u;
        v += h;
        ((POLY_FT4 *)work->prims[i]->packs[0] + 1)->v2 = v;
        ((POLY_FT4 *)work->prims[i]->packs[0] + 1)->u3 = x;
        ((POLY_FT4 *)work->prims[i]->packs[0] + 1)->v3 = v;
        ((POLY_FT4 *)work->prims[i]->packs[0] + 1)->tpage = tex->tpage;
        ((POLY_FT4 *)work->prims[i]->packs[0] + 1)->clut = tex->clut;
        ((POLY_FT4 *)work->prims[i]->packs[0])->tpage |= 0;             // blended half and half
        ((POLY_FT4 *)work->prims[i]->packs[0] + 1)->tpage |= 0;
        setPolyFT4((POLY_FT4 *)work->prims[i]->packs[0]);
        setPolyFT4((POLY_FT4 *)work->prims[i]->packs[0] + 1);
        setRGB0((POLY_FT4 *)work->prims[i]->packs[0], 0, 0, 0);
        setRGB0((POLY_FT4 *)work->prims[i]->packs[0] + 1, 0, 0, 0);
        setSemiTrans((POLY_FT4 *)work->prims[i]->packs[0], 1);
        setSemiTrans((POLY_FT4 *)work->prims[i]->packs[0] + 1, 1);
    }
    return work;
}

// Above 30 frames left, sparks at the mouth and glows falling in from points ahead; at 30 the laser fires for 10
// frames and at 10 the foam flies; below 30, dimming sparks at the mouth and ahead of it.
void ninjalzr_act(ninjalzr_work *work)
{
    VECTOR scale;
    SVECTOR v;
    SVECTOR rot;
    MATRIX m;
    MATRIX m2;
    dg_prim *prim;
    int half;
    int n;
    int i;
    int s;                              // never used
    int mask;
    int base;

    if (work->time <= 0) {
        GV_DestroyActor(&work->head);
        return;
    }
    GM_CurrentMap = work->map;
    if (--work->laser_time <= 0) {
        if (work->laser) {
            GV_DestroyActor(work->laser);
        }
        work->laser = 0;
    }
    for (i = 0; i < 100; i++) {
        if ((signed char)--work->sparks[i].life < 0) {
            work->sparks[i].life = 0;
        }
    }
    // the mouth's matrix, turned and moved forward
    geom_set_matrix(work->mouth);
    v.vx = 1024;
    v.vy = 0;
    v.vz = 0;
    geom_turn(&v);
    v.vx = 0;
    v.vy = 0;
    v.vz = 350;
    geom_move(&v);
    ReadRotMatrix(&m);
    ReadRotMatrix(&work->m);
    i = work->size / 10;
    half = i >> 1;
    work->m.t[0] += rand() % i - half;
    work->m.t[1] += rand() % i - half;
    work->m.t[2] += rand() % i - half;
    if (work->time > 30) {
        i = work->time - 30;
        ninjalzr_spark_new(work, &m, work->size >> 1, 127 / i, 127 / i, 255 / i, 6, 0, 0, 0);
        n = (work->total - work->time) * 7 / (work->total - 30);
        mask = (work->time - 30) * 8 / (work->total - 30);
        base = (work->time - 30) * 7 / (work->total - 30);
        for (i = 0; i < n; i++) {
            if (work->glow_time[i] == 0) {
                work->glows[i].vx = (rand() & (work->size >> 1)) - (work->size >> 2);
                work->glows[i].vy = (rand() & (work->size >> 1)) - (work->size >> 2);
                work->glows[i].vz = (rand() & (work->size >> 1)) - (work->size >> 2) + work->size;
                work->glow_time[i] = (rand() & mask) + base + 5;
                setRGB0((POLY_FT4 *)work->prims[i]->packs[0], 128, 128, 255);
                setRGB0((POLY_FT4 *)work->prims[i]->packs[0] + 1, 118, 118, 245);
            } else {
                work->glows[i].vx -= work->glows[i].vx / work->glow_time[i];
                work->glows[i].vy -= work->glows[i].vy / work->glow_time[i];
                work->glows[i].vz -= work->glows[i].vz / work->glow_time[i];
                work->glow_time[i]--;
            }
            memset(&work->verts[i * 4], 0, sizeof(SVECTOR) * 4);
            work->verts[i * 4].vx = -(work->size >> 5);
            work->verts[i * 4].vy = -(work->size >> 5);
            work->verts[i * 4 + 1].vx = -(work->size >> 5);
            work->verts[i * 4 + 1].vy = work->size >> 5;
            work->verts[i * 4 + 2].vx = work->size >> 5;
            work->verts[i * 4 + 2].vy = -(work->size >> 5);
            work->verts[i * 4 + 3].vx = work->size >> 5;
            work->verts[i * 4 + 3].vy = work->size >> 5;
            v.vx = (m.t[0] - camera_final.v.eye.vx) >> 2;
            v.vy = (m.t[1] - camera_final.v.eye.vy) >> 2;
            v.vz = (m.t[2] - camera_final.v.eye.vz) >> 2;
            rot.vx = -ratan2(v.vy, SquareRoot0(v.vx * v.vx + v.vz * v.vz));
            rot.vy = ratan2(v.vx, v.vz);
            rot.vz = 0;
            geom_place(&zero_vector, &rot);
            geom_transform(&work->verts[i * 4], &work->verts[i * 4], 4);
            geom_set_matrix(&m);
            v = work->glows[i];
            geom_transform(&v, &v, 1);
            geom_place(&v, &zero_vector);
            geom_transform(&work->verts[i * 4], &work->verts[i * 4], 4);
        }
    } else if (work->time == 30) {
        for (i = 0; i < 7; i++) {
            prim = work->prims[i];
            if (prim) {
                chanl_dequeue_prim(prim);
                prim_free(prim);
            }
        }
        work->laser_time = 10;
        work->laser = mgrexlzr_new(&work->m);
    } else {
        if (work->time == 10) {
            geom_set_matrix(&m);
            v.vx = 1024;
            v.vy = 0;
            v.vz = 0;
            geom_turn(&v);
            ReadRotMatrix(&m2);
            scale.vx = 512;
            scale.vy = 512;
            scale.vz = 512;
            ScaleMatrix(&m2, &scale);
            ninjalzr_foam_new(&m2);
        }
        if (work->time >= 7) {
            i = 30 - work->time;
            ninjalzr_spark_new(work, &m, work->size, 127 / i, 127 / i, 255 / i, 6, 0, 0, 0);
        }
        if (work->time >= 11) {
            memset(&v, 0, sizeof(SVECTOR));
            v.vz = work->size >> 2;
            geom_set_matrix(&m);
            geom_move(&v);
            ReadRotMatrix(&m2);
            i = 30 - work->time;
            ninjalzr_spark_new(work, &m2, work->size >> 1, 95 / i, 95 / i, 255 / i, 6, 0, 0, 0);
        }
        if (work->time >= 16) {
            memset(&v, 0, sizeof(SVECTOR));
            v.vz = work->size >> 1;
            geom_set_matrix(&m);
            geom_move(&v);
            ReadRotMatrix(&m2);
            i = 30 - work->time;
            ninjalzr_spark_new(work, &m2, work->size >> 1, 63 / i, 63 / i, 255 / i, 6, 0, 0, 0);
        }
    }
    work->time--;
}

void ninjalzr_die(ninjalzr_work *work)
{
    if (work->laser) {
        GV_DestroyActor(work->laser);
    }
}

// In the first free slot of the 100, if any.
void ninjalzr_spark_new(ninjalzr_work *work, MATRIX *m, int size, unsigned char r, unsigned char g, unsigned char b,
                        unsigned char life, unsigned char f6, unsigned char f7, unsigned char f8)
{
    int i;

    for (i = 0; i < 100; i++) {
        if (work->sparks[i].life == 0) {
            break;
        }
    }
    if (i < 100) {
        work->sparks[i].life = life + 1;
        lzrglow_spark(m, size, r, g, b, life, f6, f7, f8, work->sparks[i].glow);
    }
}

// Eight flakes from the matrix's place, each its own way, drawn additive, fading over 8 frames.
void *ninjalzr_foam_new(MATRIX *m)
{
    SVECTOR step;
    SVECTOR jitter;
    SVECTOR q[4];
    ninjalzr_foam_work *work;
    dg_texture *tex;
    POLY_FT4 *p;
    int a;
    int i;

    tex = text_get(name_code(ninjalzr_foam_tex));
    if (!tex) {
        return 0;
    }
    work = actor_new(5, sizeof(ninjalzr_foam_work));
    if (!work) {
        return 0;
    }
    actor_set_routines(&work->head, (actor_routine)ninjalzr_foam_act, (actor_routine)ninjalzr_foam_die, ninjalzr_file);
    work->time = 8;
    work->colour[0] = 255;
    work->colour[1] = 255;
    work->colour[2] = 255;
    work->map = GM_CurrentMap;
    geom_set_matrix(m);
    for (i = 0; i < 8; i++) {
        a = rand_below(4096);
        step.vx = rcos(a);
        step.vz = rsin(a);
        step.vy = rand_below(256) + 64;
        step.vx /= step.vy;
        step.vz /= step.vy;
        jitter.vx = rand_around(512);
        jitter.vy = rand_around(512);
        jitter.vz = rand_around(512);
        q[0].vx = step.vx;
        q[0].vy = step.vy;
        q[0].vz = step.vz;
        q[1].vx = step.vx + jitter.vx;
        q[1].vy = step.vy + jitter.vy;
        q[1].vz = step.vz + jitter.vz;
        q[2].vx = step.vx - jitter.vx;
        q[2].vy = step.vy - jitter.vy;
        q[2].vz = step.vz - jitter.vz;
        q[3].vx = step.vx * 4;
        q[3].vy = step.vy * 4;
        q[3].vz = step.vz * 4;
        geom_rotate(q, &work->steps[i], 1);
        geom_transform(q, &work->verts[i * 4], 4);
    }
    work->prim = ninjalzr_get_prim(18, 8, 0, work->verts, &ninjalzr_foam_rect);
    p = (POLY_FT4 *)work->prim->packs[0];
    for (i = 0; i < 8; i++, p++) {
        setlen(p, 9);
        setcode(p, 0x2E);
        ninjalzr_uv(p, tex);
        p->tpage |= 0x20;                                       // additive
        setRGB0(p, 127, 255, 255);
    }
    p = (POLY_FT4 *)work->prim->packs[1];
    for (i = 0; i < 8; i++, p++) {
        setlen(p, 9);
        setcode(p, 0x2E);
        ninjalzr_uv(p, tex);
        p->tpage |= 0x20;
        setRGB0(p, 127, 255, 255);
    }
    return work;
}

void ninjalzr_foam_act(ninjalzr_foam_work *work)
{
    short colour[3];
    POLY_FT4 *p;
    int c;
    int i;

    GM_CurrentMap = work->map;
    if (--work->time <= 0) {
        GV_DestroyActor(&work->head);
        return;
    }
    c = work->time * 10;
    colour[0] = work->colour[0] * c / 256;
    colour[1] = work->colour[1] * c / 256;
    colour[2] = work->colour[2] * c / 256;
    p = (POLY_FT4 *)work->prim->packs[gv_buffer];
    for (i = 0; i < 8; i++, p++) {
        work->verts[i * 4].vx += work->steps[i].vx;
        work->verts[i * 4].vy += work->steps[i].vy;
        work->verts[i * 4].vz += work->steps[i].vz;
        work->verts[i * 4 + 1].vx += work->steps[i].vx;
        work->verts[i * 4 + 1].vy += work->steps[i].vy;
        work->verts[i * 4 + 1].vz += work->steps[i].vz;
        work->verts[i * 4 + 2].vx += work->steps[i].vx;
        work->verts[i * 4 + 2].vy += work->steps[i].vy;
        work->verts[i * 4 + 2].vz += work->steps[i].vz;
        work->verts[i * 4 + 3].vx += work->steps[i].vx;
        work->verts[i * 4 + 3].vy += work->steps[i].vy;
        work->verts[i * 4 + 3].vz += work->steps[i].vz;
        p->r0 = colour[0];
        p->g0 = colour[1];
        p->b0 = colour[2];
    }
}

void ninjalzr_foam_die(ninjalzr_foam_work *work)
{
    dg_prim *prim;

    prim = work->prim;
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
}

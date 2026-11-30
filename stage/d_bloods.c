// Blood spreading on the floor ("ketchap"): two quads growing at a place over the frames given, the first over the
// first half, the second from a quarter on, or at their full size at once. Kinds 4 to 7 last a frame each.
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "prim.h"
#include "chanl.h"
#include "geom.h"
#include "util.h"

typedef struct {
    actor head;
    dg_prim *prim;
    SVECTOR verts[2][4];
    SVECTOR places[2];
    SVECTOR rot;
    int map;
    int time;
    SVECTOR pos;
    int kind;                           // odd: at full size; 2 to 5 shaded (0, 0, 32), else (90, 128, 128); 4 to 7
                                        // counted in d_bloods_time and ended each frame
    int size;
    int frames;
} d_bloods_work;

extern int GM_CurrentMap;
extern SVECTOR zero_vector;
// In each stage's data:
extern int d_bloods_time;               // kinds 4 to 7's time, kept between their frames
extern unsigned char d_bloods_texture[]; // "ketchap"
extern char d_bloods_file[];            // "d_bloods.c"

static __inline__ dg_prim *d_bloods_get_prim(int flags, int n, int chanl, SVECTOR *v, void *extra)
{
    dg_prim *prim;

    prim = prim_make(flags, n, chanl, v, extra);
    if (prim) {
        chanl_queue_prim(prim);
        prim->groups = GM_CurrentMap;
    }
    return prim;
}

// The first quad at size s, its first corner drawn out.
#define D_BLOODS_FIRST(work, v, s) \
    { \
        (work)->places[0].vx = (work)->pos.vx; \
        (work)->places[0].vy = (work)->pos.vy; \
        (work)->places[0].vz = (work)->pos.vz; \
        (v)[0].vx = -(s) * 3 / 2; \
        (v)[0].vy = 0; \
        (v)[0].vz = (s); \
        (v)[1].vx = (s); \
        (v)[1].vy = 0; \
        (v)[1].vz = (s); \
        (v)[2].vx = -(s); \
        (v)[2].vy = 0; \
        (v)[2].vz = -(s); \
        (v)[3].vx = (s); \
        (v)[3].vy = 0; \
        (v)[3].vz = -(s); \
        geom_place(&(work)->places[0], &(work)->rot); \
        geom_transform((v), (work)->verts[0], 4); \
    }

// The second quad at size s, its third corner drawn out.
#define D_BLOODS_SECOND(work, v, s) \
    { \
        (work)->places[1].vx = (work)->pos.vx; \
        (work)->places[1].vy = (work)->pos.vy; \
        (work)->places[1].vz = (work)->pos.vz; \
        (v)[0].vx = -(s); \
        (v)[0].vy = 0; \
        (v)[0].vz = (s) * 2 / 3; \
        (v)[1].vx = (s); \
        (v)[1].vy = 0; \
        (v)[1].vz = (s) * 2 / 3; \
        (v)[2].vx = -(s) * 2; \
        (v)[2].vy = 0; \
        (v)[2].vz = -(s) * 2 / 3; \
        (v)[3].vx = (s); \
        (v)[3].vy = 0; \
        (v)[3].vz = -(s) * 2 / 3; \
        geom_place(&(work)->places[1], &(work)->rot); \
        geom_transform((v), (work)->verts[1], 4); \
    }

void d_bloods_die(d_bloods_work *work)
{
    dg_prim *prim;

    prim = work->prim;
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
}

void d_bloods_act(d_bloods_work *work)
{
    SVECTOR v[4];
    int s;

    GM_CurrentMap = work->map;
    switch (work->kind) {
    case 0:
    case 2:
        if (work->time < work->frames / 2) {
            s = work->size * work->time * 2 / work->frames;
            D_BLOODS_FIRST(work, v, s);
        }
        if (work->frames / 4 < work->time && work->time < work->frames) {
            s = work->size * (work->time - work->frames / 4) / (work->frames * 3 / 4);
            D_BLOODS_SECOND(work, v, s);
        }
        if (work->time < work->frames) {
            work->time++;
        }
        break;
    case 1:
    case 3:
        s = work->size;
        D_BLOODS_FIRST(work, v, s);
        s = work->size * 120 / 100;
        D_BLOODS_SECOND(work, v, s);
        break;
    case 4:
    case 6:
        if (d_bloods_time < work->frames / 2) {
            s = work->size * d_bloods_time * 2 / work->frames;
            D_BLOODS_FIRST(work, v, s);
        }
        if (work->frames / 4 < d_bloods_time && d_bloods_time < work->frames) {
            s = work->size * (d_bloods_time - work->frames / 4) / (work->frames * 3 / 4);
            D_BLOODS_SECOND(work, v, s);
        }
        if (d_bloods_time < work->frames) {
            d_bloods_time++;
        } else {
            d_bloods_time = 0;
        }
        GV_DestroyActor(&work->head);
        break;
    case 5:
    case 7:
        s = work->size;
        D_BLOODS_FIRST(work, v, s);
        s = work->size * 120 / 100;
        D_BLOODS_SECOND(work, v, s);
        GV_DestroyActor(&work->head);
        break;
    }
}

void d_bloods_quads(POLY_FT4 *pack0, POLY_FT4 *pack1, int n, dg_texture *tex, int kind)
{
    while (--n >= 0) {
        setlen(pack0, 9);
        setcode(pack0, 0x2E);
        setlen(pack1, 9);
        setcode(pack1, 0x2E);
        {
            int u;
            int v;
            int w;
            int h;

            u = tex->u;
            w = tex->w;
            v = tex->v;
            h = tex->h;
            pack0->u0 = u;
            pack0->v0 = v;
            pack0->u1 = u + w;
            pack0->v1 = v;
            pack0->u2 = u;
            pack0->v2 = v + h;
            pack0->u3 = u + w;
            pack0->v3 = v + h;
            pack0->tpage = tex->tpage;
            pack0->clut = tex->clut;
        }
        {
            int u;
            int v;
            int w;
            int h;

            u = tex->u;
            w = tex->w;
            v = tex->v;
            h = tex->h;
            pack1->u0 = u;
            pack1->v0 = v;
            pack1->u1 = u + w;
            pack1->v1 = v;
            pack1->u2 = u;
            pack1->v2 = v + h;
            pack1->u3 = u + w;
            pack1->v3 = v + h;
            pack1->tpage = tex->tpage;
            pack1->clut = tex->clut;
        }
        if (kind == 2 || kind == 3 || kind == 4 || kind == 5) {
            setRGB0(pack0, 0, 0, 32);
            setRGB0(pack1, 0, 0, 32);
        } else {
            setRGB0(pack0, 90, 128, 128);
            setRGB0(pack1, 90, 128, 128);
        }
        pack0++;
        pack1++;
    }
}

int d_bloods_set(d_bloods_work *work, SVECTOR *pos, int kind, int size, int frames)
{
    work->time = 0;
    work->pos = *pos;
    work->kind = kind;
    work->size = size;
    work->frames = frames;
    return 0;
}

int d_bloods_init_prim(d_bloods_work *work, int kind)
{
    SVECTOR pos;
    SVECTOR v[4];
    dg_prim *prim;
    dg_texture *tex;
    int i;

    work->rot = zero_vector;
    for (i = 0; i < 2; i++) {
        pos.vx = work->pos.vx;
        pos.vy = work->pos.vy;
        pos.vz = work->pos.vz;
        work->places[i] = pos;
        v[0].vx = 0;
        v[0].vy = 0;
        v[0].vz = 0;
        v[1].vx = 0;
        v[1].vy = 0;
        v[1].vz = 0;
        v[2].vx = 0;
        v[2].vy = 0;
        v[2].vz = 0;
        v[3].vx = 0;
        v[3].vy = 0;
        v[3].vz = 0;
        geom_place(&work->places[i], &zero_vector);
        geom_transform(v, work->verts[i], 4);
    }
    prim = d_bloods_get_prim(18, 2, 0, work->verts[0], 0);
    work->prim = prim;
    if (!prim) {
        return -1;
    }
    prim->ot_offset = -500;
    tex = text_get(name_code(d_bloods_texture));
    if (!tex) {
        return -1;
    }
    d_bloods_quads((POLY_FT4 *)prim->packs[0], (POLY_FT4 *)prim->packs[1], 2, tex, kind);
    return 0;
}

// The work is ended when the prim cannot be made, and 0 is returned all the same.
int d_bloods_init(d_bloods_work *work, SVECTOR *pos, int kind, int size, int frames)
{
    work->map = GM_CurrentMap;
    d_bloods_set(work, pos, kind, size, frames);
    if (d_bloods_init_prim(work, kind) == -1) {
        GV_DestroyActor(&work->head);
        return 0;
    }
    return 0;
}

void *d_bloods_new(SVECTOR *pos, int kind, int size, int frames)
{
    d_bloods_work *work;

    work = actor_new(7, sizeof(d_bloods_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)d_bloods_act, (actor_routine)d_bloods_die, d_bloods_file);
        if (d_bloods_init(work, pos, kind, size, frames) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}

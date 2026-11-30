// Sword trail: eight quads behind the blade's two points on a followed matrix, fading with age.
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "prim.h"
#include "chanl.h"
#include "geom.h"
#include "gvd.h"

typedef struct {
    actor head;
    int map;
    dg_prim *prim;
    dg_texture *tex;
    MATRIX *follow;
    SVECTOR ends[2];                    // the blade's two points
    int *on;                            // shown while > 0, brighter at 2
    int own_on;
    SVECTOR verts[8][4];                // per quad: the two points now, then as they were a frame before
    int cur;
    int unknown_14C;
} katana_work;

extern int GM_CurrentMap;
// In each stage's data:
extern char katana_file[];              // "katana.c"
extern char katana_error[];             // " Katana Init Err !! \n"

void katana_die(katana_work *work);

void katana_step(katana_work *work)
{
    int prev;
    int i;

    prev = work->cur;
    work->cur = prev + 1;
    if (work->cur >= 8) {
        work->cur = 0;
    }
    i = work->cur;
    geom_set_matrix(work->follow);
    geom_transform(work->ends, work->verts[i], 2);
    work->verts[i][2] = work->verts[prev][0];
    work->verts[i][3] = work->verts[prev][1];
}

void katana_shade(katana_work *work)
{
    POLY_GT4 *packs;
    POLY_GT4 *p;
    int r, g, b;
    int x, y, z;
    int i, k;

    packs = (POLY_GT4 *)work->prim->packs[gv_buffer];
    if (*work->on == 2) {
        r = 55;
        g = 192;
        b = 155;
    } else {
        r = 28;
        g = 96;
        b = 78;
    }
    for (i = 0; i < 8; i++) {
        k = work->cur - i;
        if (k < 0) {
            k += 8;
        }
        p = &packs[k];
        x = r - i * 32;
        if (x < 0) {
            x = 0;
        }
        y = g - i * 32;
        if (y < 0) {
            y = 0;
        }
        z = b - i * 32;
        if (z < 0) {
            z = 0;
        }
        setRGB0(p, x, y, z);
        setRGB1(p, 0, 0, 0);
        x = r - (i + 1) * 32;
        if (x < 0) {
            x = 0;
        }
        y = g - (i + 1) * 32;
        if (y < 0) {
            y = 0;
        }
        z = b - (i + 1) * 32;
        if (z < 0) {
            z = 0;
        }
        setRGB2(p, x, y, z);
        setRGB3(p, 0, 0, 0);
    }
}

void katana_act(katana_work *work)
{
    GM_CurrentMap = work->map;
    katana_step(work);
    katana_shade(work);
    if (*work->on > 0) {
        work->prim->flags &= ~0x100;
    } else {
        work->prim->flags |= 0x100;
    }
}

#define KATANA_UVS(p, tex) \
    { \
        int u, v, w, h; \
        u = (tex)->u; \
        w = (tex)->w; \
        v = (tex)->v; \
        h = (tex)->h; \
        (p)->u0 = u; \
        (p)->v0 = v; \
        (p)->u1 = u + w; \
        (p)->v1 = v; \
        (p)->u2 = u; \
        (p)->v2 = v + h; \
        (p)->u3 = u + w; \
        (p)->v3 = v + h; \
        (p)->tpage = (tex)->tpage; \
        (p)->clut = (tex)->clut; \
    }

void katana_set_packs(POLY_GT4 *p, dg_texture *tex, int abr, int r, int g, int b)
{
    int i;

    for (i = 0; i < 8; i++, p++) {
        setPolyGT4(p);
        setRGB0(p, r + 100, g + 100, b + 100);
        setRGB1(p, r + 100, g + 100, b + 100);
        setRGB2(p, r - 100, g - 100, b - 100);
        setRGB3(p, r - 100, g - 100, b - 100);
        if (abr < 4) {
            setSemiTrans(p, 1);
            KATANA_UVS(p, tex);
            p->tpage = (p->tpage & ~0x60) | (abr << 5);
        } else {
            KATANA_UVS(p, tex);
        }
    }
}

int katana_init(katana_work *work, MATRIX *follow, SVECTOR *tip, SVECTOR *hilt, int *on)
{
    dg_prim *prim;
    dg_texture *tex;

    work->follow = follow;
    work->ends[0] = *tip;
    work->ends[1] = *hilt;
    work->on = on;
    prim = prim_make(20, 8, 0, work->verts[0], 0);
    if (prim) {
        chanl_queue_prim(prim);
        prim->groups = GM_CurrentMap;
    }
    work->prim = prim;
    if (!prim) {
        return -1;
    }
    prim->world = prim_identity;
    tex = text_get(0x38A9);
    work->tex = tex;
    if (!tex) {
        return -1;
    }
    katana_set_packs((POLY_GT4 *)prim->packs[0], tex, 1, 128, 128, 128);
    katana_set_packs((POLY_GT4 *)prim->packs[1], tex, 1, 128, 128, 128);
    work->unknown_14C = 0;
    work->cur = 0;
    work->map = GM_CurrentMap;
    return 0;
}

void katana_die(katana_work *work)
{
    dg_prim *prim;

    prim = work->prim;
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
}

void *katana_new(MATRIX *follow, SVECTOR *tip, SVECTOR *hilt, int *on)
{
    katana_work *work;

    work = actor_new(4, sizeof(katana_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)katana_act, (actor_routine)katana_die, katana_file);
        if (katana_init(work, follow, tip, hilt, on) < 0) {
            printf(katana_error);
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}

void *katana_new_demo(MATRIX *follow)
{
    katana_work *work;
    SVECTOR tip;
    SVECTOR hilt;

    work = actor_new(4, sizeof(katana_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)katana_act, (actor_routine)katana_die, katana_file);
        work->own_on = 1;
        tip.vx = 0;
        tip.vy = -65;
        tip.vz = -883;
        hilt.vx = 0;
        hilt.vy = -65;
        hilt.vz = -45;
        if (katana_init(work, follow, &tip, &hilt, &work->own_on) < 0) {
            printf(katana_error);
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}

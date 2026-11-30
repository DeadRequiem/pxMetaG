// Bubbles from the player's part 6: 4 and twice 16 sprites ("awa_s", "awa_2", "awa_3") drifting, spreading, growing
// and fading over 48 frames.
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "prim.h"
#include "chanl.h"
#include "object.h"
#include "geom.h"
#include "util.h"

typedef struct {
    actor head;
    int map;
    int time;
    dg_prim *prims[3];
    SVECTOR set1[4];
    SVECTOR set2[16];
    SVECTOR set3[16];
    SVECTOR speed;                      // all the sets', slowing by a sixteenth a frame
    RECT sizes[3];                      // the prims' sprite sizes
    dg_texture *tex[3];
} bub_d_sn_work;

extern int GM_CurrentMap;
extern int gv_buffer;
extern gm_object *player_object;
// In each stage's data:
extern unsigned char bub_d_sn_texture1[];       // "awa_s"
extern unsigned char bub_d_sn_texture2[];       // "awa_2"
extern unsigned char bub_d_sn_texture3[];       // "awa_3"
extern char bub_d_sn_file[];                    // "bub_d_sn.c"
// n packets' colour one grey (tex is not used).
void bub_d_sn_shade(POLY_FT4 *pack, int n, int shade, dg_texture *tex)
{
    while (--n >= 0) {
        setRGB0(pack, shade, shade, shade);
        pack++;
    }
}

static __inline__ dg_prim *bub_d_sn_get_prim(int flags, int n, int chanl, SVECTOR *v, void *extra)
{
    dg_prim *prim;

    prim = prim_make(flags, n, chanl, v, extra);
    if (prim) {
        chanl_queue_prim(prim);
        prim->groups = GM_CurrentMap;
    }
    return prim;
}

void bub_d_sn_act(bub_d_sn_work *work)
{
    SVECTOR *p;
    SVECTOR *q;
    SVECTOR *r;
    int i;
    int n;

    GM_CurrentMap = work->map;
    if (++work->time >= 48) {
        GV_DestroyActor(&work->head);
        return;
    }
    work->sizes[0].h = work->sizes[0].w = (work->sizes[0].y = work->sizes[0].x = work->time + 10) * 2;
    work->sizes[1].h = work->sizes[1].w = (work->sizes[1].y = work->sizes[1].x = work->time / 2 + 20) * 2;
    work->sizes[2].h = work->sizes[2].w = (work->sizes[2].y = work->sizes[2].x = work->time / 2 + 20) * 2;
    p = work->set1;
    q = work->set2;
    r = work->set3;
    for (i = 0; i < 4; i++, p++) {
        p->vx = p->vx + rand_around(4) + work->speed.vx / 32;
        p->vy = p->vy + rand_below(2) + 3 + work->speed.vy;
        p->vz = p->vz + rand_around(4) + work->speed.vz / 32;
    }
    for (i = 0; i < 16; i++, q++, r++) {
        n = i + 24;
        q->vx = q->vx + rand_around(4) + work->speed.vx / n;
        q->vy = q->vy + i + work->speed.vy;
        q->vz = q->vz + rand_around(4) + work->speed.vz / n;
        n = i + 16;
        r->vx = r->vx + rand_around(4) + work->speed.vx / n;
        r->vy = r->vy + i / 2 + work->speed.vy;
        r->vz = r->vz + rand_around(4) + work->speed.vz / n;
    }
    n = (48 - work->time) * 255 / 48;
    bub_d_sn_shade((POLY_FT4 *)work->prims[0]->packs[gv_buffer], 4, n, work->tex[0]);
    bub_d_sn_shade((POLY_FT4 *)work->prims[1]->packs[gv_buffer], 16, n, work->tex[1]);
    bub_d_sn_shade((POLY_FT4 *)work->prims[2]->packs[gv_buffer], 16, n, work->tex[2]);
    work->speed.vx = work->speed.vx * 15 / 16;
    work->speed.vy = work->speed.vy * 15 / 16;
    work->speed.vz = work->speed.vz * 15 / 16;
}

void bub_d_sn_set_packs(POLY_FT4 *pack, int n, dg_texture *tex)
{
    int u;
    int v;
    int w;
    int h;

    while (--n >= 0) {
        setlen(pack, 9);
        setcode(pack, 0x2E);
        setRGB0(pack, 128, 128, 128);
        u = tex->u;
        w = tex->w;
        v = tex->v;
        h = tex->h;
        pack->u0 = u;
        pack->v0 = v;
        pack->u1 = u + w;
        pack->v1 = v;
        pack->u2 = u;
        pack->v2 = v + h;
        pack->u3 = u + w;
        pack->v3 = v + h;
        pack->tpage = tex->tpage;
        pack->clut = tex->clut;
        pack->tpage |= 0x60;            // a quarter added
        pack++;
    }
}

int bub_d_sn_init(bub_d_sn_work *work, int map)
{
    dg_prim *prim;
    dg_texture *tex;
    SVECTOR *p;
    SVECTOR *q;
    SVECTOR *r;
    int i;

    work->map = map;
    work->sizes[0].x = 0;
    work->sizes[0].y = 0;
    work->sizes[0].w = 0;
    work->sizes[0].h = 0;
    work->sizes[1] = work->sizes[0];
    work->sizes[2] = work->sizes[1];
    prim = bub_d_sn_get_prim(1042, 4, 0, work->set1, &work->sizes[0]);
    work->prims[0] = prim;
    if (!prim) {
        return -1;
    }
    prim->ot_offset = 300;
    tex = text_get(name_code(bub_d_sn_texture1));
    work->tex[0] = tex;
    if (!tex) {
        return -1;
    }
    bub_d_sn_set_packs((POLY_FT4 *)prim->packs[0], 4, tex);
    bub_d_sn_set_packs((POLY_FT4 *)prim->packs[1], 4, tex);
    prim = bub_d_sn_get_prim(1042, 16, 0, work->set2, &work->sizes[1]);
    work->prims[1] = prim;
    if (!prim) {
        return -1;
    }
    prim->ot_offset = 300;
    tex = text_get(name_code(bub_d_sn_texture2));
    work->tex[1] = tex;
    if (!tex) {
        return -1;
    }
    bub_d_sn_set_packs((POLY_FT4 *)prim->packs[0], 16, tex);
    bub_d_sn_set_packs((POLY_FT4 *)prim->packs[1], 16, tex);
    prim = bub_d_sn_get_prim(1042, 16, 0, work->set3, &work->sizes[2]);
    work->prims[2] = prim;
    if (!prim) {
        return -1;
    }
    prim->ot_offset = 300;
    tex = text_get(name_code(bub_d_sn_texture3));
    work->tex[2] = tex;
    if (!tex) {
        return -1;
    }
    bub_d_sn_set_packs((POLY_FT4 *)prim->packs[0], 16, tex);
    bub_d_sn_set_packs((POLY_FT4 *)prim->packs[1], 16, tex);
    p = work->set1;
    q = work->set2;
    r = work->set3;
    work->time = 0;
    work->speed.vx = 0;
    work->speed.vy = -3;
    work->speed.vz = 0;
    for (i = 0; i < 4; i++, p++) {
        p->vx = rand_around(32);
        p->vy = rand_around(32);
        p->vz = rand_below(32) + 50;
    }
    for (i = 0; i < 16; i++, q++, r++) {
        q->vx = rand_around(32);
        q->vy = rand_around(32);
        q->vz = rand_below(32) + 50;
        r->vx = rand_around(32);
        r->vy = rand_around(32);
        r->vz = rand_below(32) + 50;
    }
    geom_set_matrix(&player_object->objs->parts[6].world);
    geom_transform(work->set1, work->set1, 4);
    geom_transform(work->set2, work->set2, 16);
    geom_transform(work->set3, work->set3, 16);
    return 0;
}

void bub_d_sn_die(bub_d_sn_work *work)
{
    dg_prim *prim;

    prim = work->prims[0];
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
    prim = work->prims[1];
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
    prim = work->prims[2];
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
}

void *bub_d_sn_new(int name, int map)
{
    bub_d_sn_work *work;

    work = actor_new(5, sizeof(bub_d_sn_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)bub_d_sn_act, (actor_routine)bub_d_sn_die, bub_d_sn_file);
        if (bub_d_sn_init(work, map) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}

// Hiyoko: three stars ("hosi") circling 100 out from a place, once round every 16 frames; made by script ('p' the
// place; it stays) or by s03c's own code (johnny.c's by the tables), 500 above a followed matrix, for some frames.
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "prim.h"
#include "chanl.h"
#include "geom.h"
#include "gcl.h"
#include "ptsprite.h"
#include "util.h"

typedef struct {
    actor head;
    int map;
    int unknown_24;
    dg_prim *prim;
    SVECTOR points[3];
    SVECTOR verts[3];
    char unknown_5C[8];
    dg_texture *tex;
    SVECTOR pos;
    MATRIX *follow;
    int time;                           // frames left; -1 for none
} hiyoko_work;

extern int GM_CurrentMap;
extern int gv_frame_count;
extern SVECTOR zero_vector;
// In each stage's data:
extern unsigned char hiyoko_texture[];  // "hosi"
extern char hiyoko_file[];              // "hiyoko.c"

// The script's next vector into v, if there is one: 1, else 0 (opt is not read).
int hiyoko_parse_vector(unsigned char *opt, SVECTOR *v)
{
    unsigned char *p;

    p = parse_next();
    if (!p) {
        return 0;
    }
    parse_vector(p, (short *)v);
    return 1;
}

void hiyoko_act(hiyoko_work *work)
{
    SVECTOR rot;
    SVECTOR *v;
    int i;

    if (work->time > 0 && --work->time == 0) {
        GV_DestroyActor(&work->head);
        return;
    }
    if (work->follow) {
        work->pos.vx = work->follow->t[0];
        work->pos.vy = work->follow->t[1] + 500;
        work->pos.vz = work->follow->t[2];
    }
    GM_CurrentMap = work->map;
    rot = zero_vector;
    rot.vy = gv_frame_count << 8;
    geom_place(&work->pos, &rot);
    geom_transform(work->points, work->verts, 3);
    for (v = work->verts, i = 0; i < 3; i++, v++) {
        v->pad = 50;
    }
}

void hiyoko_packs(POLY_FT4 *p, int n, dg_texture *tex)
{
    int u;
    int v;
    int w;
    int h;

    for (n--; n >= 0; n--) {
        setPolyFT4(p);
        setSemiTrans(p, 1);
        setRGB0(p, 128, 128, 128);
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
        p->tpage |= 0x20;               // see-through by adding
        p++;
    }
}

int hiyoko_init(hiyoko_work *work, int map)
{
    SVECTOR v;
    SVECTOR rot;
    dg_prim *prim;
    dg_texture *tex;
    unsigned char *opt;
    SVECTOR *p;
    int i;

    work->map = map;
    work->time = -1;
    work->follow = 0;
    opt = GCL_GetOption('p');
    if (opt) {
        hiyoko_parse_vector(opt, &work->pos);
    }
    work->prim = prim = ptsprite_new(3, work->verts);
    prim->unknown_4C = 0;
    if (!prim) {
        return -1;
    }
    prim->ot_offset = 0;
    work->tex = tex = text_get(name_code(hiyoko_texture));
    if (!tex) {
        return -1;
    }
    hiyoko_packs((POLY_FT4 *)prim->packs[0], 3, tex);
    hiyoko_packs((POLY_FT4 *)prim->packs[1], 3, tex);
    v.vx = 100;
    v.vy = 0;
    v.vz = 0;
    rot = zero_vector;
    for (p = work->points, i = 0; i < 3; i++, p++) {
        geom_place(&zero_vector, &rot);
        geom_transform(&v, p, 1);
        rot.vy += 1365;
    }
    return 0;
}

int hiyoko_init_follow(hiyoko_work *work, MATRIX *follow, int time)
{
    SVECTOR v;
    SVECTOR rot;
    dg_prim *prim;
    dg_texture *tex;
    SVECTOR *p;
    int i;

    work->follow = follow;
    work->time = time;
    work->map = GM_CurrentMap;
    work->prim = prim = ptsprite_new(3, work->verts);
    prim->unknown_4C = 0;
    if (!prim) {
        return -1;
    }
    prim->ot_offset = 0;
    work->tex = tex = text_get(name_code(hiyoko_texture));
    if (!tex) {
        return -1;
    }
    hiyoko_packs((POLY_FT4 *)prim->packs[0], 3, tex);
    hiyoko_packs((POLY_FT4 *)prim->packs[1], 3, tex);
    v.vx = 100;
    v.vy = 0;
    v.vz = 0;
    rot = zero_vector;
    for (p = work->points, i = 0; i < 3; i++, p++) {
        geom_place(&zero_vector, &rot);
        geom_transform(&v, p, 1);
        rot.vy += 1365;
    }
    return 0;
}

void hiyoko_die(hiyoko_work *work)
{
    dg_prim *prim;

    prim = work->prim;
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
}

void *hiyoko_new(int name, int map)
{
    hiyoko_work *work;

    work = actor_new(5, sizeof(hiyoko_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)hiyoko_act, (actor_routine)hiyoko_die, hiyoko_file);
        if (hiyoko_init(work, map) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}

void *hiyoko_new_follow(MATRIX *follow, int time)
{
    hiyoko_work *work;

    work = actor_new(5, sizeof(hiyoko_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)hiyoko_act, (actor_routine)hiyoko_die, hiyoko_file);
        if (hiyoko_init_follow(work, follow, time) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}

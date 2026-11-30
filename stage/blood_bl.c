// A spreading blood pool (s08c and s08cr): one flat "ketchap_grey" square at 'p', turned by 'd', growing to the 's'
// size over 't' frames.
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "prim.h"
#include "chanl.h"
#include "geom.h"
#include "gcl.h"
#include "util.h"

typedef struct {
    actor head;
    dg_prim *prim;
    SVECTOR pos;
    SVECTOR verts[4];
    SVECTOR rot;
    int size;
    int time;
    int frame;
    int map;
} blood_bl_work;

extern int GM_CurrentMap;
// In each stage's data:
extern unsigned char blood_bl_texture[];    // "ketchap_grey"
extern char blood_bl_file[];                // "blood_bl.c"

int blood_bl_parse_vectors(unsigned char *opt, SVECTOR *out)
{
    unsigned char *p;
    int n;

    n = 0;
    while ((p = parse_next())) {
        parse_vector(p, (short *)out);
        out++;
        n++;
    }
    return n;
}

void blood_bl_die(blood_bl_work *work)
{
    dg_prim *prim;

    prim = work->prim;
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
}

void blood_bl_act(blood_bl_work *work)
{
    SVECTOR quad[4];
    int size;

    if (work->frame < work->time) {
        work->frame++;
        size = work->size * work->frame / work->time;
        quad[0].vx = size;
        quad[0].vy = 0;
        quad[0].vz = size;
        quad[1].vx = -size;
        quad[1].vy = 0;
        quad[1].vz = size;
        quad[2].vx = size;
        quad[2].vy = 0;
        quad[2].vz = -size;
        quad[3].vx = -size;
        quad[3].vy = 0;
        quad[3].vz = -size;
        geom_place(&work->pos, &work->rot);
        geom_transform(quad, work->verts, 4);
    }
}

// 'r' the ordering offset, 'u' the blend mode (0 to 3), 'c' the colour; without 'c' the colour is whatever the
// stack holds.
int blood_bl_init(blood_bl_work *work, int map)
{
    unsigned char *opt;
    dg_prim *prim;
    dg_texture *tex;
    POLY_FT4 *pack0;
    POLY_FT4 *pack1;
    SVECTOR color;
    int ot;
    int abr;

    ot = 0;
    work->frame = 0;
    opt = GCL_GetOption('r');
    if (opt) {
        ot = parse_int(opt);
    }
    opt = GCL_GetOption('p');
    if (opt) {
        blood_bl_parse_vectors(opt, &work->pos);
    }
    opt = GCL_GetOption('d');
    if (opt) {
        blood_bl_parse_vectors(opt, &work->rot);
    }
    opt = GCL_GetOption('s');
    if (opt) {
        work->size = parse_int(opt);
    }
    opt = GCL_GetOption('t');
    if (opt) {
        work->time = parse_int(opt);
    } else {
        work->time = 1;
    }
    opt = GCL_GetOption('u');
    if (opt) {
        abr = parse_int(opt);
        abr &= 3;
    } else {
        abr = 0;
    }
    opt = GCL_GetOption('c');
    if (opt) {
        blood_bl_parse_vectors(opt, &color);
    }
    work->map = map;
    GM_CurrentMap = map;
    prim = prim_make(18, 1, 0, work->verts, 0);
    if (prim) {
        chanl_queue_prim(prim);
        prim->groups = GM_CurrentMap;
    }
    work->prim = prim;
    if (!prim) {
        return -1;
    }
    prim->ot_offset = ot;
    tex = text_get(name_code(blood_bl_texture));
    if (!tex) {
        return -1;
    }
    pack0 = (POLY_FT4 *)prim->packs[0];
    pack1 = (POLY_FT4 *)prim->packs[1];
    setPolyFT4(pack0);
    setSemiTrans(pack0, 1);
    setPolyFT4(pack1);
    setSemiTrans(pack1, 1);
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
    setRGB0(pack0, color.vx, color.vy, color.vz);
    setRGB0(pack1, color.vx, color.vy, color.vz);
    pack0->tpage |= abr << 5;
    pack1->tpage |= abr << 5;
    return 0;
}

void *blood_bl_new(int name, int map)
{
    blood_bl_work *work;

    work = actor_new(4, sizeof(blood_bl_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)blood_bl_act, (actor_routine)blood_bl_die, blood_bl_file);
        if (blood_bl_init(work, map) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}

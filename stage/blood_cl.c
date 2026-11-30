// Blood pools: flat "ketchap_grey" squares at the 'p' points, turned by 'd' and sized by 's'.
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
    SVECTOR verts[64];                  // 4 per pool
    int map;
} blood_cl_work;

extern int GM_CurrentMap;
// In each stage's data:
extern unsigned char blood_cl_texture[];    // "ketchap_grey"
extern char blood_cl_file[];                // "blood_cl.c"

// The script's next vectors into out, while there are any; how many.
int blood_cl_parse_vectors(unsigned char *opt, SVECTOR *out)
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

// The script's next numbers into out, while there are any.
void blood_cl_parse_ints(unsigned char *opt, int *out)
{
    unsigned char *p;

    while ((p = parse_next())) {
        *out = parse_int(p);
        out++;
    }
}

void blood_cl_die(blood_cl_work *work)
{
    dg_prim *prim;

    prim = work->prim;
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
}

void blood_cl_act(blood_cl_work *work)
{
}

int blood_cl_init(blood_cl_work *work, int map)
{
    unsigned char *opt;
    dg_prim *prim;
    dg_texture *tex;
    POLY_FT4 *pack0;
    POLY_FT4 *pack1;
    SVECTOR pos[16];
    SVECTOR rot[16];
    int size[16];
    SVECTOR quad[4];
    SVECTOR color;
    int ot;
    int n;
    int abr;
    int i;

    ot = 0;
    n = 0;
    opt = GCL_GetOption('r');
    if (opt) {
        ot = parse_int(opt);
    }
    opt = GCL_GetOption('p');
    if (opt) {
        n = blood_cl_parse_vectors(opt, pos);
        opt = GCL_GetOption('d');
        if (opt) {
            blood_cl_parse_vectors(opt, rot);
        }
        opt = GCL_GetOption('s');
        if (opt) {
            blood_cl_parse_ints(opt, size);
        }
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
        blood_cl_parse_vectors(opt, &color);
    }
    work->map = map;
    GM_CurrentMap = map;
    for (i = 0; i < n; i++) {
        quad[0].vx = size[i];
        quad[0].vy = 0;
        quad[0].vz = size[i];
        quad[1].vx = -size[i];
        quad[1].vy = 0;
        quad[1].vz = size[i];
        quad[2].vx = size[i];
        quad[2].vy = 0;
        quad[2].vz = -size[i];
        quad[3].vx = -size[i];
        quad[3].vy = 0;
        quad[3].vz = -size[i];
        geom_place(&pos[i], &rot[i]);
        geom_transform(quad, &work->verts[i * 4], 4);
    }
    prim = prim_make(4114, n, 0, work->verts, 0);
    if (prim) {
        chanl_queue_prim(prim);
        prim->groups = GM_CurrentMap;
    }
    work->prim = prim;
    if (!prim) {
        return -1;
    }
    prim->ot_offset = ot;
    tex = text_get(name_code(blood_cl_texture));
    if (!tex) {
        return -1;
    }
    pack0 = (POLY_FT4 *)prim->packs[0];
    pack1 = (POLY_FT4 *)prim->packs[1];
    while (--n >= 0) {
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
        pack0++;
        pack1++;
    }
    return 0;
}

void *blood_cl_new(int name, int map)
{
    blood_cl_work *work;

    work = actor_new(4, sizeof(blood_cl_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)blood_cl_act, (actor_routine)blood_cl_die, blood_cl_file);
        if (blood_cl_init(work, map) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}

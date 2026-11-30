// See-through "sfex0236" sprites at the 'p' option's points; no act.
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "prim.h"
#include "chanl.h"
#include "gcl.h"
#include "util.h"

typedef struct {
    actor head;
    dg_prim *prim;
    SVECTOR verts[8];
    char unknown_64[4];
} emitter_work;

extern int GM_CurrentMap;
// In each stage's data:
extern short emitter_rect[4];           // 1000, 1000, 2000, 2000
extern unsigned char emitter_texture[]; // "sfex0236"
extern char emitter_file[];             // "emitter.c"

// tex is not used: the texture is looked up again.
void emitter_set_packs(POLY_FT4 *pack, int n, dg_texture *tex, int shade)
{
    int u;
    int v;
    int w;
    int h;

    tex = text_get(name_code(emitter_texture));
    while (--n >= 0) {
        setPolyFT4(pack);
        setSemiTrans(pack, 1);
        setRGB0(pack, shade, shade, shade);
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
        pack++;
    }
}

void emitter_die(emitter_work *work)
{
    dg_prim *prim;

    prim = work->prim;
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
}

int emitter_parse_vectors(unsigned char *opt, SVECTOR *out)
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

int emitter_init(emitter_work *work, int map, int n)
{
    dg_prim *prim;
    dg_texture *tex;

    GM_CurrentMap = map;
    prim = prim_make(1042, n, 0, work->verts, emitter_rect);
    if (prim) {
        chanl_queue_prim(prim);
        prim->groups = GM_CurrentMap;
    }
    work->prim = prim;
    if (!prim) {
        return -1;
    }
    prim->ot_offset = 1000;
    tex = text_get(name_code(emitter_texture));
    if (!tex) {
        return -1;
    }
    emitter_set_packs((POLY_FT4 *)prim->packs[0], n, tex, 64);
    emitter_set_packs((POLY_FT4 *)prim->packs[1], n, tex, 72);
    return 0;
}

void *emitter_new(int name, int map)
{
    emitter_work *work;
    int n;

    work = actor_new(5, sizeof(emitter_work));
    if (work) {
        actor_set_routines(&work->head, 0, (actor_routine)emitter_die, emitter_file);
        n = emitter_parse_vectors(GCL_GetOption('p'), work->verts);
        if (emitter_init(work, map, n) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}

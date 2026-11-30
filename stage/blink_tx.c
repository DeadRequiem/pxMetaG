// Blinking texture: see-through sprites of the 't' texture (else "sfex0236") at the 'p' option's points, shaded 30
// in one buffer and 36 in the other so they flicker (36 in both with 'n'); no act.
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
} blink_tx_work;

extern int GM_CurrentMap;
// In each stage's data:
extern short blink_tx_rect[4];          // 1000, 1000, 2000, 2000
extern unsigned char blink_tx_texture[]; // "sfex0236"
extern char blink_tx_file[];            // "blink_tx.c"

// n see-through packets of tex, grey by shade.
void blink_tx_polys(POLY_FT4 *pack, int n, dg_texture *tex, int shade)
{
    int u;
    int v;
    int w;
    int h;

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

void blink_tx_die(blink_tx_work *work)
{
    dg_prim *prim;

    prim = work->prim;
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
}

// The script's next vectors into out, while there are any; how many.
int blink_tx_parse_vectors(unsigned char *opt, SVECTOR *out)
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

static __inline__ dg_prim *blink_tx_get_prim(int flags, int n, int chanl, SVECTOR *v, void *extra)
{
    dg_prim *prim;

    prim = prim_make(flags, n, chanl, v, extra);
    if (prim) {
        chanl_queue_prim(prim);
        prim->groups = GM_CurrentMap;
    }
    return prim;
}

int blink_tx_init(blink_tx_work *work, int map, int n)
{
    dg_prim *prim;
    dg_texture *tex;
    unsigned char *opt;

    GM_CurrentMap = map;
    prim = blink_tx_get_prim(1042, n, 0, work->verts, blink_tx_rect);
    work->prim = prim;
    if (!prim) {
        return -1;
    }
    prim->ot_offset = 1000;
    if ((opt = GCL_GetOption('t'))) {
        tex = text_get(parse_int(opt));
    } else {
        tex = text_get(name_code(blink_tx_texture));
    }
    if (!tex) {
        return -1;
    }
    if (GCL_GetOption('n')) {
        blink_tx_polys((POLY_FT4 *)prim->packs[0], n, tex, 36);
        blink_tx_polys((POLY_FT4 *)prim->packs[1], n, tex, 36);
    } else {
        blink_tx_polys((POLY_FT4 *)prim->packs[0], n, tex, 30);
        blink_tx_polys((POLY_FT4 *)prim->packs[1], n, tex, 36);
    }
    return 0;
}

void *blink_tx_new(int name, int map)
{
    blink_tx_work *work;

    work = actor_new(5, sizeof(blink_tx_work));
    if (work) {
        actor_set_routines(&work->head, 0, (actor_routine)blink_tx_die, blink_tx_file);
        if (blink_tx_init(work, map, blink_tx_parse_vectors(GCL_GetOption('p'), work->verts)) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}

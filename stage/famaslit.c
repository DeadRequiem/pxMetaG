// FAMAS muzzle flash: an additive "famas_l" sprite kept at the given matrix.
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "prim.h"
#include "chanl.h"
#include "util.h"

typedef struct {
    actor head;
    int map;
    dg_prim *prim;
    MATRIX *follow;
} famaslit_work;

extern int GM_CurrentMap;
// In each stage's data:
extern SVECTOR famaslit_vert;           // 0, -400, 60
extern short famaslit_rect[4];          // 40, 40, 80, 80
extern unsigned char famaslit_texture[];    // "famas_l"
extern char famaslit_file[];            // "famaslit.c"

// Both buffers' packets: n 0 or 1.
#define PACK(n) ((POLY_FT4 *)work->prim->packs[0] + (n))

void famaslit_act(famaslit_work *work);
void famaslit_die(famaslit_work *work);

void *famaslit_new(MATRIX *follow)
{
    dg_texture *tex;
    famaslit_work *work;
    dg_prim *prim;

    tex = text_get(name_code(famaslit_texture));
    if (!tex) {
        return 0;
    }
    work = actor_new(5, sizeof(famaslit_work));
    if (!work) {
        return 0;
    }
    actor_set_routines(&work->head, (actor_routine)famaslit_act, (actor_routine)famaslit_die, famaslit_file);
    work->follow = follow;
    work->map = GM_CurrentMap;
    prim = prim_make(1042, 1, 0, &famaslit_vert, famaslit_rect);
    if (prim) {
        chanl_queue_prim(prim);
        prim->groups = GM_CurrentMap;
    }
    work->prim = prim;
    prim->groups = 0;
    work->prim->ot_offset = 400;
    {
        int u, v, w, h;

        u = tex->u;
        w = tex->w;
        v = tex->v;
        h = tex->h;
        PACK(0)->u0 = u;
        PACK(0)->v0 = v;
        PACK(0)->u1 = u + w;
        PACK(0)->v1 = v;
        PACK(0)->u2 = u;
        PACK(0)->v2 = v + h;
        PACK(0)->u3 = u + w;
        PACK(0)->v3 = v + h;
        PACK(0)->tpage = tex->tpage;
        PACK(0)->clut = tex->clut;
    }
    {
        int u, v, w, h;

        u = tex->u;
        w = tex->w;
        v = tex->v;
        h = tex->h;
        PACK(1)->u0 = u;
        PACK(1)->v0 = v;
        PACK(1)->u1 = u + w;
        PACK(1)->v1 = v;
        PACK(1)->u2 = u;
        PACK(1)->v2 = v + h;
        PACK(1)->u3 = u + w;
        PACK(1)->v3 = v + h;
        PACK(1)->tpage = tex->tpage;
        PACK(1)->clut = tex->clut;
    }
    PACK(0)->tpage &= ~0x60;
    PACK(1)->tpage &= ~0x60;
    PACK(0)->tpage |= 0x20;
    PACK(1)->tpage |= 0x20;
    setPolyFT4(PACK(0));
    setPolyFT4(PACK(1));
    setRGB0(PACK(0), 250, 250, 250);
    setRGB0(PACK(1), 200, 200, 200);
    setSemiTrans(PACK(0), 1);
    setSemiTrans(PACK(1), 1);
    return work;
}

void famaslit_act(famaslit_work *work)
{
    work->prim->world = *work->follow;
    work->prim->flags &= ~0x100;
}

void famaslit_die(famaslit_work *work)
{
    dg_prim *prim;

    prim = work->prim;
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
}

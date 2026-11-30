// FAMAS glow: an additive "famas_l" sprite at a matrix it follows, drawn while its switch is set.
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "chanl.h"
#include "prim.h"
#include "control.h"
#include "util.h"

typedef struct {
    actor head;
    dg_prim *prim;
    MATRIX *follow;
    int on;
} glight_work;

// In each stage's data:
extern SVECTOR glight_vert;                 // 0, -400, 60
extern RECT glight_rect;                    // 40, 40, 80, 80
extern unsigned char glight_texture[];      // "famas_l"
extern char glight_file[];                  // "glight.c"

static __inline__ dg_prim *glight_get_prim(int flags, int n, int chanl, SVECTOR *v, void *extra)
{
    dg_prim *prim;

    prim = prim_make(flags, n, chanl, v, extra);
    if (prim) {
        chanl_queue_prim(prim);
        prim->groups = GM_CurrentMap;
    }
    return prim;
}

void glight_act(glight_work *work)
{
    work->prim->world = *work->follow;
    if (work->on) {
        work->prim->flags &= ~0x100;
    } else {
        work->prim->flags |= 0x100;
    }
}

void glight_die(glight_work *work)
{
    dg_prim *prim;

    prim = work->prim;
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
}

void glight_init_pack(POLY_FT4 *pack, dg_texture *tex, int shade)
{
    int u;
    int v;
    int w;
    int h;

    setPolyFT4(pack);
    setRGB0(pack, shade, shade, shade);
    setSemiTrans(pack, 1);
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
    pack->tpage = (pack->tpage & ~0x60) | 0x20;
}

// *on, if given, gets the switch's address.
int glight_init(glight_work *work, MATRIX *follow, int **on)
{
    dg_prim *prim;
    dg_texture *tex;

    work->follow = follow;
    prim = glight_get_prim(1042, 1, 0, &glight_vert, &glight_rect);
    work->prim = prim;
    if (!prim) {
        return -1;
    }
    if (on) {
        *on = &work->on;
    }
    work->on = 1;
    work->prim->groups = 0;
    work->prim->ot_offset = 200;
    tex = text_get(name_code(glight_texture));
    if (!tex) {
        return -1;
    }
    glight_init_pack((POLY_FT4 *)work->prim->packs[0], tex, 250);
    glight_init_pack((POLY_FT4 *)work->prim->packs[1], tex, 200);
    return 0;
}

void *glight_new(MATRIX *follow, int **on)
{
    glight_work *work;

    work = actor_new(5, sizeof(glight_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)glight_act, (actor_routine)glight_die, glight_file);
        if (glight_init(work, follow, on) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}

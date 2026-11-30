// Twinkle: an additive "kirari" sprite at a matrix it follows, stepping through the texture's three frames over 6
// frames.
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "chanl.h"
#include "prim.h"
#include "control.h"
#include "util.h"

typedef struct {
    actor head;
    SVECTOR pos;                        // not read in this file
    dg_prim *prim;
    MATRIX *follow;
    RECT rect;
    int time;
    dg_texture *tex;
} eyeflash_work;

extern int gv_buffer;
// In each stage's data:
extern RECT eyeflash_rect;                  // 175, 100, 350, 200
extern SVECTOR eyeflash_vert;               // 0, 80, 50
extern unsigned char eyeflash_texture[];    // "kirari"
extern char eyeflash_file[];                // "eyeflash.c"

static __inline__ dg_prim *eyeflash_get_prim(int flags, int n, int chanl, SVECTOR *v, void *extra)
{
    dg_prim *prim;

    prim = prim_make(flags, n, chanl, v, extra);
    if (prim) {
        chanl_queue_prim(prim);
        prim->groups = GM_CurrentMap;
    }
    return prim;
}

// The first of the texture's three frames, grey 100, see-through.
void eyeflash_init_pack(POLY_FT4 *pack, dg_texture *tex)
{
    int u;
    int v;
    int w;
    int h;

    setPolyFT4(pack);
    setRGB0(pack, 100, 100, 100);
    setSemiTrans(pack, 1);
    u = tex->u;
    w = tex->w;
    pack->u0 = pack->u2 = u;
    pack->u1 = pack->u3 = u + (w + 1) / 3 - 1;
    v = tex->v;
    h = tex->h;
    pack->v0 = pack->v1 = v;
    pack->v2 = pack->v3 = h + v;
    pack->tpage = tex->tpage;
    pack->clut = tex->clut;
}

// This buffer's packet at the frame for the time left, added to the screen.
void eyeflash_frame(eyeflash_work *work)
{
    POLY_FT4 *pack;
    dg_texture *tex;
    int f;
    int u;
    int v;
    int w;
    int h;

    f = 5 - work->time;
    if (f >= 3) {
        f -= 3;
    }
    tex = work->tex;
    pack = (POLY_FT4 *)work->prim->packs[gv_buffer];
    u = tex->u;
    w = tex->w;
    pack->u0 = pack->u2 = u + (w + 1) * f / 3;
    pack->u1 = pack->u3 = u + (w + 1) * (f + 1) / 3 - 1;
    v = tex->v;
    h = tex->h;
    pack->v0 = pack->v1 = v;
    pack->v2 = pack->v3 = h + v;
    pack->tpage = tex->tpage;
    pack->clut = tex->clut;
    pack->tpage = (pack->tpage & ~0x60) | 0x20;
}

void eyeflash_act(eyeflash_work *work)
{
    if (--work->time == 0) {
        GV_DestroyActor(&work->head);
    }
    work->prim->world = *work->follow;
    eyeflash_frame(work);
}

void eyeflash_die(eyeflash_work *work)
{
    dg_prim *prim;

    prim = work->prim;
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
}

int eyeflash_init(eyeflash_work *work, int unused)
{
    RECT rect;
    dg_prim *prim;
    dg_texture *tex;

    rect = eyeflash_rect;
    work->rect = rect;
    prim = eyeflash_get_prim(1042, 1, 0, &eyeflash_vert, &work->rect);
    work->prim = prim;
    if (!prim) {
        return -1;
    }
    prim->ot_offset = 1000;
    tex = text_get(name_code(eyeflash_texture));
    work->tex = tex;
    if (!tex) {
        return -1;
    }
    eyeflash_init_pack((POLY_FT4 *)prim->packs[0], tex);
    eyeflash_init_pack((POLY_FT4 *)prim->packs[1], tex);
    return 0;
}

// pos, raised by dy, is kept but not read in this file.
void *eyeflash_new(MATRIX *follow, SVECTOR *pos, int unused, int dy)
{
    eyeflash_work *work;

    work = actor_new(5, sizeof(eyeflash_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)eyeflash_act, (actor_routine)eyeflash_die, eyeflash_file);
        work->pos = *pos;
        work->time = 6;
        work->follow = follow;
        work->pos.vy += dy;
        if (eyeflash_init(work, unused) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}

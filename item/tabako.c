// The cigarettes (0x800640AC-0x80064540): the cigarette's model on the player, its lit tip a primitive; smoke now
// and then while tabako_smoke is 1, and a point of life every 64 frames.

#include "sdk.h"
#include "actor.h"
#include "control.h"
#include "object.h"
#include "dg.h"
#include "prim.h"
#include "chanl.h"
#include "geom.h"
#include "gvd.h"
#include "gamed.h"
#include "gcl.h"
#include "util.h"
#include "anime.h"

typedef struct {
    actor head;
    gm_object obj;                      // the cigarette
    control *ctrl;
    gm_object *body;
    int part;
    dg_prim *prim;                      // its tip
    SVECTOR pos;                        // the tip's place on the cigarette
    RECT rect;                          // the tip's size
} tabako_work;

int tabako_smoke = 0;                   // set by the player's script event 0x8012; 1 lets the smoke show

extern int GM_GameStatus;               // gamed.c's

// prim_make, the primitive queued in its channel and shown in the current maps.
static __inline__ dg_prim *tabako_get_prim(int flags, int n, int chanl, SVECTOR *v, void *extra)
{
    dg_prim *prim;

    prim = prim_make(flags, n, chanl, v, extra);
    if (prim) {
        chanl_queue_prim(prim);
        prim->groups = GM_CurrentMap;
    }
    return prim;
}

void tabako_act(tabako_work *work)
{
    SVECTOR pos;
    MATRIX m;

    GM_CurrentMap = work->ctrl->map->bits;
    object_act(&work->obj);
    if (work->body->objs->flags & 0x80) {
        work->obj.objs->flags |= 0x80;
        work->prim->flags |= 0x100;
    } else {
        work->obj.objs->flags &= ~0x80;
        work->prim->flags &= ~0x100;
        geom_set_matrix(&work->prim->world);
        geom_move(&work->pos);
        ReadRotMatrix(&m);
        pos.vx = m.t[0];
        pos.vy = m.t[1];
        pos.vz = m.t[2];
        if (gv_frame_count % 150 > 120 && tabako_smoke == 1 && !(gamed_flags & 0x10)) {
            anime_cigarette_smoke(&pos);
        }
    }
    if (!(gv_frame_count & 63) && var_link[11] >= 2) {
        var_link[11]--;
        GM_GameStatus |= 0x2000000;
    }
}

void tabako_die(tabako_work *work)
{
    dg_prim *prim;

    GM_FreeObject(&work->obj);
    prim = work->prim;
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
}

int tabako_init(tabako_work *work, gm_object *body, int part)
{
    gm_object *obj;
    dg_prim *prim;
    dg_texture *tex;
    POLY_FT4 *pack;
    int i;
    int u;
    int v;
    int w;
    int h;

    obj = &work->obj;
    object_init(obj, name_code("cigar"), 109, 0);
    if (!work->obj.objs) {
        return -1;
    }
    GM_ConfigObjectRoot(obj, body, part);
    work->rect.x = work->rect.y = 6;
    work->rect.w = work->rect.h = 12;
    prim = tabako_get_prim(1042, 1, 0, &work->pos, &work->rect);
    work->prim = prim;
    if (!prim) {
        return -1;
    }
    work->pos.vx = 37;
    work->pos.vy = -55;
    work->pos.vz = 140;
    prim->ot_offset = 250;
    tex = text_get(name_code("rcm_l"));
    for (i = 0; i < 2; i++) {
        pack = (POLY_FT4 *)prim->packs[i];
        *(unsigned long *)&pack->r0 = 0x808080;
        setlen(pack, 9);
        setcode(pack, 0x2E);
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
    }
    work->prim->follow = work->obj.objs->follow;
    return 0;
}

// Level 6. Item 0 of the items' table.
void *tabako_new(control *ctrl, gm_object *body, int part)
{
    tabako_work *work;

    work = actor_new(6, sizeof(tabako_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)tabako_act, (actor_routine)tabako_die, "tabako.c");
        if (tabako_init(work, body, part) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        work->ctrl = ctrl;
        work->body = body;
        work->part = part;
    }
    return work;
}

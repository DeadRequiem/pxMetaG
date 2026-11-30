// The stun grenade's lens flare for the demos (demo number 59), as stngrnd.c's: eight sprites of "refrection6" on
// the line from the place on the screen through the centre, for 15 frames, with the effects and screen flash.
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "chanl.h"
#include "prim.h"
#include "text.h"
#include "control.h"
#include "util.h"
#include "stgfd_io.h"
#include "clutfx.h"

typedef struct {
    actor head;
    int map;
    dg_prim *prims[8];
    RECT rects[8];                      // each sprite's offset (half its size) and size
    SVECTOR points[8];                  // on the screen
    int speeds[8];                      // how far in, in sixteenths of the place's offset from the centre
    int time;                           // frames left
    SVECTOR pos;
} inverlt_work;

// In each stage's data:
extern char inverlt_file[];             // "inverlt.c"
extern unsigned char inverlt_texture[]; // "refrection6"

void stngrnd_flash_1(SVECTOR *pos);
void stngrnd_flash_2(SVECTOR *pos);

void inverlt_act(inverlt_work *work);
void inverlt_die(inverlt_work *work);
void inverlt_place(inverlt_work *work, int i, DVECTOR *at);

// Sprite i's packet for buffer n.
#define INVERLT_PACK(work, i, n) (&((POLY_FT4 *)(work)->prims[i]->packs[0])[n])

static __inline__ dg_prim *inverlt_get_prim(int flags, int n, int chanl, SVECTOR *v, void *extra)
{
    dg_prim *prim;

    prim = prim_make(flags, n, chanl, v, extra);
    if (prim) {
        chanl_queue_prim(prim);
        prim->groups = GM_CurrentMap;
    }
    return prim;
}

// Made by the demo player (event 56) at a place. Unlike stngrnd_init it checks neither its prims nor the texture.
void *inverlt_new(SVECTOR *pos)
{
    inverlt_work *work;
    short sizes[8][2];
    DVECTOR at;
    long p, flag;
    dg_texture *tex;
    dg_prim *prim;
    int i;

    work = actor_new(5, sizeof(inverlt_work));
    if (!work) {
        return 0;
    }
    actor_set_routines(&work->head, (actor_routine)inverlt_act, (actor_routine)inverlt_die, inverlt_file);
    work->time = 15;
    work->map = GM_CurrentMap;
    work->pos = *pos;
    sizes[0][0] = 8;
    sizes[0][1] = 8;
    sizes[1][0] = 34;
    sizes[1][1] = 11;
    sizes[2][0] = 6;
    sizes[2][1] = 20;
    sizes[3][0] = 25;
    sizes[3][1] = 33;
    sizes[4][0] = 12;
    sizes[4][1] = 37;
    sizes[5][0] = 70;
    sizes[5][1] = 50;
    sizes[6][0] = 11;
    sizes[6][1] = -7;
    sizes[7][0] = 50;
    sizes[7][1] = -9;
    SetRotMatrix(&chanl_channels[1].view);
    SetTransMatrix(&chanl_channels[1].view);
    RotTransPers(&work->pos, (long *)&at, &p, &flag);
    tex = text_get(name_code(inverlt_texture));
    for (i = 0; i < 8; i++) {
        work->rects[i].x = sizes[i][0] / 2;
        work->rects[i].y = sizes[i][0] / 2;
        work->rects[i].w = sizes[i][0];
        work->rects[i].h = sizes[i][0];
        work->speeds[i] = sizes[i][1];
        inverlt_place(work, i, &at);
        prim = inverlt_get_prim(1554, 1, 0, &work->points[i], &work->rects[i]);
        work->prims[i] = prim;
        prim->ot_offset = 320;          // used even when prim_make failed (open-items.md)
        setPolyFT4(INVERLT_PACK(work, i, 0));
        setPolyFT4(INVERLT_PACK(work, i, 1));
        INVERLT_PACK(work, i, 0)->r0 = 30;
        INVERLT_PACK(work, i, 0)->g0 = 30;
        INVERLT_PACK(work, i, 0)->b0 = 30;
        INVERLT_PACK(work, i, 1)->r0 = 25;
        INVERLT_PACK(work, i, 1)->g0 = 25;
        INVERLT_PACK(work, i, 1)->b0 = 25;
        {
            int u, w, v, h;

            u = tex->u;
            w = tex->w;
            v = tex->v;
            h = tex->h;
            INVERLT_PACK(work, i, 0)->u0 = u;
            INVERLT_PACK(work, i, 0)->v0 = v;
            INVERLT_PACK(work, i, 0)->u1 = u + w;
            INVERLT_PACK(work, i, 0)->v1 = v;
            INVERLT_PACK(work, i, 0)->u2 = u;
            INVERLT_PACK(work, i, 0)->v2 = v + h;
            INVERLT_PACK(work, i, 0)->u3 = u + w;
            INVERLT_PACK(work, i, 0)->v3 = v + h;
            INVERLT_PACK(work, i, 0)->tpage = tex->tpage;
            INVERLT_PACK(work, i, 0)->clut = tex->clut;
        }
        {
            int u, w, v, h;

            u = tex->u;
            w = tex->w;
            v = tex->v;
            h = tex->h;
            INVERLT_PACK(work, i, 1)->u0 = u;
            INVERLT_PACK(work, i, 1)->v0 = v;
            INVERLT_PACK(work, i, 1)->u1 = u + w;
            INVERLT_PACK(work, i, 1)->v1 = v;
            INVERLT_PACK(work, i, 1)->u2 = u;
            INVERLT_PACK(work, i, 1)->v2 = v + h;
            INVERLT_PACK(work, i, 1)->u3 = u + w;
            INVERLT_PACK(work, i, 1)->v3 = v + h;
            INVERLT_PACK(work, i, 1)->tpage = tex->tpage;
            INVERLT_PACK(work, i, 1)->clut = tex->clut;
        }
        setSemiTrans(INVERLT_PACK(work, i, 0), 1);
        setSemiTrans(INVERLT_PACK(work, i, 1), 1);
    }
    return work;
}

// The effects, the screen's flash (stgfd_new) and the white flash at the first frame, the flash off at the
// second; the sprites placed again each frame, 15 in all.
void inverlt_act(inverlt_work *work)
{
    DVECTOR at;
    long p, flag;
    int i;

    if (work->time <= 0) {
        GV_DestroyActor(&work->head);
        return;
    }
    GM_CurrentMap = work->map;
    if (work->time == 15) {
        stngrnd_flash_1(&work->pos);
        stngrnd_flash_2(&work->pos);
        stgfd_new();
        clutfx_flash_on();
    }
    if (work->time == 14) {
        clutfx_flash_off();
    }
    SetRotMatrix(&chanl_channels[1].view);
    SetTransMatrix(&chanl_channels[1].view);
    RotTransPers(&work->pos, (long *)&at, &p, &flag);
    for (i = 0; i < 8; i++) {
        inverlt_place(work, i, &at);
    }
    work->time--;
}

void inverlt_die(inverlt_work *work)
{
    dg_prim *prim;
    int i;

    for (i = 0; i < 8; i++) {
        prim = work->prims[i];
        if (prim) {
            chanl_dequeue_prim(prim);
            prim_free(prim);
        }
    }
}

// Sprite i on the line from the place on the screen (the GTE's origin is the screen's centre) through the
// centre, speeds[i] sixteenths of the way in.
void inverlt_place(inverlt_work *work, int i, DVECTOR *at)
{
    work->points[i].vx = at->vx - at->vx * work->speeds[i] / 16;
    work->points[i].vy = at->vy - at->vy * work->speeds[i] / 16;
    work->points[i].vz = 320;
}

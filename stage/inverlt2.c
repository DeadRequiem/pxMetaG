// Lens flare for the demos (demo number 63): eight sprites of "refrection6" placed from a light's place on the
// screen, closing on it until its peak (the screen's flash), then passing it; then a fade.
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "chanl.h"
#include "prim.h"
#include "text.h"
#include "control.h"
#include "util.h"
#include "clutfx.h"

typedef struct {
    actor head;
    int map;
    dg_prim *prims[8];
    RECT rects[8];                      // each sprite's place (as an offset) and size
    SVECTOR verts[8];
    int r;
    int g;
    int b;
    int time;                           // frames left
    int total;
    int rise;                           // frames to the peak
    int fade_at;                        // frames from the start to the fade
    SVECTOR pos;
    int flash;                          // 1 while the screen's flash is on, 2 after
} inverlt2_work;

// In each stage's data:
extern char inverlt2_file[];            // "inverlt2.c"
extern unsigned char inverlt2_texture[];        // "refrection6"

void stngrnd_flash_1(SVECTOR *pos);
void stngrnd_flash_2(SVECTOR *pos);

void inverlt2_act(inverlt2_work *work);
void inverlt2_die(inverlt2_work *work);
void inverlt2_place(inverlt2_work *work, int f);

// Sprite i's packet for buffer n.
#define INVERLT2_PACK(work, i, n) (&((POLY_FT4 *)(work)->prims[i]->packs[0])[n])

static __inline__ dg_prim *inverlt2_get_prim(int flags, int n, int chanl, SVECTOR *v, void *extra)
{
    dg_prim *prim;

    prim = prim_make(flags, n, chanl, v, extra);
    if (prim) {
        chanl_queue_prim(prim);
        prim->groups = GM_CurrentMap;
    }
    return prim;
}

// Made by the demo player (event 59): the times in frames, the colour, and the sprites' two sizes.
void *inverlt2_new(SVECTOR *pos, int time, int rise, int fade_at, int r, int g, int b, int size, int size2)
{
    inverlt2_work *work;
    dg_texture *tex;
    dg_prim *prim;
    int i;

    work = actor_new(5, sizeof(inverlt2_work));
    if (!work) {
        return 0;
    }
    actor_set_routines(&work->head, (actor_routine)inverlt2_act, (actor_routine)inverlt2_die, inverlt2_file);
    work->r = r;
    work->g = g;
    work->b = b;
    work->time = time;
    work->total = time;
    work->rise = rise;
    work->fade_at = fade_at;
    work->map = GM_CurrentMap;
    work->pos = *pos;
    if (work->r < 5) {
        work->r = 5;
    }
    if (work->g < 5) {
        work->g = 5;
    }
    if (work->b < 5) {
        work->b = 5;
    }
    if (work->rise <= 0) {
        work->rise = 1;
    }
    work->rects[0].w = size / 6;
    work->rects[0].h = size / 6;
    work->rects[1].w = size / 3;
    work->rects[1].h = size / 3;
    work->rects[2].w = size / 2;
    work->rects[2].h = size / 2;
    work->rects[3].w = size * 4 / 6;
    work->rects[3].h = size * 4 / 6;
    work->rects[4].w = size * 5 / 6;
    work->rects[4].h = size * 5 / 6;
    work->rects[5].w = size;
    work->rects[5].h = size;
    work->rects[6].w = size2 / 2;
    work->rects[6].h = size2 / 2;
    work->rects[7].w = size2;
    work->rects[7].h = size2;
    work->verts[0].vz = 320;
    work->verts[1].vz = 320;
    work->verts[2].vz = 320;
    work->verts[3].vz = 320;
    work->verts[4].vz = 320;
    work->verts[5].vz = 320;
    work->verts[6].vz = 320;
    work->verts[7].vz = 320;
    inverlt2_place(work, 100);
    tex = text_get(name_code(inverlt2_texture));
    for (i = 0; i < 8; i++) {
        prim = inverlt2_get_prim(1554, 1, 0, &work->verts[i], &work->rects[i]);
        work->prims[i] = prim;
        prim->ot_offset = 320;          // used even when prim_make failed (open-items.md)
        setPolyFT4(INVERLT2_PACK(work, i, 0));
        setPolyFT4(INVERLT2_PACK(work, i, 1));
        INVERLT2_PACK(work, i, 0)->r0 = work->r;
        INVERLT2_PACK(work, i, 0)->g0 = work->g;
        INVERLT2_PACK(work, i, 0)->b0 = work->b;
        INVERLT2_PACK(work, i, 1)->r0 = work->r - 5;
        INVERLT2_PACK(work, i, 1)->g0 = work->g - 5;
        INVERLT2_PACK(work, i, 1)->b0 = work->b - 5;
        {
            int u, w, v, h;

            u = tex->u;
            w = tex->w;
            v = tex->v;
            h = tex->h;
            INVERLT2_PACK(work, i, 0)->u0 = u;
            INVERLT2_PACK(work, i, 0)->v0 = v;
            INVERLT2_PACK(work, i, 0)->u1 = u + w;
            INVERLT2_PACK(work, i, 0)->v1 = v;
            INVERLT2_PACK(work, i, 0)->u2 = u;
            INVERLT2_PACK(work, i, 0)->v2 = v + h;
            INVERLT2_PACK(work, i, 0)->u3 = u + w;
            INVERLT2_PACK(work, i, 0)->v3 = v + h;
            INVERLT2_PACK(work, i, 0)->tpage = tex->tpage;
            INVERLT2_PACK(work, i, 0)->clut = tex->clut;
        }
        {
            int u, w, v, h;

            u = tex->u;
            w = tex->w;
            v = tex->v;
            h = tex->h;
            INVERLT2_PACK(work, i, 1)->u0 = u;
            INVERLT2_PACK(work, i, 1)->v0 = v;
            INVERLT2_PACK(work, i, 1)->u1 = u + w;
            INVERLT2_PACK(work, i, 1)->v1 = v;
            INVERLT2_PACK(work, i, 1)->u2 = u;
            INVERLT2_PACK(work, i, 1)->v2 = v + h;
            INVERLT2_PACK(work, i, 1)->u3 = u + w;
            INVERLT2_PACK(work, i, 1)->v3 = v + h;
            INVERLT2_PACK(work, i, 1)->tpage = tex->tpage;
            INVERLT2_PACK(work, i, 1)->clut = tex->clut;
        }
        setSemiTrans(INVERLT2_PACK(work, i, 0), 1);
        setSemiTrans(INVERLT2_PACK(work, i, 1), 1);
    }
    return work;
}

void inverlt2_act(inverlt2_work *work)
{
    int elapsed;
    int f;
    int n;
    int r;
    int g;
    int b;
    int i;

    if (work->time <= 0) {
        GV_DestroyActor(&work->head);
        return;
    }
    GM_CurrentMap = work->map;
    elapsed = work->total - work->time;
    f = (work->rise - elapsed) * 100 / work->rise;
    if (f == 0 && work->flash == 0) {
        work->flash = 1;
        stngrnd_flash_1(&work->pos);
        stngrnd_flash_2(&work->pos);
        clutfx_flash_on();
    } else if (work->flash == 1) {
        work->flash = 2;
        clutfx_flash_off();
    }
    inverlt2_place(work, f);
    if (elapsed > work->fade_at) {
        n = work->total - work->fade_at;
        if (n <= 0) {
            f = 0;
        } else {
            f = (work->total - elapsed) * 100 / n;
        }
        r = work->r * f / 100;
        g = work->g * f / 100;
        b = work->b * f / 100;
        if (r < 5) {
            r = 5;
        }
        if (g < 5) {
            g = 5;
        }
        if (b < 5) {
            b = 5;
        }
        for (i = 0; i < 8; i++) {
            INVERLT2_PACK(work, i, 0)->r0 = r;
            INVERLT2_PACK(work, i, 0)->g0 = g;
            INVERLT2_PACK(work, i, 0)->b0 = b;
            INVERLT2_PACK(work, i, 1)->r0 = r - 5;
            INVERLT2_PACK(work, i, 1)->g0 = g - 5;
            INVERLT2_PACK(work, i, 1)->b0 = b - 5;
        }
    }
    work->time--;
}

void inverlt2_die(inverlt2_work *work)
{
    dg_prim *prim;
    int i;

    if (work->flash == 1) {
        clutfx_flash_off();
    }
    for (i = 0; i < 8; i++) {
        prim = work->prims[i];
        if (prim) {
            chanl_dequeue_prim(prim);
            prim_free(prim);
        }
    }
}

// The sprites' places from the light's place on the screen (the GTE's origin is the centre) and an offset of f
// percent (100 at first, 0 at the peak, below after), each sprite a share of it.
void inverlt2_place(inverlt2_work *work, int f)
{
    DVECTOR xy;
    DVECTOR off;
    long p;
    long flag;
    short t;

    SetRotMatrix(&chanl_channels[1].view);
    SetTransMatrix(&chanl_channels[1].view);
    RotTransPers(&work->pos, (long *)&xy, &p, &flag);
    if (xy.vy == 0) {
        off.vx = 0;
    } else {
        t = abs(xy.vx * 112 / xy.vy);
        off.vx = t * f / 100;
    }
    if (xy.vx == 0) {
        off.vy = 0;
    } else {
        t = abs(xy.vy * 160 / xy.vx);
        off.vy = t * f / 100;
    }
    if (xy.vx <= 0) {
        off.vx *= -1;
    }
    if (xy.vy <= 0) {
        off.vy *= -1;
    }
    work->rects[0].x = work->rects[0].w / 2 - xy.vx + off.vx / 6;
    work->rects[0].y = work->rects[0].h / 2 - xy.vy + off.vy / 6;
    work->rects[1].x = work->rects[1].w / 2 - xy.vx + off.vx / 3;
    work->rects[1].y = work->rects[1].h / 2 - xy.vy + off.vy / 3;
    work->rects[2].x = work->rects[2].w / 2 - xy.vx + off.vx / 2;
    work->rects[2].y = work->rects[2].h / 2 - xy.vy + off.vy / 2;
    work->rects[3].x = work->rects[3].w / 2 - xy.vx + off.vx * 4 / 6;
    work->rects[3].y = work->rects[3].h / 2 - xy.vy + off.vy * 4 / 6;
    work->rects[4].x = work->rects[4].w / 2 - xy.vx + off.vx * 5 / 6;
    work->rects[4].y = work->rects[4].h / 2 - xy.vy + off.vy * 5 / 6;
    work->rects[5].x = work->rects[5].w / 2 - xy.vx + off.vx;
    work->rects[5].y = work->rects[5].h / 2 - xy.vy + off.vy;
    off.vx >>= 1;
    off.vy >>= 1;
    work->rects[6].x = work->rects[6].w / 2 - xy.vx + -off.vx / 2;
    work->rects[6].y = work->rects[6].h / 2 - xy.vy + -off.vy / 2;
    work->rects[7].x = work->rects[7].w / 2 - xy.vx - off.vx;
    work->rects[7].y = work->rects[7].h / 2 - xy.vy - off.vy;
}

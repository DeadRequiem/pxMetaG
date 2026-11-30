// Smoke: an animated "smoke" sprite that holds, fades out, waits and fades back in.
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "prim.h"
#include "chanl.h"
#include "gvd.h"
#include "gcl.h"
#include "util.h"

typedef struct {
    actor head;
    dg_prim *prim;
    SVECTOR vert;
    dg_texture *tex;
    int frame;
    int state;                          // 0 hold, 1 fade out, 2 fade in, 5 wait, then next
    int next;
    int time;
} smoke_work;

extern int GM_CurrentMap;
// In each stage's data:
extern unsigned char smoke_texture[];   // "smoke"
extern short smoke_rect[4];             // 500, 1000, 1000, 2000
extern char smoke_file[];               // "smoke.c"

void smoke_die(smoke_work *work);

int smoke_fade_in(smoke_work *work)
{
    POLY_FT4 *p;
    int c;

    if (work->time > 128) {
        return 1;
    }
    p = (POLY_FT4 *)work->prim->packs[gv_buffer];
    c = work->time / 2;
    setRGB0(p, c, c, c);
    work->time++;
    return 0;
}

int smoke_fade_out(smoke_work *work)
{
    POLY_FT4 *p;
    int c;

    if (work->time > 128) {
        return 1;
    }
    p = (POLY_FT4 *)work->prim->packs[gv_buffer];
    c = 64 - work->time / 2;
    setRGB0(p, c, c, c);
    work->time++;
    return 0;
}

void smoke_frame(POLY_FT4 *p, dg_texture *tex, smoke_work *work)
{
    int f, col, row;
    int w, h, u, v;

    if (++work->frame >= 59) {
        work->frame = 0;
    }
    f = work->frame / 2;
    col = f & 15;
    row = f / 8;
    row &= 3;
    w = tex->w + 1;
    u = tex->u;
    p->u0 = p->u2 = u + w * col / 8;
    p->u1 = p->u3 = u + w * (col + 1) / 8 - 1;
    h = tex->h + 1;
    v = tex->v;
    p->v0 = p->v1 = v + h * row / 4;
    p->v2 = p->v3 = v + h * (row + 1) / 4 - 1;
    p->tpage = tex->tpage;
    p->clut = tex->clut;
    p->y1 += 100;
    p->tpage = (p->tpage & ~0x60) | 0x20;
}

void smoke_set_pack(POLY_FT4 *p, dg_texture *tex, int c)
{
    dg_texture *t;
    int u, v, w, h;

    tex = text_get(name_code(smoke_texture));
    t = tex;
    setPolyFT4(p);
    setSemiTrans(p, 1);
    setRGB0(p, c, c, c);
    w = t->w;
    u = t->u;
    p->u0 = p->u2 = u;
    p->u1 = p->u3 = u + (w + 1) / 8 - 1;
    h = t->h;
    v = t->v;
    p->v0 = p->v1 = v;
    p->v2 = p->v3 = v + (h + 1) / 4 - 1;
    p->tpage = tex->tpage;
    p->clut = tex->clut;
    p->tpage = (p->tpage & ~0x60) | 0x20;
}

void smoke_step(smoke_work *work)
{
    switch (work->state) {
    case 0:
        if (work->time > 100) {
            work->time = 0;
            work->state = 1;
        }
        work->time++;
        break;
    case 1:
        if (smoke_fade_out(work)) {
            work->time = 30;
            work->next = 2;
            work->state = 5;
        }
        break;
    case 2:
        if (smoke_fade_in(work)) {
            work->time = 0;
            work->state = 0;
        }
        break;
    case 5:
        if (--work->time <= 0) {
            work->time = 0;
            work->state = work->next;
        }
        break;
    }
    smoke_frame((POLY_FT4 *)work->prim->packs[gv_buffer], work->tex, work);
}

void smoke_act(smoke_work *work)
{
    smoke_step(work);
}

void smoke_die(smoke_work *work)
{
    dg_prim *prim;

    prim = work->prim;
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
}

void smoke_read_pos(SVECTOR *out)
{
    parse_vector(parse_next(), (short *)out);
}

int smoke_init(smoke_work *work, int map)
{
    dg_prim *prim;
    dg_texture *tex;

    GM_CurrentMap = map;
    prim = prim_make(1042, 1, 0, &work->vert, smoke_rect);
    if (prim) {
        chanl_queue_prim(prim);
        prim->groups = GM_CurrentMap;
    }
    work->prim = prim;
    if (!prim) {
        return -1;
    }
    tex = text_get(name_code(smoke_texture));
    work->tex = tex;
    if (!tex) {
        return -1;
    }
    smoke_set_pack((POLY_FT4 *)prim->packs[0], tex, 128);
    smoke_set_pack((POLY_FT4 *)prim->packs[1], tex, 128);
    work->frame = rand_below(31);
    work->time = 0;
    work->state = 0;
    return 0;
}

void *smoke_new(int name, int map)
{
    smoke_work *work;

    work = actor_new(5, sizeof(smoke_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)smoke_act, (actor_routine)smoke_die, smoke_file);
        smoke_read_pos(&work->vert);
        if (smoke_init(work, map) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}

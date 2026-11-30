// Fire (a drum's, by the name): flames (up to 16 at once, texture 0x5B68) let out round a matrix's place for the
// given time, then 40 frames more without new ones, and the actor ends. The file ends with its sprites' code.
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "chanl.h"
#include "prim.h"
#include "control.h"
#include "gvd.h"
#include "util.h"
#include "ptsprite.h"
#include "drumfire.h"

typedef struct {
    actor head;
    int map;
    dg_prim *prim;
    dg_texture *tex;
    MATRIX world;
    MATRIX *follow;
    int flags;                          // 1: world follows the matrix each frame
    int time;
    int life;                           // after the time, frames left; a new flame's time
    int timer;                          // to the next flame
    int next;
    SVECTOR pos[16];                    // pad: the flame's size
    short flames[16][4];                // time left, darkness (255 at first), frame; the fourth not used here
} drumfire_work;

// In each stage's data:
extern char drumfire_file[];            // "drumfire.c"

void drumfire_make(drumfire_work *work);
void drumfire_step(drumfire_work *work, int emit);

void drumfire_act(drumfire_work *work)
{
    GM_CurrentMap = work->map;
    if (work->flags & 1) {
        work->world = *work->follow;
    }
    if (work->time > 0) {
        drumfire_step(work, 1);
    } else {
        drumfire_step(work, 0);
        if (work->life == 0) {
            GV_DestroyActor(&work->head);
            return;
        }
        work->life--;
    }
    work->time--;
}

void drumfire_die(drumfire_work *work)
{
    dg_prim *prim;

    prim = work->prim;
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
}

int drumfire_init(drumfire_work *work, MATRIX *follow, int flags, int time)
{
    work->follow = follow;
    work->map = GM_CurrentMap;
    work->world = *follow;
    work->flags = flags;
    work->time = time;
    drumfire_make(work);
    work->life = 40;
    return 0;
}

void *drumfire_new(MATRIX *follow, int flags, int time)
{
    drumfire_work *work;

    work = actor_new(5, sizeof(drumfire_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)drumfire_act, (actor_routine)drumfire_die, drumfire_file);
        if (drumfire_init(work, follow, flags, time) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}

// n see-through (adding a quarter) packets of the texture's first frame of 4 by 4, black.
void drumfire_set_packs(POLY_FT4 *p, dg_texture *tex, int n)
{
    int u, v, w, h;

    while (n--) {
        setPolyFT4(p);
        setSemiTrans(p, 1);
        w = tex->w;
        u = tex->u;
        p->u0 = p->u2 = u;
        p->u1 = p->u3 = u + (w + 1) / 4 - 1;
        h = tex->h;
        v = tex->v;
        p->v0 = p->v1 = v;
        p->v2 = p->v3 = v + (h + 1) / 4 - 1;
        p->tpage = tex->tpage;
        p->clut = tex->clut;
        p->tpage = (p->tpage & ~0x60) | 0x60;
        setRGB0(p, 0, 0, 0);
        p++;
    }
}

void drumfire_make(drumfire_work *work)
{
    dg_texture *tex;
    dg_prim *prim;

    tex = text_get(0x5B68);
    work->tex = tex;
    prim = ptsprite_new(16, work->pos);
    work->prim = prim;
    drumfire_set_packs((POLY_FT4 *)prim->packs[0], tex, 16);
    drumfire_set_packs((POLY_FT4 *)prim->packs[1], tex, 16);
    prim->world = prim_identity;
    prim->ot_offset = 1000;
}

// While emit is set, a flame every 14 frames near the place, size and height 20 x the life left (400 at least). Each
// cycles 16 frames, lit 16 x its time less a darkness halved each frame, and sinks by 10 a frame to size 400.
void drumfire_step(drumfire_work *work, int emit)
{
    POLY_FT4 *p;
    SVECTOR *pos;
    short *f;
    int col;
    int row;
    int w;
    int h;
    int u;
    int v;
    int c;
    int i;

    if (emit) {
        if (work->timer < 0) {
            f = work->flames[work->next];
            f[0] = work->life;
            f[1] = 255;
            f[2] = rand_below(16);
            pos = &work->pos[work->next];
            pos->vx = work->world.t[0] + rand_around(256) / 2;
            pos->vz = work->world.t[2] + rand_around(256) / 2;
            pos->pad = work->life * 20;
            if (pos->pad < 400) {
                pos->pad = 400;
            }
            pos->vy = pos->pad + work->world.t[1];
            work->timer = 12;
            work->next = (work->next + 1) & 15;
        } else {
            work->timer--;
        }
    }
    f = work->flames[0];
    pos = work->pos;
    p = (POLY_FT4 *)work->prim->packs[gv_buffer];
    for (i = 16; i > 0; i--) {
        if (f[0] != 0) {
            col = f[2] & 3;
            row = f[2] / 4;
            w = work->tex->w + 1;
            u = work->tex->u;
            p->u0 = p->u2 = u + w * col / 4;
            p->u1 = p->u3 = u + w * (col + 1) / 4 - 1;
            h = work->tex->h + 1;
            v = work->tex->v;
            p->v0 = p->v1 = v + h * row / 4;
            p->v2 = p->v3 = v + h * (row + 1) / 4 - 1;
            if (++f[2] >= 16) {
                f[2] = 0;
            }
            c = f[0] * 16;
            if (c > 255) {
                c = 255;
            }
            if (f[1] > 0) {
                c -= f[1];
                if (c < 0) {
                    c = 0;
                }
                f[1] /= 2;
            }
            setRGB0(p, c, c, c);
            pos->pad -= 10;
            if (pos->pad < 400) {
                pos->pad = 400;
            }
            if (pos->pad != 400) {
                pos->vy -= 10;
            }
            f[0]--;
        } else {
            pos->pad = 0;
            setRGB0(p, 0, 0, 0);
        }
        pos++;
        f += 4;
        p++;
    }
}

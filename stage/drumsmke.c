// Smoke (a drum's, by the name): puffs (up to 16 at once, texture 0x512D) let out at a point in a matrix's space for
// the given time plus 80 frames, then the actor ends. The file ends with its sprites' set-up and step.
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "chanl.h"
#include "prim.h"
#include "control.h"
#include "gvd.h"
#include "geom.h"
#include "util.h"
#include "ptsprite.h"
#include "drumsmke.h"

typedef struct {
    actor head;
    int map;
    dg_prim *prim;
    dg_texture *tex;
    MATRIX world;
    MATRIX *follow;
    SVECTOR offset;                     // where the puffs start, in world's space
    int flags;                          // 1: world follows the matrix each frame
    int time;
    int life;                           // after the time, frames left; a new puff's time
    int timer;                          // to the next puff
    int next;
    SVECTOR pos[16];                    // pad: the puff's size
    SVECTOR step[16];
    short puffs[16][2];                 // time left, frame
} drumsmke_work;

// In each stage's data:
extern char drumsmke_file[];            // "drumsmke.c"

void drumsmke_make(drumsmke_work *work);
void drumsmke_step(drumsmke_work *work, int emit);

void drumsmke_act(drumsmke_work *work)
{
    GM_CurrentMap = work->map;
    if (work->flags & 1) {
        work->world = *work->follow;
    }
    if (work->time > 0) {
        drumsmke_step(work, 1);
    } else {
        drumsmke_step(work, 1);
        if (work->life == 0) {
            GV_DestroyActor(&work->head);
            return;
        }
        work->life--;
    }
    work->time--;
}

void drumsmke_die(drumsmke_work *work)
{
    dg_prim *prim;

    prim = work->prim;
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
}

int drumsmke_init(drumsmke_work *work, MATRIX *follow, int flags, int time)
{
    work->follow = follow;
    work->map = GM_CurrentMap;
    work->world = *follow;
    work->flags = flags;
    work->time = time;
    drumsmke_make(work);
    work->life = 80;
    return 0;
}

void *drumsmke_new(MATRIX *follow, int flags, int time)
{
    drumsmke_work *work;

    work = actor_new(5, sizeof(drumsmke_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)drumsmke_act, (actor_routine)drumsmke_die, drumsmke_file);
        if (drumsmke_init(work, follow, flags, time) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}

// Not called in these stages (searched: their calls).
void *drumsmke_new_at(MATRIX *follow, SVECTOR *offset, int flags, int time)
{
    drumsmke_work *work;

    work = actor_new(5, sizeof(drumsmke_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)drumsmke_act, (actor_routine)drumsmke_die, drumsmke_file);
        if (drumsmke_init(work, follow, flags, time) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        work->offset = *offset;
    }
    return work;
}

// n see-through packets of the texture's first frame of 4 by 4, black.
void drumsmke_set_packs(POLY_FT4 *p, dg_texture *tex, int n)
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
        p->tpage = (p->tpage & ~0x60) | 0x40;
        setRGB0(p, 0, 0, 0);
        p++;
    }
}

void drumsmke_make(drumsmke_work *work)
{
    dg_texture *tex;
    dg_prim *prim;

    tex = text_get(0x512D);
    work->tex = tex;
    prim = ptsprite_new(16, work->pos);
    work->prim = prim;
    drumsmke_set_packs((POLY_FT4 *)prim->packs[0], tex, 16);
    drumsmke_set_packs((POLY_FT4 *)prim->packs[1], tex, 16);
    prim->world = prim_identity;
    prim->ot_offset = 500;
}

// While emit is set, a puff every 14 frames (its time the life left, size 750, a random frame and step up). Each
// grows by 5 a frame, moves by its step and goes through 30 of the texture's 8 by 4 frames, as light as 2 x its time.
void drumsmke_step(drumsmke_work *work, int emit)
{
    POLY_FT4 *p;
    SVECTOR *pos;
    SVECTOR *step;
    short *puff;
    int col;
    int row;
    int w;
    int h;
    int u;
    int v;
    int c;
    int i;

    p = (POLY_FT4 *)work->prim->packs[gv_buffer];
    puff = work->puffs[0];
    pos = work->pos;
    step = work->step;
    if (emit) {
        if (work->timer < 0) {
            work->puffs[work->next][0] = work->life;
            work->puffs[work->next][1] = rand_below(16);
            geom_set_matrix(&work->world);
            geom_transform(&work->offset, &work->pos[work->next], 1);
            work->pos[work->next].pad = 750;
            work->step[work->next].vx = rand_around(8);
            work->step[work->next].vy = rand_around(8) + 30;
            work->step[work->next].vz = rand_around(8);
            work->timer = 12;
            work->next = (work->next + 1) & 15;
        } else {
            work->timer--;
        }
    }
    for (i = 16; i > 0; i--) {
        if (puff[0] != 0) {
            pos->pad += 5;
            pos->vx += step->vx;
            pos->vy += step->vy;
            pos->vz += step->vz;
            col = puff[1] & 7;
            row = puff[1] / 8;
            w = work->tex->w + 1;
            u = work->tex->u;
            p->u0 = p->u2 = u + w * col / 8;
            p->u1 = p->u3 = u + w * (col + 1) / 8 - 1;
            h = work->tex->h + 1;
            v = work->tex->v;
            p->v0 = p->v1 = v + h * row / 4;
            p->v2 = p->v3 = v + h * (row + 1) / 4 - 1;
            if (++puff[1] >= 30) {
                puff[1] = 0;
            }
            c = puff[0] * 2;
            if (c > 255) {
                c = 255;
            }
            setRGB0(p, c, c, c);
            puff[0]--;
        } else {
            pos->pad = 0;
            setRGB0(p, 0, 0, 0);
        }
        pos++;
        step++;
        puff += 2;
        p++;
    }
}

// Smoke (s17a and s17ar): puffs (up to 16 at once) let out at a point in a matrix's space for the given time plus
// 80 frames; then the actor ends. The file ends with its sprites' set-up and step.
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "chanl.h"
#include "prim.h"
#include "control.h"
#include "geom.h"
#include "gvd.h"
#include "util.h"
#include "ptsprite.h"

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
    int life;
    int timer;                          // to the next puff
    int next;
    SVECTOR pos[16];                    // pad: the puff's size
    SVECTOR step[16];
    short puffs[16][4];                 // time left, frame, fade-in
} mg_smke1_work;

// In each stage's data:
extern char mg_smke1_file[];            // "mg_smke1.c"

void mg_smke1_make(mg_smke1_work *work);
void mg_smke1_step(mg_smke1_work *work, int emit);

void mg_smke1_act(mg_smke1_work *work)
{
    GM_CurrentMap = work->map;
    if (work->flags & 1) {
        work->world = *work->follow;
    }
    if (work->time > 0) {
        mg_smke1_step(work, 1);
    } else {
        mg_smke1_step(work, 1);
        if (work->life == 0) {
            GV_DestroyActor(&work->head);
            return;
        }
        work->life--;
    }
    work->time--;
}

void mg_smke1_die(mg_smke1_work *work)
{
    dg_prim *prim;

    prim = work->prim;
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
}

int mg_smke1_init(mg_smke1_work *work, MATRIX *follow, int flags, int time)
{
    work->follow = follow;
    work->map = GM_CurrentMap;
    work->world = *follow;
    work->flags = flags;
    work->time = time;
    mg_smke1_make(work);
    work->life = 80;
    return 0;
}

// Not called in s17a or s17ar.
void *mg_smke1_new(MATRIX *follow, int flags, int time)
{
    mg_smke1_work *work;

    work = actor_new(5, sizeof(mg_smke1_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)mg_smke1_act, (actor_routine)mg_smke1_die, mg_smke1_file);
        if (mg_smke1_init(work, follow, flags, time) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}

void *mg_smke1_new_at(MATRIX *follow, SVECTOR *offset, int flags, int time)
{
    mg_smke1_work *work;

    work = actor_new(5, sizeof(mg_smke1_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)mg_smke1_act, (actor_routine)mg_smke1_die, mg_smke1_file);
        if (mg_smke1_init(work, follow, flags, time) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        work->offset = *offset;
    }
    return work;
}

// n see-through packets of the texture's first frame of 4 by 4, black.
void mg_smke1_set_packs(POLY_FT4 *p, dg_texture *tex, int n)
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

void mg_smke1_make(mg_smke1_work *work)
{
    dg_texture *tex;
    dg_prim *prim;

    tex = text_get(0x512D);
    work->tex = tex;
    prim = ptsprite_new(16, work->pos);
    work->prim = prim;
    mg_smke1_set_packs((POLY_FT4 *)prim->packs[0], tex, 16);
    mg_smke1_set_packs((POLY_FT4 *)prim->packs[1], tex, 16);
    prim->world = prim_identity;
    prim->ot_offset = 1000;
}

// While emit is set, a puff every 14 frames (size 1300, fading in from 255, random frame and step, 50 up); each
// grows 15 a frame through 30 of the texture's frames, as light as (2 x its life left, at most 255, less fade) / 4.
void mg_smke1_step(mg_smke1_work *work, int emit)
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
            work->puffs[work->next][2] = 255;
            work->puffs[work->next][1] = rand_below(16);
            geom_set_matrix(&work->world);
            geom_transform(&work->offset, &work->pos[work->next], 1);
            work->pos[work->next].pad = 1300;
            work->step[work->next].vx = rand_around(16);
            work->step[work->next].vy = rand_around(16) + 50;
            work->step[work->next].vz = rand_around(16);
            work->timer = 12;
            work->next = (work->next + 1) & 15;
        } else {
            work->timer--;
        }
    }
    for (i = 16; i > 0; i--) {
        if (puff[0] != 0) {
            pos->pad += 15;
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
            if (puff[2] > 0) {
                c -= puff[2];
                if (c < 0) {
                    c = 0;
                }
                puff[2] /= 2;
            }
            c /= 4;
            setRGB0(p, c, c, c);
            puff[0]--;
        } else {
            pos->pad = 0;
            setRGB0(p, 0, 0, 0);
        }
        pos++;
        step++;
        puff += 4;
        p++;
    }
}

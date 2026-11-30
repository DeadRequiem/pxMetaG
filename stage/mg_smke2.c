// Smoke (s17a and s17ar): puffs (16 at once, one a frame) thrown from a point in a matrix's space along a turned
// direction, bouncing on the floor, for the given time plus 13 frames. The file ends with its sprites' code.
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
    MATRIX world;                       // the matrix's, each frame
    MATRIX *follow;
    SVECTOR offset;                     // where the puffs start, in world's space
    SVECTOR dir;                        // their step, likewise
    int unknown_60;
    int time;
    int life;                           // after the time, frames left; a new puff's time
    int timer;                          // to the next puff (-1: every frame)
    int next;
    SVECTOR pos[16];                    // pad: the puff's size
    SVECTOR step[16];                   // pad: its growth a frame
    short puffs[16][4];                 // time left, frame, fade-in
} mg_smke2_work;

extern int GM_CurrentMap;
extern char mg_smke2_file[];            // "mg_smke2.c"

void mg_smke2_make(mg_smke2_work *work);
void mg_smke2_step(mg_smke2_work *work, int emit);

void mg_smke2_act(mg_smke2_work *work)
{
    GM_CurrentMap = work->map;
    work->world = *work->follow;
    if (work->time > 0) {
        mg_smke2_step(work, 1);
    } else {
        mg_smke2_step(work, 0);
        if (work->life == 0) {
            GV_DestroyActor(&work->head);
            return;
        }
        work->life--;
    }
    work->time--;
}

void mg_smke2_die(mg_smke2_work *work)
{
    dg_prim *prim;

    prim = work->prim;
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
}

int mg_smke2_init(mg_smke2_work *work, MATRIX *follow, int time)
{
    work->follow = follow;
    work->map = GM_CurrentMap;
    work->world = *follow;
    work->time = time;
    mg_smke2_make(work);
    work->life = 13;
    return 0;
}

// Smoke at offset in follow's space, thrown along dir, for time frames.
void *mg_smke2_new(MATRIX *follow, SVECTOR *offset, SVECTOR *dir, int time)
{
    mg_smke2_work *work;

    work = actor_new(5, sizeof(mg_smke2_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)mg_smke2_act, (actor_routine)mg_smke2_die, mg_smke2_file);
        if (mg_smke2_init(work, follow, time) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        work->offset = *offset;
        work->dir = *dir;
    }
    return work;
}

// n see-through (adding a quarter) packets of the texture's first frame of 4 by 4, black.
void mg_smke2_set_packs(POLY_FT4 *p, dg_texture *tex, int n)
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

void mg_smke2_make(mg_smke2_work *work)
{
    dg_texture *tex;
    dg_prim *prim;

    tex = text_get(0x512D);
    work->tex = tex;
    prim = ptsprite_new(16, work->pos);
    work->prim = prim;
    mg_smke2_set_packs((POLY_FT4 *)prim->packs[0], tex, 16);
    mg_smke2_set_packs((POLY_FT4 *)prim->packs[1], tex, 16);
    prim->world = prim_identity;
    prim->ot_offset = 1000;
}

// While emit is set, a puff each frame (size 1300, growing 15 a frame, fading in from 255, random frame and step);
// one below the floor bounces up, growing 20 a frame; as light as (64 x its life left, at most 255, less fade) / 4.
void mg_smke2_step(mg_smke2_work *work, int emit)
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
            geom_rotate(&work->dir, &work->step[work->next], 1);
            work->pos[work->next].pad = 1300;
            work->step[work->next].vx += rand_around(32);
            work->step[work->next].vy += rand_around(32);
            work->step[work->next].vz += rand_around(32);
            work->step[work->next].pad = 15;
            work->timer = -1;
            work->next = (work->next + 1) & 15;
        } else {
            work->timer--;
        }
    }
    for (i = 16; i > 0; i--) {
        if (puff[0] != 0) {
            pos->vx += step->vx;
            pos->vy += step->vy;
            pos->vz += step->vz;
            pos->pad += step->pad;
            if (pos->vy < 0) {
                pos->vy = 0;
                step->vy = rand_below(32) + 1;
                step->vx = step->vx / 4 + rand_around(128);
                step->vz = step->vz / 4 + rand_around(128);
                step->pad = 20;
                pos->vx += step->vx;
                pos->vy += step->vy;
                pos->vz += step->vz;
            }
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
            c = puff[0] * 64;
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

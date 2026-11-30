// Strips closing in on a place: 32 additive "rcm_l" strips along random directions out from it, each closing in and
// fading, then starting again; it ends when the word the maker points to turns 1.
#include "sdk.h"
#include "actor.h"
#include "control.h"
#include "dg.h"
#include "prim.h"
#include "chanl.h"
#include "geom.h"
#include "util.h"
#include "sn_in_ef.h"

typedef struct {
    int outer;                          // the outer end's distance from the place
    int inner;                          // the inner end's
} sn_in_ef_len;

typedef struct {
    actor head;
    int unknown_20;
    int unknown_24;                     // the maker's fourth argument
    dg_prim *prim;
    SVECTOR verts[32][4];
    int state[32];                      // 0 waiting, 1 closing in, 2 to start again
    SVECTOR pos;
    SVECTOR rot[32];
    SVECTOR move[32];                   // across the strip (its width); pad: frames left to wait
    sn_in_ef_len len[32];
    int unknown_7B4;
    int size;                           // outer ends start between half of it and all of it
    int *done;
    SVECTOR colour;
} sn_in_ef_work;

extern int gv_buffer;
extern int map_shown;
extern SVECTOR zero_vector;
// In each stage's data:
extern unsigned char sn_in_ef_texture[]; // "rcm_l"
extern char sn_in_ef_file[];            // "sn_in_ef.c"

int sn_in_ef_init_prim(sn_in_ef_work *work, int size);
void sn_in_ef_update(sn_in_ef_work *work);

void sn_in_ef_set_packs(sn_in_ef_work *work, POLY_FT4 *pack, int n, dg_texture *tex)
{
    int u;
    int v;
    int w;
    int h;

    while (--n >= 0) {
        setPolyFT4(pack);
        setSemiTrans(pack, 1);
        setRGB0(pack, 0, 0, 0);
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
        pack->tpage |= 0x20;
        pack++;
    }
}

int sn_in_ef_init_prim(sn_in_ef_work *work, int size)
{
    dg_texture *tex;
    dg_prim *prim;
    SVECTOR step;
    SVECTOR turn;
    SVECTOR *rot;
    SVECTOR *move;
    int *outer;
    int *inner;
    int *state;
    int r;
    int i;

    work->size = size;
    tex = text_get(name_code(sn_in_ef_texture));
    if (!tex) {
        return -1;
    }
    prim = prim_make(18, 32, 0, work->verts[0], 0);
    if (prim) {
        chanl_queue_prim(prim);
        prim->groups = GM_CurrentMap;
    }
    work->prim = prim;
    if (!prim) {
        return -1;
    }
    prim->ot_offset = 0;
    sn_in_ef_set_packs(work, (POLY_FT4 *)prim->packs[0], 32, tex);
    sn_in_ef_set_packs(work, (POLY_FT4 *)prim->packs[1], 32, tex);
    step.vx = 50;
    step.vy = 0;
    step.vz = 0;
    turn.vx = 0;
    turn.vz = 0;
    rot = work->rot;
    move = work->move;
    state = work->state;
    outer = &work->len[0].outer;
    inner = &work->len[0].inner;
    for (i = 0; i < 32; outer += 2, inner += 2, i++, rot++, state++, move++) {
        rot->vx = -rand_below(512);
        rot->vy = rand_below(4096);
        rot->vz = 0;
        *state = 0;
        turn.vy = rot->vy;
        geom_place(&zero_vector, &turn);
        geom_transform(&step, move, 1);
        move->pad = rand_below(32);
        r = rand_below(4096);
        *outer = work->size / 2 + work->size * r / 8192;
        *inner = *outer * 7 / 8;
    }
    return 0;
}

void sn_in_ef_update(sn_in_ef_work *work)
{
    SVECTOR step;
    SVECTOR line[2];
    SVECTOR turn;
    SVECTOR colour;
    POLY_FT4 *pack;
    int i;
    SVECTOR *p0;
    SVECTOR *p1;
    SVECTOR *p2;
    SVECTOR *p3;
    SVECTOR *rot;
    SVECTOR *move;
    int *state;
    int *outer;
    int *inner;
    int r;

    pack = (POLY_FT4 *)work->prim->packs[gv_buffer];
    line[0] = zero_vector;
    line[1] = zero_vector;
    step.vx = 50;
    step.vy = 0;
    step.vz = 0;
    turn.vx = 0;
    turn.vz = 0;
    p0 = &work->verts[0][0];
    p1 = &work->verts[0][1];
    p2 = &work->verts[0][2];
    p3 = &work->verts[0][3];
    state = work->state;
    rot = work->rot;
    outer = &work->len[0].outer;
    inner = &work->len[0].inner;
    move = work->move;
    for (i = 0; i < 32;
         i++, outer += 2, inner += 2, p0 += 4, p1 += 4, p2 += 4, p3 += 4, state++, rot++, move++, pack++) {
        switch (*state) {
        case 0:
            if (--move->pad < 0) {
                pack->r0 = work->colour.vx;
                pack->g0 = work->colour.vy;
                pack->b0 = work->colour.vz;
                *state = 1;
            }
            break;
        case 1:
            line[1].vz = *inner;
            *outer = *outer * 7 / 8 - 10;
            line[0].vz = *outer;
            *inner = *inner * 3 / 4 - 10;
            if (*outer < 0) {
                *outer = 0;
                *state = 2;
            }
            if (*inner < 0) {
                *inner = 0;
            }
            colour.vx = work->colour.vx * *outer / work->size;
            colour.vy = work->colour.vy * *outer / work->size;
            colour.vz = work->colour.vz * *outer / work->size;
            pack->r0 = colour.vx;
            pack->g0 = colour.vy;
            pack->b0 = colour.vz;
            geom_place(&work->pos, rot);
            geom_transform(line, p0, 2);
            *p2 = *p0;
            *p3 = *p1;
            p2->vx += move->vx;
            p2->vy += move->vy;
            p2->vz += move->vz;
            p3->vx += move->vx;
            p3->vy += move->vy;
            p3->vz += move->vz;
            break;
        case 2:
            pack->r0 = 0;
            pack->g0 = 0;
            pack->b0 = 0;
            rot->vx = -rand_below(512);
            rot->vy = rand_below(4096);
            rot->vz = 0;
            *state = 0;
            turn.vy = rot->vy;
            geom_place(&zero_vector, &turn);
            geom_transform(&step, move, 1);
            move->pad = 0;
            r = rand_below(4096);
            *outer = work->size / 2 + work->size * r / 8192;
            *inner = *outer * 7 / 8;
            break;
        }
    }
    if (*work->done == 1) {
        GV_DestroyActor(&work->head);
    }
}

void sn_in_ef_act(sn_in_ef_work *work)
{
    GM_CurrentMap = map_shown;
    work->prim->groups = map_shown;
    sn_in_ef_update(work);
}

void sn_in_ef_die(sn_in_ef_work *work)
{
    dg_prim *prim;

    prim = work->prim;
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
}

int sn_in_ef_init(sn_in_ef_work *work, MATRIX *m, int size, int *done, SVECTOR *colour)
{
    work->unknown_7B4 = 0;
    work->done = done;
    work->pos.vx = m->t[0];
    work->pos.vy = m->t[1];
    work->pos.vz = m->t[2];
    work->colour = *colour;
    if (sn_in_ef_init_prim(work, size) < 0) {
        return -1;
    }
    return 0;
}

void *sn_in_ef_new(MATRIX *m, int size, int *done, int unknown, SVECTOR *colour)
{
    sn_in_ef_work *work;

    work = actor_new(5, sizeof(sn_in_ef_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)sn_in_ef_act, (actor_routine)sn_in_ef_die, sn_in_ef_file);
        work->unknown_24 = unknown;
        if (sn_in_ef_init(work, m, size, done, colour) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}

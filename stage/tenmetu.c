// A blinking lamp (s08b and s08br): an additive "rcm_l" sprite at a matrix it follows, its shade set by *signal (0 a
// slow pulse, above 0 bright, below 0 off); an effect is made at the matrix whenever it has moved far enough.
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "chanl.h"
#include "prim.h"
#include "control.h"
#include "util.h"
#include "glow.h"

#define ABS(x) ((x) < 0 ? -(x) : (x))

typedef struct {
    actor head;
    dg_prim *prim;
    MATRIX *follow;
    RECT rect;
    SVECTOR vert;
    SVECTOR last;                       // the matrix's place when the effect was last made
    short state;                        // 0 rising, 1 falling, 2 flaring, 3 out
    int *signal;
    int shade;
    int time;                           // counted each frame, not read in this file
    dg_texture *tex;
} tenmetu_work;

extern int gv_buffer;
// In each stage's data:
extern RECT tenmetu_rect;                   // 20, 20, 40, 40
extern SVECTOR tenmetu_vert;                // 0, 0, 100
extern unsigned char tenmetu_texture[];     // "rcm_l"
extern char tenmetu_file[];                 // "tenmetu.c"


void tenmetu_rise(tenmetu_work *work)
{
    if (*work->signal > 0) {
        work->state = 2;
    } else if (*work->signal < 0) {
        work->state = 3;
    } else {
        work->shade += 8;
        if (work->shade > 150) {
            work->state = 1;
        }
    }
}

void tenmetu_fall(tenmetu_work *work)
{
    int signal;

    signal = *work->signal;
    if (signal < 0) {
        work->state = 3;
    } else if (work->shade < 160 && signal > 0) {
        work->state = 2;
    } else {
        work->shade -= 4;
        if (work->shade < 50) {
            work->state = 0;
        }
    }
}

void tenmetu_flare(tenmetu_work *work)
{
    if (*work->signal < 0) {
        work->state = 3;
    } else {
        work->shade += 16;
        if (work->shade > 180) {
            work->shade = 180;
            work->state = 1;
        }
    }
}

void tenmetu_out(tenmetu_work *work)
{
    work->shade -= 16;
    if (work->shade < 0) {
        work->shade = 0;
        if (*work->signal >= 0) {
            work->state = 2;
        }
    }
}

void tenmetu_step(tenmetu_work *work)
{
    switch (work->state) {
    case 0:
        tenmetu_rise(work);
        break;
    case 1:
        tenmetu_fall(work);
        break;
    case 2:
        tenmetu_flare(work);
        break;
    case 3:
        tenmetu_out(work);
        break;
    }
}

void tenmetu_shade(tenmetu_work *work)
{
    POLY_FT4 *pack;

    pack = (POLY_FT4 *)work->prim->packs[gv_buffer];
    pack->r0 = work->shade;
    pack->g0 = work->shade;
    pack->b0 = work->shade;
}

// Moved more than 20, 40 or 50 (x, y, z) from the last place: the effect is made at the matrix.
void tenmetu_moved(tenmetu_work *work)
{
    SVECTOR pos;
    int x;
    int y;
    int z;

    pos.vx = x = work->follow->t[0];
    pos.vy = y = work->follow->t[1];
    pos.vz = z = work->follow->t[2];
    if (ABS((short)x - work->last.vx) > 20 || ABS((short)y - work->last.vy) > 40) {
        goto moved;
    }
    if (ABS((short)z - work->last.vz) < 51) {
        return;
    }
moved:
    work->last = pos;
    glow_blink_at_matrix(work->follow);
}

void tenmetu_act(tenmetu_work *work)
{
    tenmetu_step(work);
    tenmetu_shade(work);
    tenmetu_moved(work);
    work->time++;
}

void tenmetu_die(tenmetu_work *work)
{
    dg_prim *prim;

    prim = work->prim;
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
}

void tenmetu_init_pack(POLY_FT4 *pack, dg_texture *tex)
{
    int u;
    int v;
    int w;
    int h;

    setPolyFT4(pack);
    setRGB0(pack, 128, 128, 128);
    setSemiTrans(pack, 1);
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
    pack->tpage = (pack->tpage & ~0x60) | 0x20;
}

static __inline__ dg_prim *tenmetu_get_prim(int flags, int n, int chanl, SVECTOR *v, void *extra)
{
    dg_prim *prim;

    prim = prim_make(flags, n, chanl, v, extra);
    if (prim) {
        chanl_queue_prim(prim);
        prim->groups = GM_CurrentMap;
    }
    return prim;
}

int tenmetu_init(tenmetu_work *work, MATRIX *follow, int *signal)
{
    RECT rect;
    SVECTOR vert;
    dg_prim *prim;
    dg_texture *tex;

    rect = tenmetu_rect;
    vert = tenmetu_vert;
    work->follow = follow;
    work->signal = signal;
    work->rect = rect;
    work->vert = vert;
    prim = tenmetu_get_prim(1042, 1, 0, &work->vert, &work->rect);
    work->prim = prim;
    if (!prim) {
        return -1;
    }
    prim->ot_offset = 250;
    prim->follow = follow;
    tex = text_get(name_code(tenmetu_texture));
    work->tex = tex;
    if (!tex) {
        return -1;
    }
    tenmetu_init_pack((POLY_FT4 *)prim->packs[0], tex);
    tenmetu_init_pack((POLY_FT4 *)prim->packs[1], tex);
    return 0;
}

void *tenmetu_new(MATRIX *follow, int *signal)
{
    tenmetu_work *work;

    work = actor_new(5, sizeof(tenmetu_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)tenmetu_act, (actor_routine)tenmetu_die, tenmetu_file);
        if (tenmetu_init(work, follow, signal) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}

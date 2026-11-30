// Motion blur: each frame the last frame's picture, from the other buffer, drawn back over the screen half
// see-through and shaded 120, with channel 1's bottom cleared to black under the mask bit.
#include "sdk.h"
#include "actor.h"
#include "mem.h"
#include "control.h"

typedef struct {
    TILE tile[2];                       // by buffer
    char unknown_20[0x40 - 0x20];
    DR_STP stp[2];                      // by buffer: channel 1's
    DR_STP stp2[2];                     // by buffer: channel 2's
    SPRT sprt[2][2];                    // the right half, the left; by buffer
    DR_TPAGE tpage[2][2];               // the same
} blurpure_prims;

typedef struct {
    actor head;
    blurpure_prims *prims;
    int started;                        // a frame has been drawn to blur
    int name;                           // -1: no message ends it
} blurpure_work;

extern int gv_buffer;
extern unsigned long *D_800B416C[2];        // chanl_channels[1].ot
extern unsigned long *D_800B4358[2];        // chanl_channels[2].ot
// In each stage's data:
extern char blurpure_file[];                // "blurpure.c"

// Channel 1's bottom: a black tile and the mask bit; channel 2's top: the mask bit.
void blurpure_tile(blurpure_work *work)
{
    unsigned long *ot;
    TILE *tile;
    DR_STP *stp;
    int unused[2];                      // not used; the original's frame has room for it

    ot = D_800B416C[gv_buffer];
    tile = &work->prims->tile[gv_buffer];
    setlen(tile, 3);
    setcode(tile, 0x60);
    tile->x0 = -160;
    tile->y0 = -112;
    tile->w = 320;
    tile->h = 224;
    tile->r0 = 0;
    tile->g0 = 0;
    tile->b0 = 0;
    addPrim(&ot[255], tile);
    stp = &work->prims->stp[gv_buffer];
    SetDrawStp(stp, 1);
    addPrim(&ot[255], stp);
    ot = D_800B4358[gv_buffer];
    stp = &work->prims->stp2[gv_buffer];
    SetDrawStp(stp, 1);
    addPrim(ot, stp);
}

void blurpure_set_sprites(blurpure_work *work)
{
    SPRT *sprt;

    sprt = &work->prims->sprt[0][0];
    sprt->x0 = 0;
    sprt->y0 = -88;
    sprt->w = 160;
    sprt->h = 160;
    sprt->u0 = 32;
    sprt->v0 = 24;
    sprt = &work->prims->sprt[1][0];
    sprt->x0 = -160;
    sprt->y0 = -88;
    sprt->w = 160;
    sprt->h = 160;
    sprt->u0 = 0;
    sprt->v0 = 24;
    sprt = &work->prims->sprt[0][1];
    sprt->x0 = 0;
    sprt->y0 = -88;
    sprt->w = 160;
    sprt->h = 160;
    sprt->u0 = 32;
    sprt->v0 = 24;
    sprt = &work->prims->sprt[1][1];
    sprt->x0 = -160;
    sprt->y0 = -88;
    sprt->w = 160;
    sprt->h = 160;
    sprt->u0 = 0;
    sprt->v0 = 24;
}

// The other buffer's picture as two sprites, each with its texture page, into channel 1.
void blurpure_sprites(blurpure_work *work)
{
    unsigned long *ot;
    SPRT *sprt;
    DR_TPAGE *tpage;

    sprt = &work->prims->sprt[0][gv_buffer];
    ot = D_800B416C[gv_buffer];
    SetSprt(sprt);
    setRGB0(sprt, 120, 120, 120);
    setSemiTrans(sprt, 1);
    addPrim(ot, sprt);
    tpage = &work->prims->tpage[0][gv_buffer];
    SetDrawTPage(tpage, 0, 1, GetTPage(2, 0, (1 - gv_buffer) * 320 + 128, 0));
    addPrim(ot, tpage);
    sprt = &work->prims->sprt[1][gv_buffer];
    SetSprt(sprt);
    setRGB0(sprt, 120, 120, 120);
    setSemiTrans(sprt, 1);
    addPrim(ot, sprt);
    tpage = &work->prims->tpage[1][gv_buffer];
    SetDrawTPage(tpage, 0, 1, GetTPage(2, 0, (1 - gv_buffer) * 320, 0));
    addPrim(ot, tpage);
}

void blurpure_act(blurpure_work *work)
{
    if (work->name != -1 && GM_CheckMessage(work, work->name, 0x3223)) {     // "kill"
        GV_DestroyActor(&work->head);
        return;
    }
    if (work->started) {
        blurpure_sprites(work);
    }
    work->started = 1;
    blurpure_tile(work);
}

void blurpure_die(blurpure_work *work)
{
}

int blurpure_init(blurpure_work *work)
{
    blurpure_prims *prims;

    prims = mem_alloc_area2(sizeof(blurpure_prims));
    work->prims = prims;
    if (!prims) {
        return -1;
    }
    blurpure_set_sprites(work);
    work->started = 0;
    return 0;
}

// Lasts until the stage ends.
void *blurpure_new(void)
{
    blurpure_work *work;

    work = actor_new(7, sizeof(blurpure_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)blurpure_act, (actor_routine)blurpure_die, blurpure_file);
        if (blurpure_init(work) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        work->name = -1;
    }
    return work;
}

// Ended by "kill" to name; nothing calls it.
void *blurpure_new_named(int name)
{
    blurpure_work *work;

    work = actor_new(7, sizeof(blurpure_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)blurpure_act, (actor_routine)blurpure_die, blurpure_file);
        if (blurpure_init(work) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        work->name = name;
    }
    return work;
}

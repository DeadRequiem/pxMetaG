// Graphics start-up + the frame actor: dgd_init sets up display, channels, textures and the graphics file
// loaders; dgd_act runs first each frame (frame pacing and drops, display flip, pads), dgd_redraw at level 8.
#include "sdk.h"
#include "actor.h"
#include "cache.h"
#include "chanl.h"
#include "display.h"
#include "light.h"
#include "pad.h"
#include "text.h"
#include "bound.h"
#include "loader.h"
#include "palette.h"
#include "dgd.h"
#include "mts_new.h"
#include "gamed.h"

void func_8007B988(void);               // clears the word at 0x800A1E78

extern int GM_GameStatus;
extern pad_state *GM_CurrentPadData;

int dgd_vblanks = 2;                    // vblanks per frame: 2 = 30 fps
int dgd_skip = 0;                       // this frame is dropped: not drawn, buffers not flipped
int dgd_skipped = 0;                    // the last frame was
int dgd_due = -1;                       // tick the next frame is due, -1 none

actor dgd_actor;
actor dgd_redraw_actor;
int dgd_draw_waits;                     // dgd_draw_done polls while the GPU was still busy

// GPU watchdog, polled by the task code: after 30 busy polls prints "@", resets the GPU and calls it done.
int dgd_draw_done(void)
{
    if (DrawSync(1) > 0) {
        if (++dgd_draw_waits < 30) {
            return 0;
        }
        printf("@");
        ResetGraph(1);
        dgd_draw_waits = 0;
    }
    return 1;
}

// GM_GameStatus bit 29: one frame per 2 ticks; wait only if the last frame wasn't dropped, drop the next when
// more than 2 ticks behind. Otherwise every frame waits dgd_vblanks.
void dgd_act(actor *a)
{
    pad_state *p, *q;

    dgd_skipped = dgd_skip;
    dgd_draw_waits = 0;
    if (GM_GameStatus & 0x20000000) {
        if (dgd_due == -1) {
            dgd_due = func_8008E644();
            dgd_skip = 0;
        }
        if (!dgd_skip) {
            func_8008C088(dgd_vblanks);
        }
        if (func_8008E644() > dgd_due + 2) {
            dgd_skip = 1;
        } else {
            dgd_skip = 0;
        }
        dgd_due += 2;
    } else {
        func_8008C088(dgd_vblanks);
        dgd_due = -1;
        dgd_skip = 0;
    }
    display_frame();
    pad_read();
    p = pads;
    GM_CurrentPadData = p;
    if (gamed_flags & 0x10000000) {
        q = p + 1;
        if (q->status | pads[1].release) {
            GM_CurrentPadData = q;
        }
    }
}

void dgd_redraw(actor *a)
{
    display_redraw();
}

void dgd_reset(void)
{
    dg_chanl *chanl;

    light_init();
    display_reset();
    dg_shown_groups = 0;
    DG_ReloadPalette();
    func_8007B988();
    chanl_set_bg(0, 0, 0);
    chanl = &chanl_channels[1];
    printf("Object Queue %d\n", chanl->objs);
    printf("Primitive Queue %d\n", chanl->size - chanl->prims);
    chanl->objs = 0;
    chanl->prims = chanl->size;
}

// All but the resident textures.
void dgd_reset_textures(void)
{
    text_clear();
    text_restore_resident();
}

void dgd_init(void)
{
    func_8008BD4C();
    func_8008BE48(dgd_draw_done);
    display_init(0, 0, 320, 240, 320);
    chanl_init_all(320);
    text_clear_resident();
    dgd_reset();
    cache_set_loader('p', DG_LoadInitPcx);
    cache_set_loader('k', loader_init_kmd);
    cache_set_loader('l', DG_LoadInitLit);
    cache_set_loader('n', loader_init_n);
    cache_set_loader('o', loader_init_o);
    cache_set_loader('z', DG_LoadInitKmdar);
    cache_set_loader('i', loader_init_i);
    cache_set_loader('s', loader_init_s);
    actor_add(0, &dgd_actor, 0);
    actor_set_routines(&dgd_actor, dgd_act, 0, "dgd.c");
    actor_add(8, &dgd_redraw_actor, 0);
    actor_set_routines(&dgd_redraw_actor, dgd_redraw, 0, "dgd.c");
}

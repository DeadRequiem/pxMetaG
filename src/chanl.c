// Drawing channels: 3 ordering tables, each with draw envs and a queue (objects from the front, prims from the back).
// Per frame: clear, run the renderers on channel 1, link channels 1 and 2 into channel 0's table, draw.
#include "sdk.h"
#include "mem.h"
#include "error.h"
#include "chanl.h"
#include "bound.h"
#include "subdiv.h"
#include "opack.h"
#include "prim.h"
#include "pose.h"
#include "lit.h"
#include "order.h"
#include "proj.h"
#include "dgd.h"
#include "display.h"

// Run in this order on channel 1 each frame (only the first on a dropped frame).
dg_renderer chanl_renderers[7] = {
    pose_render, bound_render, proj_render, lit_render, prim_render, subdiv_render, order_render,
};

int chanl_stopped = 0;                  // renderers off (chanl_stop_render); chanl_render only records a time
int chanl_buffer_shift;                 // x offset of buffer 1's area, for channels with shift set
unsigned char chanl_bg_r;
unsigned char chanl_bg_g;
unsigned char chanl_bg_b;
short chanl_time_count;
short chanl_draw_end_time;
short chanl_draw_start_time;

unsigned long chanl_ot0[68];
unsigned long chanl_ot1[514];
unsigned long chanl_ot2[4];
void *chanl_queue0[8];
void *chanl_queue1[256];
DR_ENV chanl_end_env[2];
char chanl_render_ot[1024];
dg_chanl chanl_channels[3];
short chanl_times[10];

// DrawSync callback.
void chanl_draw_done(void)
{
    chanl_draw_end_time = GetRCnt(0xF2000001);
}

void chanl_init(dg_chanl *chanl, unsigned long *ot, int bits, void **queue, short size, int link, int shift)
{
    int n;

    n = (1 << bits) + 1;
    chanl->ot[0] = ot;
    chanl->ot[1] = ot + n;
    chanl->objs = 0;
    chanl->queue = queue;
    chanl->bits = bits;
    chanl->refresh = 0;
    chanl->prims = size;
    chanl->size = size;
    chanl->link = link;
    chanl->shift = shift;
}

void chanl_set_env(dg_chanl *chanl, DRAWENV *env, int ends)
{
    DRAWENV e;
    int d;

    e = *env;
    d = 0;
    if (chanl->shift) {
        d = chanl_buffer_shift;
    }
    chanl->clip.x = e.clip.x - e.ofs[0];
    chanl->clip.y = e.clip.y - e.ofs[1];
    chanl->clip.w = e.clip.w;
    chanl->clip.h = e.clip.h;
    SetDrawEnv(&chanl->dr_src[0], &e);
    e.clip.x += d;
    e.ofs[0] += d;
    SetDrawEnv(&chanl->dr_src[1], &e);
    if (ends) {
        e.isbg = 0;
        SetDrawEnv(&chanl_end_env[1], &e);
        e.clip.x -= d;
        e.ofs[0] -= d;
        SetDrawEnv(&chanl_end_env[0], &e);
    }
}

void chanl_apply_env(dg_chanl *chanl, int buffer)
{
    chanl->area = chanl->clip;
    chanl->dr[buffer] = chanl->dr_src[buffer];
}

void chanl_init_all(int shift)
{
    DRAWENV env;
    dg_chanl *chanl;

    DrawSyncCallback(chanl_draw_done);
    chanl = chanl_channels;
    chanl_buffer_shift = shift;
    chanl_init(chanl, chanl_ot0, 5, chanl_queue0, 8, -1, 1);
    chanl_default_env(&env, 0, 0, 320, 224);
    env.isbg = 1;
    chanl_set_env(chanl, &env, 1);
    chanl_apply_env(chanl, 0);
    chanl_apply_env(chanl, 1);
    chanl++;
    chanl_init(chanl, chanl_ot1, 8, chanl_queue1, 256, 16, 1);
    chanl_default_env(&env, 0, 0, 320, 224);
    env.ofs[0] = 160;
    env.ofs[1] = 112;
    chanl_set_env(chanl, &env, 0);
    chanl_apply_env(chanl, 0);
    chanl_apply_env(chanl, 1);
    chanl->dr_end[0] = chanl_end_env[0];
    chanl->dr_end[1] = chanl_end_env[1];
    chanl++;
    chanl_init(chanl, chanl_ot2, 0, 0, 0, 8, 1);
    chanl_default_env(&env, 0, 0, 320, 224);
    chanl_set_env(chanl, &env, 0);
    chanl_apply_env(chanl, 0);
    chanl_apply_env(chanl, 1);
    chanl->dr_end[0] = chanl_end_env[0];
    chanl->dr_end[1] = chanl_end_env[1];
}

// Channel 0's draw env heads the chain chanl_clear links all three tables into.
void chanl_draw(int buffer)
{
    chanl_times[0] = chanl_draw_start_time;
    chanl_draw_start_time = GetRCnt(0xF2000001);
    DrawOTag((unsigned long *)&chanl_channels[0].dr[buffer]);
}

void chanl_clear(int buffer)
{
    DR_ENV *dr, *dr_end;
    dg_chanl *chanl;
    int i, n;
    unsigned long *ot, *end, *head;

    chanl = chanl_channels;
    for (i = 3; i > 0; i--) {
        ot = chanl->ot[buffer];
        n = 1 << chanl->bits;
        end = ot + n;
        ClearOTagR(ot, n + 1);
        if (chanl->refresh > 0) {
            chanl_apply_env(chanl, buffer);
            chanl->refresh--;
        }
        dr = &chanl->dr[buffer];
        dr_end = &chanl->dr_end[buffer];
        setaddr(dr, end);
        setaddr(ot, dr_end);
        if (chanl->link >= 0) {
            head = chanl_channels[0].ot[buffer] + chanl->link;
            setaddr(dr_end, getaddr(head));
            setaddr(head, dr);
        } else {
            termPrim(dr_end);
        }
        chanl++;
    }
}

void chanl_render(int buffer)
{
    short *t;
    int n, count;
    dg_renderer *r;

    t = &chanl_times[1];
    if (chanl_stopped) {
        *t = GetRCnt(0xF2000001);
        chanl_time_count = 2;
        return;
    }
    mem_clear(chanl_render_ot, 1024);
    r = chanl_renderers;
    count = 1;
    if (!dgd_skip) {
        count = 7;
    }
    n = count;
    if (n > 0) {
    again:                              // goto, not for/while: GCC 2.7 counts uses in a loop twice and swaps t and n's registers
        *t++ = GetRCnt(0xF2000001);
        (*r)(&chanl_channels[1], buffer);
        r++;
        n--;
        if (n > 0) goto again;
    }
    *t++ = GetRCnt(0xF2000001);
    chanl_time_count = t - chanl_times;
}

void chanl_change_env(int n, DRAWENV *env)
{
    dg_chanl *chanl;

    chanl = &chanl_channels[n + 1];
    chanl_set_env(chanl, env, 0);
    chanl->refresh = 2;                 // copied in on each buffer's next clear
}

// -1 when the queue is full.
int chanl_queue_obj(dg_obj *obj)
{
    dg_chanl *chanl;
    int i, n;

    i = obj->chanl + 1;
    if (!(i >= 0 && i < 3)) {
        assertion_failed("chanl.c", 459);
    }
    chanl = &chanl_channels[i];
    n = chanl->objs;
    if (n >= chanl->prims) {
        return -1;
    }
    chanl->queue[n++] = obj;
    chanl->objs = n;
    return 0;
}

void chanl_dequeue_obj(dg_obj *obj)
{
    dg_chanl *chanl;
    void **q;
    int i, n, k;

    i = obj->chanl + 1;
    if (!(i >= 0 && i < 3)) {
        assertion_failed("chanl.c", 479);
    }
    chanl = &chanl_channels[i];
    n = chanl->objs;
    q = chanl->queue;
    for (k = n; k > 0; k--) {
        if (*q == obj) {
            goto found;
        }
        q++;
    }
    print_error("dequeued invalid objs %x\n", obj);
    return;
found:
    for (k--; k > 0; k--) {
        q[0] = q[1];
        q++;
    }
    n--;
    chanl->objs = n;
}

// -1 when the queue is full.
int chanl_queue_prim(dg_prim *prim)
{
    dg_chanl *chanl;
    int i, n;

    i = prim->chanl + 1;
    if (!(i >= 0 && i < 3)) {
        assertion_failed("chanl.c", 510);
    }
    chanl = &chanl_channels[i];
    n = chanl->prims;
    if (chanl->objs >= n) {
        return -1;
    }
    n--;
    chanl->queue[n] = prim;
    chanl->prims = n;
    return 0;
}

void chanl_dequeue_prim(dg_prim *prim)
{
    dg_chanl *chanl;
    void **q;
    int i, k, start, size;

    i = prim->chanl + 1;
    if (!(i >= 0 && i < 3)) {
        assertion_failed("chanl.c", 530);
    }
    chanl = &chanl_channels[i];
    start = chanl->prims;
    size = chanl->size;
    q = &chanl->queue[size];
    for (k = size - start; k > 0; k--) {
        q--;
        if (*q == prim) {
            goto found;
        }
    }
    print_error("dequeued invalid prim %x\n", prim);
    return;
found:
    for (k--; k > 0; k--) {
        q[0] = q[-1];
        q--;
    }
    start++;
    chanl->prims = start;
}

void chanl_default_env(DRAWENV *env, int x, int y, int w, int h)
{
    env->clip.x = x;
    env->clip.y = y;
    env->clip.w = w;
    env->ofs[0] = x;
    env->ofs[1] = y;
    env->dtd = 1;
    env->dfe = 0;
    env->tw.x = 0;
    env->tw.y = 0;
    env->tw.w = 0;
    env->tw.h = 0;
    env->r0 = 0;
    env->g0 = 0;
    env->b0 = 0;
    env->tpage = 0;
    env->isbg = 0;
    env->clip.h = h;
}

// Also frees the packets of every object on channel 1 (both buffers); they are rebuilt once rendering resumes.
void chanl_stop_render(void)
{
    void **q;
    void *obj;
    int n;

    q = chanl_channels[1].queue;
    n = chanl_channels[1].objs;
    chanl_stopped = 1;
    for (; n > 0; n--) {
        obj = *q++;
        opack_free_obj(obj, 0);
        opack_free_obj(obj, 1);
    }
}

void chanl_resume_render(void)
{
    chanl_stopped = 0;
    display_hold = 1;
}

void chanl_show_bg(int r, int g, int b)
{
    DRAWENV env;

    chanl_default_env(&env, 0, 0, 320, 224);
    env.isbg = 1;
    env.r0 = r;
    env.g0 = g;
    env.b0 = b;
    chanl_set_env(chanl_channels, &env, 1);
    chanl_channels[0].refresh = 2;
}

void chanl_set_bg(int r, int g, int b)
{
    chanl_bg_r = r;
    chanl_bg_b = b;
    chanl_bg_g = g;
    chanl_show_bg(r, g, b);
}

void chanl_black_bg(void)
{
    chanl_show_bg(0, 0, 0);
}

void chanl_restore_bg(void)
{
    chanl_show_bg(chanl_bg_r, chanl_bg_g, chanl_bg_b);
}

dg_renderer chanl_set_renderer(int n, dg_renderer r)
{
    dg_renderer old;

    if (!(n < 7)) {
        assertion_failed("chanl.c", 646);
    }
    old = chanl_renderers[n];
    chanl_renderers[n] = r;
    return old;
}

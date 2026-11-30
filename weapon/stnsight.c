// The Stinger's sight (0x8006A5BC-0x8006B748): in channel 2, a pitch scale, a crosshair that spreads with the
// pad, the lock box over the point locked onto, bars of each channel's drawing time and "LOCK_ON"; with
// sight.c's view and sgtrect3.c's actor.

#include "sdk.h"
#include "actor.h"
#include "control.h"
#include "dg.h"
#include "chanl.h"
#include "display.h"
#include "gvd.h"
#include "gamed.h"
#include "mem.h"
#include "menuman.h"
#include "pad.h"
#include "util.h"
#include "target.h"
#include "amissile.h"
#include "sgtrect3.h"
#include "sight.h"

typedef struct {
    actor head;
    control *ctrl;
    pad_state *pad;
    LINE_F4 *scale[2];                  // 7 a buffer: each a LINE_F4 and a LINE_F2 in a LINE_F4's room
    LINE_F4 *ticks[2];                  // 14 a buffer
    LINE_F4 *box[2];                    // the lock box: 2 a buffer
    LINE_F4 *cross[2];                  // the crosshair: a LINE_F4, a LINE_F2 in a LINE_F4's room, a LINE_F4
    TILE_1 *dots[2];                    // 7 a buffer
    POLY_G4 *bars[2];                   // 32 a buffer
    int sway_y;                         // -8 to 8 by the pad's up and down, back to 0 when let go
    int sway_x;                         // the same by left and right
    short cross_pts[18];                // the crosshair's points: 5 for the first two packets, 4 for the third
    int lock_frames;
    int blink;
    actor *view;                        // sight.c's
    actor *rect;                        // sgtrect3.c's
    int delay;                          // frames before it starts
} stnsight_work;

short stnsight_on = 0;                  // 1 while there is a Stinger sight

void snake_invert_pad(unsigned short *p);

// addPrim, unless gamed_flags has 0x4000000.
void stnsight_add_prim(unsigned long *ot, void *p)
{
    if (!(gamed_flags & 0x4000000)) {
        addPrim(ot, p);
    }
}

// "LOCK_ON" at (180, 16), 8 frames on and 8 off, while sgtrect3_target is set.
void stnsight_lock_text(stnsight_work *work)
{
    int n;

    if (!sgtrect3_target) {
        work->blink = 0;
        return;
    }
    n = work->blink++;
    if (!(gamed_flags & 0x4000000) && !((n / 8) & 1)) {
        menu_text_color(46, 65, 65);
        menu_text_at(180, 16, 0);
        menu_printf("LOCK_ON\n");
        menu_text_reset();
    }
}

// The pitch scale: a tick every 16 lines with its number, every 5 down the screen; at each multiple of 10 a box
// and a dot moved by the sway. The pad's directions move the sway within 8.
void stnsight_scale(stnsight_work *work, unsigned long *ot)
{
    unsigned short buttons;
    LINE_F4 *scale;
    LINE_F4 *tick;
    TILE_1 *dot;
    int pitch;
    int n;
    int y;
    int sway;
    int line;
    int num;
    int top;
    int bottom;

    buttons = work->pad->status;
    snake_invert_pad(&buttons);
    if (actor_pause_mask || (gamed_flags & 0x20000000)) {
        buttons = 0;
    }
    pitch = -work->ctrl->turn.vx;
    n = (pitch / 160) * 5;
    for (y = ((pitch / 32 - n) * 16) / 5 + 112; y >= 31; y -= 16) {
        n += 5;
    }
    line = y + 16;
    num = n - 5;
    if (abs(pitch) != 512 && abs(work->sway_y) < 8) {
        if (buttons & 0x1000) {
            work->sway_y--;
        }
        if (buttons & 0x4000) {
            work->sway_y++;
        }
    }
    if (abs(work->sway_x) < 8) {
        if (buttons & 0x8000) {
            work->sway_x--;
        }
        if (buttons & 0x2000) {
            work->sway_x++;
        }
    }
    tick = work->ticks[gv_buffer];
    scale = work->scale[gv_buffer];
    dot = work->dots[gv_buffer];
    sway = work->sway_y;
    menu_text_color(104, 111, 116);
    for (; line < 210; line += 16, num -= 5) {
        menu_text_at(40, line - 2, 1);
        if (!(gamed_flags & 0x4000000)) {
            if (abs(num) < 10) {
                if (num < 0) {
                    menu_printf("-0%d", -num);
                } else {
                    menu_printf("0%d", num);
                }
            } else {
                menu_printf("%d", num);
            }
        }
        tick->y0 = line - 1;
        tick->y1 = line + 1;
        tick->y2 = tick->y3 = line;
        stnsight_add_prim(ot, tick);
        tick++;
        if (num == (num / 10) * 10) {
            dot->y0 = line + sway;
            stnsight_add_prim(ot, dot);
            dot++;
            top = line + sway - 4;
            bottom = line + sway + 4;
            scale->y0 = scale->y1 = top;
            scale->y2 = scale->y3 = bottom;
            stnsight_add_prim(ot, scale);
            scale++;
            scale->y0 = top;
            scale->y1 = bottom;
            stnsight_add_prim(ot, scale);
            scale++;
        }
    }
}

// The crosshair: its upper part moved by the sway across, and up by a sway up; the lower part the other way
// across, and down by a sway down.
void stnsight_cross(stnsight_work *work, unsigned long *ot)
{
    LINE_F4 *p;
    int sy;
    int sx;
    int up;
    int down;

    sy = work->sway_y;
    sx = work->sway_x;
    p = work->cross[gv_buffer];
    p->x0 = work->cross_pts[0];
    p->y0 = work->cross_pts[1];
    p->x1 = work->cross_pts[2];
    p->y1 = work->cross_pts[3];
    p->x2 = work->cross_pts[4];
    p->y2 = work->cross_pts[5];
    p->x3 = work->cross_pts[6];
    p->y3 = work->cross_pts[7];
    up = work->sway_y < 0 ? sy : 0;
    p->x0 += sx;
    p->x1 += sx;
    p->x2 += sx;
    p->y0 += up;
    p->y1 += up;
    p->y2 += up;
    p->x3 += sx;
    p->y3 += up;
    stnsight_add_prim(ot, p);
    p++;
    p->x0 = work->cross_pts[6];
    p->y0 = work->cross_pts[7];
    p->x1 = work->cross_pts[8];
    p->y1 = work->cross_pts[9];
    p->x0 += sx;
    p->y0 += up;
    p->x1 += sx;
    p->y1 += up;
    stnsight_add_prim(ot, p);
    p++;
    p->x0 = work->cross_pts[10];
    p->y0 = work->cross_pts[11];
    p->x1 = work->cross_pts[12];
    p->y1 = work->cross_pts[13];
    p->x2 = work->cross_pts[14];
    p->y2 = work->cross_pts[15];
    p->x3 = work->cross_pts[16];
    p->y3 = work->cross_pts[17];
    down = work->sway_y > 0 ? sy : 0;
    p->x0 -= sx;
    p->x1 -= sx;
    p->x2 -= sx;
    p->x3 -= sx;
    p->y0 += down;
    p->y1 += down;
    p->y2 += down;
    p->y3 += down;
    stnsight_add_prim(ot, p);
}

// After 28 frames of amissile_flying, the lock box over amissile_pos as channel 1 sees it, while that is on the screen,
// with the point's x and y over 16 below it.
void stnsight_lock_box(stnsight_work *work, unsigned long *ot)
{
    DVECTOR xy;
    long p;
    long flag;
    LINE_F4 *box;
    dg_chanl *ch;
    int x;
    int y;
    int y0;
    int y1;
    int x0;
    unsigned int ux;
    unsigned int uy;

    if (amissile_flying) {
        if (++work->lock_frames >= 28) {
            box = work->box[gv_buffer];
            ch = &chanl_channels[1];
            display_set_screen(&ch->area, ch->screen_dist);
            SetRotMatrix(&ch->view);
            SetTransMatrix(&ch->view);
            RotTransPers(&amissile_pos, (long *)&xy, &p, &flag);
            x = xy.vx;
            y = xy.vy;
            ux = x + 160;
            uy = y + 112;
            if (ux < 320 && uy < 224) {
                y0 = y + 98;
                y1 = y + 126;
                x0 = x + 141;
                box->x0 = box->x3 = x + 159;
                box->x1 = box->x2 = x0;
                box->y0 = box->y1 = y0;
                box->y2 = box->y3 = y1;
                stnsight_add_prim(ot, box);
                box++;
                box->x0 = box->x3 = x + 161;
                box->x1 = box->x2 = x + 179;
                box->y0 = box->y1 = y0;
                box->y2 = box->y3 = y1;
                stnsight_add_prim(ot, box);
                menu_text_at(x0, y + 127, 0);
                menu_text_color(29, 41, 41);
                if (!(gamed_flags & 0x4000000)) {
                    menu_printf("%d %d\n", amissile_pos.vx >> 4, amissile_pos.vy >> 4);
                }
            }
        }
    } else {
        work->lock_frames = 0;
    }
}

// A bar for each channel's drawing time after the first's (chanl_times), a tenth of it wide (511 at most), side
// by side from x 24 while they fit in 240.
void stnsight_bars(stnsight_work *work, unsigned long *ot)
{
    POLY_G4 *p;
    unsigned short *t;
    unsigned short first;
    int x;
    int w;
    int v;
    int i;

    x = 24;
    t = (unsigned short *)chanl_times;
    first = *t++;
    p = work->bars[gv_buffer];
    for (i = chanl_time_count - 1; i > 0; i--) {
        v = *t++;
        w = (unsigned short)(v - first);
        if (w >= 512) {
            w = 511;
        }
        w /= 10;
        if (x + w >= 241) {
            break;
        }
        p->x0 = p->x2 = x;
        p->x1 = p->x3 = x + w;
        stnsight_add_prim(ot, p);
        x += w + 1;
        p++;
    }
}

// After the delay: sight.c's view and sgtrect3.c's actor once, then the scale, crosshair, lock box, bars and
// text; the sway eases back to 0 while its directions are let go.
void stnsight_act(stnsight_work *work)
{
    int colors[2];
    unsigned short buttons;
    unsigned long *ot;

    if (work->delay > 0) {
        if (!actor_pause_mask) {
            work->delay--;
        }
        return;
    }
    if (!work->view) {
        work->view = sight_new(name_code("stinger"), name_code("stinger"), &stnsight_on, 1, 0);
    }
    if (!work->rect) {
        colors[0] = 0x41412E;
        colors[1] = 0x293DF6;
        work->rect = sgtrect3_new(&stnsight_on, 1, colors, 1);
    }
    ot = chanl_channels[2].ot[gv_buffer];
    stnsight_scale(work, ot);
    stnsight_cross(work, ot);
    stnsight_lock_box(work, ot);
    stnsight_bars(work, ot);
    stnsight_lock_text(work);
    menu_text_reset();
    if (actor_pause_mask) {
        return;
    }
    buttons = work->pad->status;
    snake_invert_pad(&buttons);
    if (work->sway_y && !(buttons & 0x5000)) {
        if (work->sway_y > 0) {
            work->sway_y--;
        } else {
            work->sway_y++;
        }
    }
    if (work->sway_x && !(buttons & 0xA000)) {
        if (work->sway_x > 0) {
            work->sway_x--;
        } else {
            work->sway_x++;
        }
    }
}

void stnsight_die(stnsight_work *work)
{
    if (work->scale[0]) {
        mem_void_area2((char *)work->scale[0]);
    }
    if (work->dots[0]) {
        mem_void_area2((char *)work->dots[0]);
    }
    if (work->box[0]) {
        mem_void_area2((char *)work->box[0]);
    }
    if (work->cross[0]) {
        mem_void_area2((char *)work->cross[0]);
    }
    if (work->bars[0]) {
        mem_void_area2((char *)work->bars[0]);
    }
    stnsight_on = 0;
}

// The scale's packets: 7 pairs and 14 ticks a buffer; the dots.
// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
int stnsight_init_scale(stnsight_work *work)
{
    LINE_F4 *p;
    TILE_1 *d;
    int i;

    work->scale[0] = p = mem_alloc_area2(1568);
    if (!p) {
        return -1;
    }
    work->scale[1] = p + 14;
    work->ticks[0] = p + 28;
    work->ticks[1] = p + 42;
    if (!(work->dots[0] = mem_alloc_area2(168))) {
        return -1;
    }
    work->dots[1] = work->dots[0] + 7;
    for (i = 0; i < 14; i++) {
        *(unsigned long *)&p->r0 = 0x41412E;
        p->x0 = p->x3 = 18;
        p->x1 = p->x2 = 41;
        setlen(p, 6);
        setcode(p, 0x4C);
        p->pad = 0x55555555;
        p++;
        *(unsigned long *)&p->r0 = 0x41412E;
        p->x0 = p->x1 = 18;
        setlen(p, 3);
        setcode(p, 0x40);
        p++;
    }
    for (i = 0; i < 28; i++) {
        *(unsigned long *)&p->r0 = 0x41412E;
        p->x0 = p->x1 = p->x2 = 42;
        p->x3 = 45;
        setlen(p, 6);
        setcode(p, 0x4C);
        p->pad = 0x55555555;
        p++;
    }
    d = work->dots[0];
    for (i = 0; i < 14; i++) {
        *(unsigned long *)&d->r0 = 0x68B187;
        d->x0 = 47;
        setlen(d, 2);
        setcode(d, 0x68);
        d++;
    }
    return 0;
}

int stnsight_init_box(stnsight_work *work)
{
    LINE_F4 *p;
    int i;

    p = mem_alloc_area2(112);
    work->box[0] = p;
    if (!p) {
        return -1;
    }
    work->box[1] = p + 2;
    for (i = 0; i < 4; i++) {
        *(unsigned long *)&p->r0 = 0x41412E;
        setlen(p, 6);
        setcode(p, 0x4C);
        p->pad = 0x55555555;
        p++;
    }
    return 0;
}

int stnsight_init_cross(stnsight_work *work)
{
    LINE_F4 *p;
    int i;

    p = mem_alloc_area2(168);
    work->cross[0] = p;
    if (!p) {
        return -1;
    }
    work->cross[1] = p + 3;
    for (i = 0; i < 2; i++) {
        *(unsigned long *)&p->r0 = 0x7F7972;
        setlen(p, 6);
        setcode(p, 0x4C);
        p->pad = 0x55555555;
        p++;
        *(unsigned long *)&p->r0 = 0x7F7972;
        setlen(p, 3);
        setcode(p, 0x40);
        p++;
        *(unsigned long *)&p->r0 = 0x7F7972;
        setlen(p, 6);
        setcode(p, 0x4C);
        p->pad = 0x55555555;
        p++;
    }
    return 0;
}

int stnsight_init_bars(stnsight_work *work)
{
    POLY_G4 *p;
    int i;

    p = mem_alloc_area2(2304);
    work->bars[0] = p;
    if (!p) {
        return -1;
    }
    work->bars[1] = p + 32;
    for (i = 0; i < 64; i++) {
        *(unsigned long *)&p->r0 = 0x41412E;
        *(unsigned long *)&p->r1 = 0x41412E;
        *(unsigned long *)&p->r2 = 0x41412E;
        *(unsigned long *)&p->r3 = 0x41412E;
        setlen(p, 8);
        setcode(p, 0x3A);
        p->y0 = p->y1 = 20;
        p->y2 = p->y3 = 25;
        p++;
    }
    return 0;
}

int stnsight_init(stnsight_work *work, control *ctrl)
{
    if (stnsight_init_scale(work) < 0) {
        return -1;
    }
    if (stnsight_init_box(work) < 0) {
        return -1;
    }
    if (stnsight_init_cross(work) < 0) {
        return -1;
    }
    if (stnsight_init_bars(work) < 0) {
        return -1;
    }
    work->cross_pts[0] = 147;
    work->cross_pts[1] = 117;
    work->cross_pts[2] = 147;
    work->cross_pts[3] = 104;
    work->cross_pts[4] = 159;
    work->cross_pts[5] = 116;
    work->cross_pts[6] = 171;
    work->cross_pts[7] = 104;
    work->cross_pts[8] = 171;
    work->cross_pts[9] = 117;
    work->cross_pts[10] = 144;
    work->cross_pts[11] = 120;
    work->cross_pts[12] = 144;
    work->cross_pts[13] = 123;
    work->cross_pts[14] = 174;
    work->cross_pts[15] = 123;
    work->cross_pts[16] = 174;
    work->cross_pts[17] = 120;
    work->pad = &pads[0];
    work->sway_x = 0;
    work->sway_y = 0;
    work->ctrl = ctrl;
    work->lock_frames = 0;
    work->blink = 0;
    work->view = 0;
    work->rect = 0;
    work->delay = 8;
    return 0;
}

// Level 7; only one at a time. Made by aam_act.
void *stnsight_new(control *ctrl)
{
    stnsight_work *work;

    if (stnsight_on) {
        return 0;
    }
    work = actor_new(7, sizeof(stnsight_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)stnsight_act, (actor_routine)stnsight_die, "stnsight.c");
        if (stnsight_init(work, ctrl) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        stnsight_on = 1;
    }
    return work;
}

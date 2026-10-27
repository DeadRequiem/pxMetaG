// The goggles' view (0x8007A340-0x8007AF90): sight.c's three views of the item's, two of them swaying with the
// pad, and over them a heading scale, three bars and the turn as numbers, red for the goggles (item 5), green for
// goggleir.c's (6). Made by gglmng.c.

#include "sdk.h"
#include "actor.h"
#include "control.h"
#include "gamed.h"
#include "pad.h"
#include "menuman.h"
#include "sight.h"
#include "chanl.h"
#include "gvd.h"
#include "gglsight.h"

typedef struct {
    actor head;
    int item;                           // 5 or 6
    int code;                           // the views' (sight_view while they are up)
    int colour;                         // the dots', lines' and bars': red or green
    DVECTOR offs[4];                    // the views' offsets: 1 and 2 used, all four cleared
    int frames;
    TILE_1 dots[2][24];                 // the scale's marks, per buffer
    LINE_F2 lines[2][3];                // the bars' tops, per buffer
    POLY_F4 bars[2][3];                 // per buffer
    DR_TPAGE tpage[2];                  // per buffer: additive
    int scan;                           // -16 to 16: "SCAN" shown while above 0
} gglsight_work;

short gglsight_on = 0;                  // 1 while the view is up: sight.c's views watch it
short gglsight_unused = 0;              // never read

void snake_invert_pad(unsigned short *p);

// The heading scale: from the player's turn (rot.vy, 64 marks to a turn), a dot and a number every 24 pixels
// from x 20 to 300, the numbers folded at 32 (0 to 32 and back).
void gglsight_scale(gglsight_work *work)
{
    TILE_1 *tile;
    unsigned long *ot;
    int a;
    short x, v, d, n, q;

    if (work->frames < 6) {
        return;
    }
    ot = chanl_channels[2].ot[gv_buffer];
    tile = work->dots[gv_buffer];
    menu_text_at(0, 0, 0x122);
    if (work->item == 5) {
        menu_text_color(255, 0, 0);
    } else {
        menu_text_color(65, 160, 74);
    }
    a = gamed_player_control->rot.vy & 0xFFF;
    n = a / 64;
    x = (short)(a - n * 64) * 24 / 64 + 160;
    q = x / 24;
    x -= q * 24;
    v = n + q;
    for (; x < 300; x += 24, v--) {
        if (x >= 20) {
            if (v > 64) {
                d = v - 64;
            } else if (v < 0) {
                d = -v;
            } else if (v < 33) {
                d = v;
            } else {
                d = 64 - v;
            }
            menu_text_at(x, 148, 0x122);
            menu_printf("%02d", d);
            tile->x0 = x;
            addPrim(ot, tile);
            tile++;
        }
    }
}

// The turn three ways, as numbers, at (40, 56).
void gglsight_numbers(gglsight_work *work)
{
    int vy;

    if (work->frames < 6) {
        return;
    }
    menu_text_at(40, 56, 0x120);
    if (work->item == 5) {
        menu_text_color(255, 0, 0);
    } else {
        menu_text_color(65, 160, 74);
    }
    vy = gamed_player_control->rot.vy;
    menu_printf("%ld\n", (vy & 0x7FF) * 8);
    menu_printf("%ld\n", (vy & 0xFFF) * 4);
    menu_printf("%ld\n", (vy & 0x3FF) * 16);
}

// Three bars standing on y 140, as tall as three readings of the turn folded to 32 to 64.
void gglsight_bars(gglsight_work *work)
{
    LINE_F2 *line;
    POLY_F4 *bar;
    DR_TPAGE *tpage;
    unsigned long *ot;
    unsigned short a;
    int d, y;

    if (work->frames < 6) {
        return;
    }
    line = work->lines[gv_buffer];
    bar = work->bars[gv_buffer];
    tpage = &work->tpage[gv_buffer];
    ot = chanl_channels[2].ot[gv_buffer];
    a = gamed_player_control->rot.vy & 0xFFF;

    d = ((a + 0x400) & 0x7FF) >> 5;
    if (d < 32) {
        d = 64 - d;
    }
    y = 140 - d;
    line->y0 = line->y1 = y;
    bar->y0 = bar->y1 = y;
    addPrim(ot, line);
    line++;
    addPrim(ot, bar);
    bar++;

    d = a >> 6;
    if (d < 32) {
        d = 64 - d;
    }
    y = 140 - d;
    line->y0 = line->y1 = y;
    bar->y0 = bar->y1 = y;
    addPrim(ot, line);
    line++;
    addPrim(ot, bar);
    bar++;

    d = (a >> 4) & 0x3F;
    if (d < 32) {
        d = 64 - d;
    }
    y = 140 - d;
    line->y0 = line->y1 = y;
    bar->y0 = bar->y1 = y;
    addPrim(ot, line);
    addPrim(ot, bar);
    addPrim(ot, tpage);
}

// "SCAN", blinking, and "MODE - B" (the goggles) or "MODE - A".
void gglsight_mode(gglsight_work *work)
{
    int scan;

    if (work->frames < 6) {
        return;
    }
    scan = work->scan;
    menu_text_at(41, 42, 0x130);
    if (work->item == 5) {
        menu_text_color(255, 0, 0);
    } else {
        menu_text_color(65, 160, 74);
    }
    if (++work->scan > 16) {
        work->scan = -16;
    }
    if (scan > 0) {
        menu_printf("SCAN");
    }
    menu_text_at(137, 42, 0x130);
    if (work->item == 5) {
        menu_printf("MODE - B");
    } else {
        menu_printf("MODE - A");
    }
}

// As rfsight_sway, with the buttons given: after 10 frames, an offset moved by step a frame within max either
// way by left and right (axes 1) and up and down (axes 2), the other way with axes 4, and back toward 0
// while they are let go.
void gglsight_sway(int n, unsigned short buttons, DVECTOR *off, int axes, short step, short max)
{
    if (n < 10) {
        return;
    }
    if (actor_pause_mask || (gamed_flags & 0x20000000)) {
        buttons = 0;
    }
    if (axes & 1) {
        if (buttons & 0xA000) {
            if (buttons & 0x2000) {
                if (!(axes & 4)) {
                    if (off->vx < max) {
                        off->vx += step;
                    }
                } else if (off->vx > -max) {
                    off->vx -= step;
                }
            } else if (!(axes & 4)) {
                if (off->vx > -max) {
                    off->vx -= step;
                }
            } else if (off->vx < max) {
                off->vx += step;
            }
        } else if (off->vx > 0) {
            off->vx -= step;
        } else if (off->vx < 0) {
            off->vx += step;
        }
    }
    if (axes & 2) {
        if (buttons & 0x5000) {
            if (buttons & 0x4000) {
                if (!(axes & 4)) {
                    if (off->vy < max) {
                        off->vy += step;
                    }
                } else if (off->vy > -max) {
                    off->vy -= step;
                }
            } else if (!(axes & 4)) {
                if (off->vy > -max) {
                    off->vy -= step;
                }
            } else if (off->vy < max) {
                off->vy += step;
            }
        } else if (off->vy > 0) {
            off->vy -= step;
        } else if (off->vy < 0) {
            off->vy += step;
        }
    }
}

// The views made until sight_view is the item's; up and down sway them only while gamed_flags has 1.
void gglsight_act(gglsight_work *work)
{
    unsigned short buttons;
    short *on;
    int item, code, n;

    on = &gglsight_on;
    item = work->item;
    code = work->code;
    if (gamed_flags & 0x8000000) {
        buttons = pads[1].status;
    } else {
        buttons = pads[0].status;
    }
    snake_invert_pad(&buttons);
    *on = 1;
    if (item == 5) {
        if (sight_view != code) {
            sight_new(0x8504, code, on, 1, 0);
            sight_new(0x8505, code, on, 1, &work->offs[1]);
            sight_new(0x8506, code, on, 1, &work->offs[2]);
        }
    } else if (sight_view != code) {
        sight_new(0x84DB, code, on, 1, 0);
        sight_new(0x84DC, code, on, 1, &work->offs[1]);
        sight_new(0x84DD, code, on, 1, &work->offs[2]);
    }
    n = work->frames++;
    if (!(gamed_flags & 1)) {
        buttons &= 0xAFFF;
    }
    gglsight_sway(n, buttons, &work->offs[1], 3, 2, 20);
    gglsight_sway(n, buttons, &work->offs[2], 5, 1, 12);
    gglsight_scale(work);
    gglsight_mode(work);
    gglsight_numbers(work);
    gglsight_bars(work);
}

void gglsight_die(gglsight_work *work)
{
    gglsight_on = 0;
}

// The 48 marks: one pixel each, at y 144.
void gglsight_init_dots(gglsight_work *work)
{
    TILE_1 *tile;
    int i;

    tile = work->dots[0];
    for (i = 0; i < 48; i++) {
        *(unsigned long *)&tile->r0 = work->colour;
        setlen(tile, 2);
        setcode(tile, 0x68);
        tile->y0 = 144;
        tile++;
    }
}

// The bars at x 40, 52 and 64 (3 wide, lines from x + 3 to x + 6 on top), and the additive pages.
void gglsight_init_bars(gglsight_work *work)
{
    LINE_F2 *line;
    POLY_F4 *bar;
    DR_TPAGE *tpage;
    int i, x;

    tpage = work->tpage;
    line = work->lines[0];
    bar = work->bars[0];
    x = 40;
    for (i = 0; i < 6; i++) {
        if (i == 3) {
            x = 40;
        }
        *(unsigned long *)&line->r0 = work->colour;
        setlen(line, 3);
        setcode(line, 0x42);
        line->x0 = x + 3;
        line->x1 = x + 6;
        line++;
        *(unsigned long *)&bar->r0 = work->colour;
        setlen(bar, 5);
        setcode(bar, 0x2A);
        bar->x1 = bar->x3 = x + 3;
        bar->x0 = bar->x2 = x;
        bar->y2 = bar->y3 = 140;
        bar++;
        x += 12;
    }
    SetDrawTPage(&tpage[0], 0, 1, 32);
    SetDrawTPage(&tpage[1], 0, 1, 32);
}

// The item's view code and colour; -1 for another item.
static __inline__ int gglsight_init(gglsight_work *work, int item)
{
    int i;

    work->item = item;
    if (item == 5) {
        work->code = 0x9C26;
        work->colour = 0xFF;
    } else if (item == 6) {
        work->code = 0x5425;
        work->colour = 0x4AA041;
    } else {
        return -1;
    }
    gglsight_init_dots(work);
    gglsight_init_bars(work);
    for (i = 0; i < 4; i++) {
        work->offs[i].vx = 0;
        work->offs[i].vy = 0;
    }
    work->frames = 0;
    work->scan = -16;
    gglsight_on = 0;
    return 0;
}

// Level 7. Made by gglmng_act; 0 for an item other than 5 or 6.
actor *gglsight_new(int item)
{
    gglsight_work *work;

    work = actor_new(7, sizeof(gglsight_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)gglsight_act, (actor_routine)gglsight_die, "gglsight.c");
        if (gglsight_init(work, item) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return &work->head;
}

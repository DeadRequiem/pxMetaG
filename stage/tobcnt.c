// The "to be continued" screen (s01a and s03d): as met_logo.c's logo, 166 lines fly in over a darkening screen, then
// a label pulses; it holds 300 frames or until a button, fades out, and when no stream plays ends, for the title.
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "chanl.h"
#include "pad.h"
#include "sound.h"
#include "strctrl.h"
#include "gmarea.h"
#include "gamed.h"
#include "gcl.h"
#include "util.h"

typedef struct {
    actor head;
    short fly;                          // frames of the lines' flight, 0 when they are in
    short time;
    short hold;                         // frames left to hold the screen
    short wave;                         // the label's pulse, 0 to 63
    int voice;                          // 'v': a voice stream started at time 120, or -1
    POLY_G4 glows[2][12];               // by buffer; the label uses them once the lines are in
    LINE_G2 lines[2][166];
    DR_TPAGE mode_lines[2];
    TILE fade[2];
    DR_TPAGE mode_fade[2];
    DVECTOR dirs[166];                  // each line's direction, an eighth of a unit
} tobcnt_work;

extern int gv_buffer;
extern int GM_GameStatus;
extern int gamed_stage_request;
extern int gamed_over_state;
// In each stage's data:
extern short tobcnt_lines[];            // the count, then x0, y0, x1, y1 per line
extern char tobcnt_title[];             // "title"
extern char tobcnt_file[];              // "tobcnt.c"

// A label's packets: the texture as a sprite, and its blending.
typedef struct {
    SPRT sprt;
    DR_TPAGE tpage;
} tobcnt_label_pack;

// A label: the texture named code as a sprite at (x, y) in colour, added to ot with its blending; the next pack.
POLY_G4 *tobcnt_label(POLY_G4 *pack, int x, int y, int code, int colour, unsigned long *ot)
{
    tobcnt_label_pack *p;
    dg_texture *tex;

    p = (tobcnt_label_pack *)pack;
    tex = text_get(code);
    p->sprt.x0 = x;
    p->sprt.y0 = y;
    p->sprt.u0 = tex->u;
    p->sprt.v0 = tex->v;
    p->sprt.w = tex->w + 1;
    p->sprt.h = tex->h + 1;
    p->sprt.clut = tex->clut;
    setlen(&p->sprt, 4);
    *(long *)&p->sprt.r0 = colour;
    setcode(&p->sprt, 0x64);
    addPrim(ot, &p->sprt);
    setlen(&p->tpage, 1);
    p->tpage.code[0] = 0xE1000400 | (tex->tpage & 0x9FF);
    addPrim(ot, &p->tpage);
    return (POLY_G4 *)(p + 1);
}

// A line's colour: (128, 255, 255) under step 8, then over 8 steps toward (0, level, level).
int tobcnt_colour(int level, int step)
{
    int r;
    int gb;

    if (step < 8) {
        gb = 255;
        r = 128;
    } else {
        step -= 8;
        if (step > 8) {
            step = 8;
        }
        r = 128 - step * 16;
        gb = 255 - (255 - level) * step / 8;
    }
    return r | gb << 8 | gb << 16;
}

// The lines (each in turn, flying in; every fourth from the other side; the last two fading to black), their glows
// and, once in, the label.
void tobcnt_draw(tobcnt_work *work, unsigned long *ot)
{
    short *line;
    DVECTOR *dir;
    LINE_G2 *l;
    POLY_G4 *g;
    DR_TPAGE *mode;
    int n;
    int k;
    int flying;
    int dx;
    int dy;
    int x0;
    int y0;
    int x1;
    int y1;
    int a;
    int b;
    int mx;
    int my;
    int wave;

    line = tobcnt_lines;
    k = work->fly;
    dir = work->dirs;
    n = *line++;
    l = work->lines[gv_buffer];
    g = work->glows[gv_buffer];
    if (k > 0) {
        if (k < n + 16) {
            work->fly = k + 2;
        } else {
            work->fly = 0;
        }
    }
    flying = 1;
    if (k == 0) {
        flying = 0;
        k = 16;
    }
    for (; n > 0; line += 4, dir++, n--) {
        dy = 0;
        dx = 0;
        if (flying) {
            if (k < 8) {
                dx = dir->vx >> k;
                dy = dir->vy >> k;
                if (n / 4 * 4 == n - 2) {
                    dx = -dx;
                    dy = -dy;
                }
            }
            if (--k < 0) {
                break;
            }
        }
        x0 = line[0];
        x1 = line[2];
        x0 += dx;
        x1 += dx * 2;
        y0 = line[1] + dy;
        y1 = line[3] + dy * 2;
        l->x0 = x0;
        l->y0 = y0;
        l->x1 = x1;
        l->y1 = y1;
        a = x0 - 160;
        b = x1 - 160;
        if (a < 0) {
            a = -a;
        }
        if (b < 0) {
            b = -b;
        }
        a = 255 - a;
        b = 255 - b;
        if (a > 255) {
            a = 255;
        }
        if (b > 255) {
            b = 255;
        }
        *(int *)&l->r0 = tobcnt_colour(a, k);
        if (n < 3) {
            *(int *)&l->r1 = 0;
        } else {
            *(int *)&l->r1 = tobcnt_colour(b, k);
        }
        setlen(l, 4);
        setcode(l, 0x50);
        addPrim(ot, l);
        l++;
        if ((unsigned)(k - 8) < 6) {
            // two quads, one each side of the line, blue at its middle
            mx = (x0 + x1) / 2;
            my = (y0 + y1) / 2;
            dx = -(dir->vy >> (k - 6));
            dy = dir->vx >> (k - 6);
            g->x2 = mx;
            g->y2 = my;
            *(int *)&g->r0 = 0;
            *(int *)&g->r1 = 0;
            *(int *)&g->r2 = 0x804000;
            *(int *)&g->r3 = 0;
            setlen(g, 8);
            setcode(g, 0x3A);
            g->x0 = x1 - dx;
            g->y0 = y1 - dy;
            g->x1 = x0 - dx;
            g->y1 = y0 - dy;
            g->x3 = x0 + dx;
            g->y3 = y0 + dy;
            addPrim(ot, g);
            g++;
            g->x0 = x1 - dx;
            g->y0 = y1 - dy;
            g->x1 = x1 + dx;
            g->y1 = y1 + dy;
            g->x2 = mx;
            g->y2 = my;
            g->x3 = x0 + dx;
            g->y3 = y0 + dy;
            *(int *)&g->r0 = 0;
            *(int *)&g->r1 = 0;
            *(int *)&g->r2 = 0x804000;
            *(int *)&g->r3 = 0;
            setlen(g, 8);
            setcode(g, 0x3A);
            addPrim(ot, g);
            g++;
        }
    }
    mode = &work->mode_lines[gv_buffer];
    mode->code[0] = 0xE1000620;         // additive
    setlen(mode, 1);
    addPrim(ot, mode);
    if (work->fly == 0) {
        wave = work->wave;
        if (wave > 32) {
            a = (64 - wave) * 2 + 100;
        } else {
            a = wave * 2 + 100;
        }
        tobcnt_label(work->glows[gv_buffer], 114, 121, 2747, a << 8 | a << 16, ot);
    }
}

void tobcnt_fade(tobcnt_work *work, unsigned long *ot, int level)
{
    TILE *tile;
    DR_TPAGE *mode;

    tile = &work->fade[gv_buffer];
    setlen(tile, 3);
    *(int *)&tile->r0 = level << 16 | level << 8 | level;
    setcode(tile, 0x62);
    tile->x0 = 0;
    tile->y0 = 0;
    tile->w = 320;
    tile->h = 240;
    addPrim(ot, tile);
    mode = &work->mode_fade[gv_buffer];
    setlen(mode, 1);
    mode->code[0] = 0xE1000640;         // subtractive
    addPrim(ot, mode);
}

void tobcnt_act(tobcnt_work *work)
{
    unsigned long *ot;
    int level;

    ot = chanl_channels[2].ot[gv_buffer];
    if (work->time < 256) {
        tobcnt_draw(work, ot);
        tobcnt_fade(work, ot, work->time);
        if (work->time == 120 && work->voice >= 0) {
            strctrl_start();
        }
        work->time += 3;
        if (work->time >= 256) {
            if (work->fly > 0) {
                work->time = 255;
            } else {
                work->time = 256;
                work->hold = 300;
                actor_pause_mask |= 1;
                chanl_stop_render();
                GM_GameStatus |= 0x4A6000;
            }
        }
    } else if (work->time == 256) {
        tobcnt_draw(work, ot);
        GM_GameStatus &= ~0x18000000;
        if ((pads[0].press & 0x830) || --work->hold < 0) {
            if (work->hold > 0) {
                sound_play_with2(0, 63, 33);
            }
            work->time = 257;
            work->hold = 0;
            work->wave = 32;
        } else {
            work->wave = (work->wave + 1) % 64;
        }
    } else {
        level = work->time - 256;
        if (level > 255) {
            level = 255;
        }
        tobcnt_fade(work, ot, level);
        tobcnt_draw(work, ot);
        work->time += 4;
        if (work->time >= 543) {
            work->time = 542;
            if (strctrl_status() == -1) {
                GV_DestroyActor(&work->head);
            }
        }
    }
}

void tobcnt_die(tobcnt_work *work)
{
    actor_pause_mask &= ~1;
    chanl_resume_render();
    GM_StreamPlayStop();
    GM_SetArea(name_code((unsigned char *)tobcnt_title), tobcnt_title);
    gamed_stage_request = 129;
    gamed_over_state = 0;
}

void tobcnt_init_dirs(tobcnt_work *work)
{
    short *line;
    DVECTOR *dir;
    int n;

    n = tobcnt_lines[0];
    line = &tobcnt_lines[1];
    ((SVECTOR *)getScratchAddr(0))->vz = 0;
    for (dir = work->dirs; n > 0; line += 4, n--, dir++) {
        ((SVECTOR *)getScratchAddr(0))->vx = line[0] - line[2];
        ((SVECTOR *)getScratchAddr(0))->vy = line[1] - line[3];
        VectorNormalSS((SVECTOR *)getScratchAddr(0), (SVECTOR *)getScratchAddr(2));
        dir->vx = -((SVECTOR *)getScratchAddr(2))->vx / 8;
        dir->vy = -((SVECTOR *)getScratchAddr(2))->vy / 8;
    }
}

// 'v' a voice stream.
void *tobcnt_new(void)
{
    tobcnt_work *work;

    GM_GameStatus |= 0x4A6000;
    work = actor_new(0, sizeof(tobcnt_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)tobcnt_act, (actor_routine)tobcnt_die, tobcnt_file);
        work->fly = 1;
        work->time = 0;
        if (GCL_GetOption('v')) {
            work->voice = parse_int(parse_next());
        } else {
            work->voice = -1;
        }
        tobcnt_init_dirs(work);
    }
    sound_send(0xFF0000FE, 0);
    sound_send(0x1FFFF0B, 0);
    sound_play_with2(0, 63, 15);
    if (work->voice >= 0) {
        VoxStream(work->voice, 0x40000000);
    }
    GM_GameStatus |= 0x4000000;
    return work;
}

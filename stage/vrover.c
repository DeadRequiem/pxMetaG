// VR game over: the screen darkens while the logo's 161 lines slide in; the player picks continue (the stage again,
// keeping a script variable) or exit (to "selectvr"), then the logo fades and it ends with the stream.
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "pad.h"
#include "gcl.h"
#include "gamed.h"
#include "gmarea.h"
#include "sound.h"
#include "strctrl.h"
#include "chanl.h"
#include "dgd.h"
#include "palette.h"
#include "util.h"
#include "command.h"
#include "vrover.h"

typedef struct {
    actor head;
    short fly;                          // frames of the lines' flight, 0 when they are in
    short time;
    short choice;                       // 0 continue, 1 exit
    short blink;                        // 0-63
    short mode;                         // 1: exit only
    unsigned char *var;                 // the script variable continue sets again, or 0
    POLY_G4 glows[2][12];               // by buffer; the choice's labels use them once the lines are in
    LINE_G2 lines[2][161];
    DR_TPAGE mode_lines[2];
    TILE fade[2];
    DR_TPAGE mode_fade[2];
    DVECTOR dirs[161];                  // each line's direction, an eighth of a unit
} vrover_work;

extern int gamed_over_state;
extern int GM_GameStatus;
extern unsigned long *D_800B4358[2];    // chanl_channels[2].ot
extern int gv_buffer;
// In each stage's data:
extern int vrover_stream;               // the voice to play, or -1
extern short vrover_lines[];            // the count, then x0, y0, x1, y1 per line
extern char vrover_area[];              // "selectvr"
extern char vrover_file[];              // "vrover.c"

// A label's packets: the texture as a sprite, and its blending.
typedef struct {
    SPRT sprt;
    DR_TPAGE tpage;
} vrover_label_pack;

// A label: the texture named code as a sprite at (x, y) in colour, added to ot with its blending; the next pack.
POLY_G4 *vrover_label(POLY_G4 *pack, int x, int y, int code, int colour, unsigned long *ot)
{
    vrover_label_pack *p;
    dg_texture *tex;

    p = (vrover_label_pack *)pack;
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
int vrover_colour(int level, int step)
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

// The lines (each in turn, sliding in while flying), their glows and, once in, the choice's labels.
// Not built: kept as assembly until it matches (open-items.md).
void vrover_draw(vrover_work *work, unsigned long *ot)
{
    short *line;
    DVECTOR *dir;
    LINE_G2 *l;
    POLY_G4 *g;
    POLY_G4 *labels;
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
    int px;
    int py;
    int colour1;
    int colour2;
    int v;

    line = vrover_lines;
    dir = work->dirs;
    n = *line++;
    k = work->fly;
    l = work->lines[gv_buffer];
    g = work->glows[gv_buffer];
    if (k > 0) {
        if (k < n + 16) {
            work->fly = k + 3;
        } else {
            work->fly = 0;
        }
    }
    flying = 1;
    if (k == 0) {
        flying = 0;
        k = 16;
    }
    for (; n > 0; n--, line += 4, dir++) {
        dx = 0;
        dy = 0;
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
        x0 = line[0] + dx;
        x1 = line[2] + dx * 2;
        y0 = line[1] + dy;
        y1 = line[3] + dy * 2;
        l->x0 = x0;
        l->x1 = x1;
        l->y0 = y0;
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
        *(int *)&l->r0 = vrover_colour(a, k);
        if (n == 1 || n == 3) {
            *(int *)&l->r1 = 0;
        } else {
            *(int *)&l->r1 = vrover_colour(b, k);
        }
        setlen(l, 4);
        setcode(l, 0x50);
        addPrim(ot, l);
        l++;
        if ((unsigned)(k - 8) < 6) {
            mx = (x0 + x1) / 2;
            my = (y0 + y1) / 2;
            px = -(dir->vy >> (k - 6));
            py = dir->vx >> (k - 6);
            g->x2 = mx;
            g->y2 = my;
            *(int *)&g->r0 = 0;
            *(int *)&g->r1 = 0;
            *(int *)&g->r3 = 0;
            *(int *)&g->r2 = 0x804000;
            setlen(g, 8);
            setcode(g, 0x3A);
            g->x0 = x1 - px;
            g->y0 = y1 - py;
            g->x1 = x0 - px;
            g->y1 = y0 - py;
            g->x3 = x0 + px;
            g->y3 = y0 + py;
            addPrim(ot, g);
            g++;
            g->x0 = x1 - px;
            g->y0 = y1 - py;
            g->x1 = x1 + px;
            g->y1 = y1 + py;
            g->x2 = mx;
            g->y2 = my;
            g->x3 = x0 + px;
            g->y3 = y0 + py;
            *(int *)&g->r0 = 0;
            *(int *)&g->r1 = 0;
            *(int *)&g->r3 = 0;
            *(int *)&g->r2 = 0x804000;
            setlen(g, 8);
            setcode(g, 0x3A);
            addPrim(ot, g);
            g++;
        }
    }
    mode = &work->mode_lines[gv_buffer];
    mode->code[0] = 0xE1000620;
    setlen(mode, 1);
    addPrim(ot, mode);
    if (work->fly == 0) {
        v = (work->blink < 33 ? work->blink : 64 - work->blink) * 4 + 48;
        if (work->choice == 0) {
            colour1 = v << 8 | v << 16;
            colour2 = 0x303000;
        } else {
            colour1 = 0x303000;
            colour2 = v << 8 | v << 16;
        }
        labels = work->glows[gv_buffer];
        if (work->mode != 1) {
            labels = vrover_label(labels, 66, 123, 0x669D, colour1, ot);     // continue
            vrover_label(labels, 191, 123, 0x4D9A, colour2, ot);             // exit
        } else {
            vrover_label(labels, 135, 123, 0x4D9A, colour2, ot);
        }
    }
}

void vrover_fade(vrover_work *work, unsigned long *ot, int level)
{
    TILE *tile;
    DR_TPAGE *mode;

    if (level > 255) {
        level = 255;
    }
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
    mode->code[0] = 0xE1000640;
    addPrim(ot, mode);
}

void vrover_act(vrover_work *work)
{
    unsigned long *ot;
    int level;
    int press;

    gamed_over_state = 2;
    ot = D_800B4358[gv_buffer];
    if (work->time < 256) {
        vrover_draw(work, ot);
        vrover_fade(work, ot, work->time * 2);
        if (work->time == 120) {
            if (vrover_stream >= 0) {
                strctrl_start();
            }
            sound_send(0x1000003, 0);
        }
        if (work->time == 30) {
            if (command_alarm_flags & 0x10) {
                sound_play_with2(0, 63, 128);
            } else if (command_alarm_flags & 0xE0) {
                sound_play_with2(0, 63, 130);
            }
        }
        work->time += 3;
        if (work->time >= 256) {
            if (work->fly > 0) {
                work->time = 255;
            } else {
                actor_pause_mask |= 1;
                chanl_stop_render();
                DG_ReloadPalette();
                chanl_set_bg(0, 0, 0);
                dgd_vblanks = 2;
                work->time = 256;
                GM_GameStatus |= 0x4A6000;
            }
        }
    } else if (work->time == 256) {
        vrover_draw(work, ot);
        GM_GameStatus &= 0xA7FFFFFF;
        press = pads[2].press;
        if (press & 0x820) {
            work->time = 257;
            work->blink = 32;
            if (work->choice == 0) {
                sound_play_with2(0, 63, 102);
            } else {
                sound_play_with2(0, 63, 33);
            }
        } else {
            if (work->mode != 1) {
                if (work->choice == 0 && (press & 0x2000)) {
                    sound_play_with2(0, 63, 31);
                    work->choice = 1;
                    work->blink = 0;
                } else if (work->choice == 1 && (press & 0x8000)) {
                    sound_play_with2(0, 63, 31);
                    work->choice = 0;
                    work->blink = 0;
                }
            } else {
                work->choice = 1;
            }
            work->blink = (work->blink + 1) % 64;
        }
    } else {
        level = work->time - 256;
        if (level > 255) {
            level = 255;
        }
        vrover_fade(work, ot, level);
        vrover_draw(work, ot);
        work->time += 4;
        if (work->time >= 543) {
            work->time = 542;
            if (strctrl_status() == -1) {
                GV_DestroyActor(&work->head);
            }
        }
    }
}

void vrover_die(vrover_work *work)
{
    int value;

    actor_pause_mask &= ~1;
    chanl_resume_render();
    GM_StreamPlayStop();
    gamed_over_state = 0;
    if (work->choice == 0) {
        if (work->var) {
            value = parse_int(work->var);
            GM_ContinueStart();
            GCL_SetVar(work->var, value);
        } else {
            GM_ContinueStart();
        }
    } else {
        GM_SetArea(name_code((unsigned char *)vrover_area), vrover_area);
        gamed_stage_request = 129;
    }
}

void vrover_init_dirs(vrover_work *work)
{
    short *line;
    DVECTOR *dir;
    int n;

    n = vrover_lines[0];
    line = &vrover_lines[1];
    ((SVECTOR *)getScratchAddr(0))->vz = 0;
    for (dir = work->dirs; n > 0; line += 4, n--, dir++) {
        ((SVECTOR *)getScratchAddr(0))->vx = line[0] - line[2];
        ((SVECTOR *)getScratchAddr(0))->vy = line[1] - line[3];
        VectorNormalSS((SVECTOR *)getScratchAddr(0), (SVECTOR *)getScratchAddr(2));
        dir->vx = -((SVECTOR *)getScratchAddr(2))->vx / 8;
        dir->vy = -((SVECTOR *)getScratchAddr(2))->vy / 8;
    }
}

void *vrover_new(short mode, unsigned char *var)
{
    vrover_work *work;

    work = actor_new(0, sizeof(vrover_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)vrover_act, (actor_routine)vrover_die, vrover_file);
        work->fly = 1;
        work->time = 0;
        work->mode = mode;
        work->var = var;
        vrover_init_dirs(work);
        if (vrover_stream >= 0) {
            VoxStream(vrover_stream, 0x40000000);
        }
    }
    sound_send(0xFF0000FE, 0);
    sound_send(0x1FFFF0A, 0);
    sound_play_with2(0, 63, 15);
    dgd_vblanks = 3;
    GM_GameStatus |= 0x4000000;
    return work;
}

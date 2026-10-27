// The game over: GAME OVER drawn in shaded lines that break up in a wave, the screen faded out, then CONTINUE
// and EXIT to choose from; on going, the stage is begun again or the title (or init) loaded.
#include "sdk.h"
#include "actor.h"
#include "cache.h"
#include "chanl.h"
#include "dg.h"
#include "dgd.h"
#include "gamed.h"
#include "gcl.h"
#include "gmarea.h"
#include "gvd.h"
#include "palette.h"
#include "pad.h"
#include "resident.h"
#include "sound.h"
#include "strctrl.h"
#include "text.h"
#include "util.h"
#include "over.h"

extern int GM_GameStatus;               // gamed.c's
extern int gamed_over_state;
pad_state *GM_CurrentPadData;           // gamed.c defines it too: both reach it through $gp (docs/open-items.md)


int over_vox = -1;                      // the voice played with it, or -1 (the script's sound command, g)

// The letters' lines on screen, their count first: x0, y0, x1, y1 each; the last halfword pads it to a word.
short over_lines[1 + 120 * 4 + 1] = {
    120,
    37, 88, 25, 104, 25, 104, 31, 121, 31, 121, 40, 121, 40, 121, 32, 135,
    32, 135, 42, 135, 69, 88, 37, 88, 64, 96, 41, 96, 41, 96, 35, 104,
    35, 104, 38, 113, 38, 113, 45, 113, 62, 100, 45, 100, 45, 100, 40, 108,
    40, 108, 48, 108, 48, 108, 45, 113, 69, 88, 64, 96, 55, 121, 65, 121,
    74, 88, 84, 88, 67, 100, 85, 100, 69, 96, 85, 96, 67, 100, 55, 121,
    69, 96, 74, 88, 84, 88, 85, 96, 85, 100, 87, 121, 87, 121, 78, 121,
    73, 108, 77, 108, 78, 121, 77, 108, 73, 108, 65, 121, 62, 100, 42, 135,
    89, 121, 98, 121, 97, 88, 108, 88, 118, 88, 130, 88, 122, 121, 113, 121,
    113, 121, 117, 104, 117, 104, 108, 121, 108, 121, 103, 121, 103, 121, 102, 104,
    102, 104, 98, 121, 95, 96, 108, 96, 114, 96, 128, 96, 94, 100, 108, 100,
    112, 100, 127, 100, 97, 88, 95, 96, 94, 100, 89, 121, 108, 88, 108, 96,
    108, 100, 108, 108, 112, 100, 108, 108, 114, 96, 118, 88, 127, 100, 122, 121,
    128, 96, 130, 88, 134, 88, 156, 88, 126, 121, 148, 121, 132, 96, 154, 96,
    131, 100, 153, 100, 138, 107, 151, 107, 138, 107, 137, 113, 150, 113, 137, 113,
    134, 88, 132, 96, 131, 100, 126, 121, 150, 113, 148, 121, 151, 107, 153, 100,
    154, 96, 156, 88, 173, 121, 199, 121, 181, 88, 207, 88, 179, 96, 205, 96,
    187, 100, 184, 113, 184, 113, 192, 113, 195, 100, 192, 113, 207, 88, 205, 96,
    204, 100, 199, 121, 181, 88, 179, 96, 178, 100, 173, 121, 178, 100, 187, 100,
    195, 100, 204, 100, 213, 121, 224, 121, 241, 88, 231, 88, 210, 88, 219, 88,
    211, 96, 220, 96, 211, 100, 220, 100, 225, 100, 235, 100, 227, 96, 237, 96,
    225, 100, 221, 108, 231, 88, 227, 96, 235, 100, 224, 121, 237, 96, 241, 88,
    211, 100, 213, 121, 210, 88, 211, 96, 219, 88, 220, 96, 220, 100, 221, 108,
    244, 88, 266, 88, 236, 121, 258, 121, 242, 96, 264, 96, 241, 100, 263, 100,
    247, 113, 260, 113, 248, 108, 261, 108, 248, 108, 247, 113, 244, 88, 242, 96,
    241, 100, 236, 121, 263, 100, 261, 108, 260, 113, 258, 121, 266, 88, 264, 96,
    270, 88, 292, 88, 268, 96, 286, 96, 292, 88, 295, 97, 267, 100, 282, 100,
    275, 107, 277, 107, 262, 121, 272, 121, 275, 107, 272, 121, 277, 107, 285, 135,
    285, 135, 295, 135, 286, 106, 295, 135, 286, 106, 288, 106, 288, 106, 295, 97,
    282, 100, 286, 96, 267, 100, 262, 121, 268, 96, 270, 88, 67, 100, 55, 121,
    53, 125, 47, 135, 53, 125, 279, 125, 282, 135, 47, 135, 282, 135, 279, 125,
    0,
};

typedef struct {
    actor head;
    short wave;                         // the break-up's place along the lines, 0 when it is over
    short timer;                        // 0-255 fading out, 256 choosing, then going
    short choice;                       // 0 continue, 1 exit
    short blink;
    short can_continue;
    POLY_G4 polys[2][12];               // the break-up's pieces; once it is over, the words' sprites
    LINE_G2 lines[2][120];
    DR_TPAGE line_mode[2];
    TILE fade[2];
    DR_TPAGE fade_mode[2];
    DVECTOR normals[120];               // each line's direction, an eighth
} over_work;

void over_act(over_work *work);
void over_die(over_work *work);

// A word's sprite and its texture page from the texture named; returns the space after them.
char *over_word(SPRT *s, int x, int y, int name, unsigned long color, unsigned long *ot)
{
    dg_texture *tex;
    DR_TPAGE *tp;

    tex = text_get(name);
    s->x0 = x;
    s->y0 = y;
    s->u0 = tex->u;
    s->v0 = tex->v;
    s->w = tex->w + 1;
    s->h = tex->h + 1;
    s->clut = tex->clut;
    setlen(s, 4);
    *(unsigned long *)&s->r0 = color;
    setcode(s, 0x64);
    addPrim(ot, s);
    tp = (DR_TPAGE *)(s + 1);
    setlen(tp, 1);
    tp->code[0] = 0xE1000400 | (tex->tpage & 0x9FF);
    addPrim(ot, tp);
    return (char *)(tp + 1);
}

// A line's colour by its brightness, while the break-up is within 8 of it: from white to its own.
unsigned long over_color(int bright, int wave)
{
    int c, b;

    if (wave < 8) {
        c = 255;
        b = 128;
    } else {
        wave -= 8;
        if (wave > 8) {
            wave = 8;
        }
        b = 128 - wave * 16;
        c = 255 - (255 - bright) * wave / 8;
    }
    return b | c << 8 | c << 16;
}

// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
void over_draw(over_work *work, unsigned long *ot)
{
    short *lp;
    DVECTOR *normal;
    LINE_G2 *line;
    POLY_G4 *poly;
    int n, wave, moving, ox, oy, x0, y0, x1, y1, c0, c1, mx, my, px, py, t, c;
    unsigned long col1, col2;
    char *spr;

    lp = over_lines;
    n = *lp++;
    normal = work->normals;
    line = work->lines[gv_buffer];
    poly = work->polys[gv_buffer];
    wave = work->wave;
    if (wave > 0) {
        if (wave < n + 16) {
            work->wave = wave + 2;
        } else {
            work->wave = 0;
        }
    }
    moving = 1;
    if (wave == 0) {
        moving = 0;
        wave = 16;
    }
    for (; n > 0; n--) {
        ox = 0;
        oy = 0;
        if (moving) {
            if (wave < 8) {
                ox = normal->vx >> wave;
                oy = normal->vy >> wave;
                if (n % 4 == 2) {
                    ox = -ox;
                    oy = -oy;
                }
            }
            if (--wave < 0) {
                break;
            }
        }
        x0 = lp[0] + ox;
        y0 = lp[1] + oy;
        x1 = lp[2] + ox * 2;
        y1 = lp[3] + oy * 2;
        line->x0 = x0;
        line->y0 = y0;
        line->x1 = x1;
        line->y1 = y1;
        c0 = 255 - abs(x0 - 160);
        c1 = 255 - abs(x1 - 160);
        if (c0 > 255) {
            c0 = 255;
        }
        if (c1 > 255) {
            c1 = 255;
        }
        *(unsigned long *)&line->r0 = over_color(c0, wave);
        *(unsigned long *)&line->r1 = over_color(c1, wave);
        setlen(line, 4);
        setcode(line, 0x50);
        addPrim(ot, line);
        line++;
        if ((unsigned int)(wave - 8) < 6) {
            mx = (x0 + x1) / 2;
            my = (y0 + y1) / 2;
            px = -(normal->vy >> (wave - 6));
            py = normal->vx >> (wave - 6);
            poly->x0 = x1 - px;
            poly->y0 = y1 - py;
            poly->x1 = x0 - px;
            poly->y1 = y0 - py;
            poly->x2 = mx;
            poly->y2 = my;
            poly->x3 = x0 + px;
            poly->y3 = y0 + py;
            *(unsigned long *)&poly->r0 = 0;
            *(unsigned long *)&poly->r1 = 0;
            *(unsigned long *)&poly->r2 = 0x804000;
            *(unsigned long *)&poly->r3 = 0;
            setlen(poly, 8);
            setcode(poly, 0x3A);
            addPrim(ot, poly);
            poly++;
            poly->x0 = x1 - px;
            poly->y0 = y1 - py;
            poly->x1 = x1 + px;
            poly->y1 = y1 + py;
            poly->x2 = mx;
            poly->y2 = my;
            poly->x3 = x0 + px;
            poly->y3 = y0 + py;
            *(unsigned long *)&poly->r0 = 0;
            *(unsigned long *)&poly->r1 = 0;
            *(unsigned long *)&poly->r2 = 0x804000;
            *(unsigned long *)&poly->r3 = 0;
            setlen(poly, 8);
            setcode(poly, 0x3A);
            addPrim(ot, poly);
            poly++;
        }
        lp += 4;
        normal++;
    }
    setlen(&work->line_mode[gv_buffer], 1);
    work->line_mode[gv_buffer].code[0] = 0xE1000620;
    addPrim(ot, &work->line_mode[gv_buffer]);
    if (work->wave == 0) {
        t = work->blink;
        if (t > 32) {
            c = (64 - t) * 4;
        } else {
            c = t * 4;
        }
        c += 48;
        spr = (char *)work->polys[gv_buffer];
        if (work->can_continue) {
            if (work->choice == 0) {
                col1 = c << 8 | c << 16;
                col2 = 0x303000;
            } else {
                col1 = 0x303000;
                col2 = c << 8 | c << 16;
            }
            spr = over_word((SPRT *)spr, 70, 126, 26269, col1, ot);
            over_word((SPRT *)spr, 199, 126, 19866, col2, ot);
        } else {
            col2 = c << 8 | c << 16;
            work->choice = 1;
            over_word((SPRT *)spr, 128, 126, 19866, col2, ot);
        }
    }
}

// The screen darkened by level (to 255), a subtracting tile over it all.
void over_fade(over_work *work, unsigned long *ot, int level)
{
    TILE *tile;
    DR_TPAGE *tp;

    if (level > 255) {
        level = 255;
    }
    tile = &work->fade[gv_buffer];
    setlen(tile, 3);
    *(unsigned long *)&tile->r0 = level << 16 | level << 8 | level;
    setcode(tile, 0x62);
    tile->w = 320;
    tile->x0 = 0;
    tile->y0 = 0;
    tile->h = 240;
    addPrim(ot, tile);
    tp = &work->fade_mode[gv_buffer];
    setlen(tp, 1);
    tp->code[0] = 0xE1000640;
    addPrim(ot, tp);
}

// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
void over_act(over_work *work)
{
    unsigned long *ot;
    pad_state *pad;
    int level;

    ot = chanl_channels[2].ot[gv_buffer];
    if (actor_pause_mask & 8) {
        return;
    }
    if (work->timer < 256) {
        over_draw(work, ot);
        over_fade(work, ot, work->timer * 2);
        if (work->timer == 120) {
            if (over_vox >= 0) {
                strctrl_start();
            }
            DG_ReloadPalette();
        }
        work->timer += 3;
        if (work->timer >= 256) {
            if (work->wave > 0) {
                work->timer = 255;
            } else {
                actor_pause_mask |= 1;
                chanl_stop_render();
                DG_ReloadPalette();
                chanl_set_bg(0, 0, 0);
                dgd_vblanks = 2;
                work->timer = 256;
                GM_GameStatus |= 0x4A6000;
            }
        }
    } else if (work->timer == 256) {
        pad = GM_CurrentPadData;
        over_draw(work, ot);
        GM_GameStatus &= 0xA7FFFFFF;
        if (pad[2].press & 0x820) {
            work->timer = 257;
            work->blink = 32;
            if (work->choice == 0) {
                sound_play_with2(0, 63, 102);
            } else {
                sound_play_with2(0, 63, 33);
            }
        } else {
            if (work->can_continue) {
                if (work->choice == 0 && (pad[2].press & 0x2000)) {
                    sound_play_with2(0, 63, 31);
                    work->choice = 1;
                    work->blink = 0;
                } else if (work->choice == 1 && (pad[2].press & 0x8000)) {
                    sound_play_with2(0, 63, 31);
                    work->choice = 0;
                    work->blink = 0;
                }
            }
            work->blink = (work->blink + 1) % 64;
        }
    } else {
        level = work->timer - 256;
        if (level > 255) {
            level = 255;
        }
        over_fade(work, ot, level);
        over_draw(work, ot);
        work->timer += 4;
        if (work->timer >= 543) {
            work->timer = 542;
            if (strctrl_status() == -1) {
                GV_DestroyActor(&work->head);
            }
        }
    }
}

void over_die(over_work *work)
{
    char *area;

    actor_pause_mask &= ~1;
    chanl_resume_render();
    GM_StreamPlayStop();
    gamed_over_state = 0;
    if (work->choice == 0) {
        GM_ContinueStart();
    } else {
        if (var_link[2] & 0x20) {
            resident_reset();
            cache_clear();
            text_clear_resident();
            var_link[2] &= ~0x20;
            area = "init";
        } else {
            area = "title";
        }
        GM_SetArea(name_code((unsigned char *)area), area);
        gamed_stage_request = 129;
    }
}

// Each line's direction, from the scratchpad's VectorNormalSS: a 4096 long vector, an eighth of it, reversed.
void over_init_normals(over_work *work)
{
    short *lp;
    DVECTOR *normal;
    int n;

    n = over_lines[0];
    lp = &over_lines[1];
    ((SVECTOR *)0x1F800000)->vz = 0;
    normal = work->normals;
    for (; n > 0; n--) {
        ((SVECTOR *)0x1F800000)->vx = lp[0] - lp[2];
        ((SVECTOR *)0x1F800000)->vy = lp[1] - lp[3];
        VectorNormalSS((SVECTOR *)0x1F800000, (SVECTOR *)0x1F800008);
        normal->vx = -((SVECTOR *)0x1F800008)->vx / 8;
        normal->vy = -((SVECTOR *)0x1F800008)->vy / 8;
        lp += 4;
        normal++;
    }
}

void *over_new(int can_continue)
{
    over_work *work;

    work = actor_new(0, sizeof(over_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)over_act, (actor_routine)over_die, "over.c");
        work->wave = 1;
        work->timer = 0;
        work->can_continue = can_continue;
        over_init_normals(work);
        if (over_vox >= 0) {
            VoxStream(over_vox, 0x40000000);
        }
    }
    sound_send(0xFF000008, 0);
    sound_send(0xFF0000FE, 0);
    sound_send(0x1FFFF0B, 0);
    sound_play_with2(0, 63, 15);
    dgd_vblanks = 3;
    GM_GameStatus |= 0x4000000;
    return work;
}

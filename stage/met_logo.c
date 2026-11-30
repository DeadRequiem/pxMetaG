// The menus' logo (title, abst, change, demosel): the screen darkens while its 108 lines fly in, then a label
// brightens; once the caller's flag is 1 the logo fades out and it ends when no stream plays.
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "sound.h"
#include "strctrl.h"
#include "dgd.h"

typedef struct {
    actor head;
    short fly;                          // frames of the lines' flight, 0 when they are in
    short time;
    short glow;                         // the label's frames, to 40
    POLY_G4 glows[2][12];               // by buffer; the label uses them once the lines are in
    LINE_G2 lines[2][108];
    DR_TPAGE mode_lines[2];
    TILE fade[2];
    DR_TPAGE mode_fade[2];
    DVECTOR dirs[108];                  // each line's direction, an eighth of a unit
    int lit;                            // the label is at full light
    int *done;                          // the caller's: 1 to fade out
} met_logo_work;

extern unsigned long *D_800B4358[2];    // chanl_channels[2].ot
extern int gv_buffer;
// In each stage's data:
extern short met_logo_lines[];          // the count, then x0, y0, x1, y1 per line
extern char met_logo_file[];            // "met_logo.c"

// A label's packets: the texture as a sprite, and its blending.
typedef struct {
    SPRT sprt;
    DR_TPAGE tpage;
} met_logo_label_pack;

// A label: the texture named code as a sprite at (x, y) in colour, added to ot with its blending; the next pack.
POLY_G4 *met_logo_label(POLY_G4 *pack, int x, int y, int code, int colour, unsigned long *ot)
{
    met_logo_label_pack *p;
    dg_texture *tex;

    p = (met_logo_label_pack *)pack;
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
int met_logo_colour(int level, int step)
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

// The lines (each in turn, flying in; every fourth from the other side), their glows and, once in, the label.
void met_logo_draw(met_logo_work *work, unsigned long *ot)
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
    int level;

    line = met_logo_lines;
    dir = work->dirs;
    n = *line++;
    k = work->fly;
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
        *(int *)&l->r0 = met_logo_colour(a, k);
        *(int *)&l->r1 = met_logo_colour(b, k);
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
        level = (unsigned short)work->glow << 16;
        if (work->lit) {
            a = 160;
        } else {
            a = level >> 14;            // glow * 4
        }
        if (work->glow == 40) {
            work->lit = 1;
        }
        met_logo_label(work->glows[gv_buffer], 106, 126, 0x3F37, a << 8 | a << 16, ot);
    }
}

void met_logo_fade(met_logo_work *work, unsigned long *ot, int level)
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

void met_logo_act(met_logo_work *work)
{
    unsigned long *ot;
    int level;

    dgd_vblanks = 3;
    ot = D_800B4358[gv_buffer];
    if (work->time < 256) {
        met_logo_draw(work, ot);
        met_logo_fade(work, ot, work->time);
        work->time += 3;
        if (work->time >= 256) {
            if (work->fly > 0) {
                work->time = 255;
            } else {
                work->time = 256;
                sound_play_with(0, 63, 123);
            }
        }
    } else if (work->time == 256) {
        met_logo_draw(work, ot);
        if (!work->lit) {
            work->glow++;
        }
        if (*work->done == 1) {
            work->time = 257;
            work->glow = 32;
        }
    } else {
        level = work->time - 256;
        if (level > 255) {
            level = 255;
        }
        met_logo_fade(work, ot, level);
        met_logo_draw(work, ot);
        work->time += 4;
        if (work->time >= 543) {
            work->time = 542;
            if (strctrl_status() == -1) {
                GV_DestroyActor(&work->head);
            }
        }
    }
}

void met_logo_die(met_logo_work *work)
{
    dgd_vblanks = 2;
}

void met_logo_init_dirs(met_logo_work *work)
{
    short *line;
    DVECTOR *dir;
    int n;

    n = met_logo_lines[0];
    line = &met_logo_lines[1];
    ((SVECTOR *)getScratchAddr(0))->vz = 0;
    for (dir = work->dirs; n > 0; line += 4, n--, dir++) {
        ((SVECTOR *)getScratchAddr(0))->vx = line[0] - line[2];
        ((SVECTOR *)getScratchAddr(0))->vy = line[1] - line[3];
        VectorNormalSS((SVECTOR *)getScratchAddr(0), (SVECTOR *)getScratchAddr(2));
        dir->vx = -((SVECTOR *)getScratchAddr(2))->vx / 8;
        dir->vy = -((SVECTOR *)getScratchAddr(2))->vy / 8;
    }
}

void *met_logo_new(int *done)
{
    met_logo_work *work;

    work = actor_new(1, sizeof(met_logo_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)met_logo_act, (actor_routine)met_logo_die, met_logo_file);
        work->fly = 1;
        work->time = 0;
        work->glow = 0;
        work->lit = 0;
        work->done = done;
        dgd_vblanks = 3;
        sound_send(0xFF0000FE, 0);
        sound_send(0x1FFFF0B, 0);
        sound_play_with(0, 63, 15);
        met_logo_init_dirs(work);
    }
    return work;
}

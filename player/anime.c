// Sprites that a byte script animates (0x8005F66C-0x80061E70): an actor drawing a few textured squares
// (POLY_FT4), each part moved and changed by its own script. A preset (anime_def) gives the texture and its grid of
// cells, the size, blending and shade, and the scripts; the makers at the start fill a preset's parts and make one.
// A command is a byte (bit 0x80: its values are random, below them), then its values, two bytes each, big-endian.
// Commands return 0 to go on with the next, 1 to end the part's frame.

#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "prim.h"
#include "chanl.h"
#include "geom.h"
#include "util.h"
#include "light.h"
#include "sound.h"
#include "error.h"
#include "gvd.h"
#include "control.h"
#include "gamed.h"
#include "anime.h"

typedef struct {
    int time;                           // frames left to wait
    int frame;                          // cell
    SVECTOR step;
    unsigned char r, g, b;
    unsigned char depth;                // repeats open, less 1 (255 none)
    unsigned char *start;
    unsigned char *pc;
    short counts[4];                    // per repeat
    unsigned char *loops[4];            // where each repeat goes back to
} anime_item;

typedef struct {
    actor head;
    dg_texture *tex;
    dg_prim *prim;
    short size[4];                      // half width, half height, width, height: prim_make's rectangle
    MATRIX *follow;
    int map;
    unsigned char redraw;               // a bit per buffer (1, 2) whose packets get their cell again
    short cols;
    short rows;
    short frames;
    short abr;
    short n;
    short ot_offset;
    SVECTOR *pos;                       // per part, after the items
    anime_item items[1];
} anime_work;

typedef int (*anime_command)(anime_work *work, int i);

extern SVECTOR zero_vector;
extern anime_def anime_def_shell;
extern anime_def anime_def_smoke;
extern anime_def anime_def_flash;
extern anime_def anime_def_long_flash;
extern anime_def anime_def_flash_unlit;
extern anime_def anime_def_muzzle_flash;
extern anime_def anime_def_magazine;
extern anime_def anime_def_smoke_burst;
extern anime_def anime_def_launch_smoke;
extern anime_def anime_def_claymore;
extern anime_def anime_def_small_explosion;
extern anime_def anime_def_cigarette;
// anime_muzzle_smoke's calls; the commands' routines follow, as if this were 0's.
extern int anime_commands;

// Preset 0x800A18B4 at the matrix's place, one of its first three cells at random.
void anime_muzzle_flash(MATRIX *m)
{
    anime_part part;
    int r;
    anime_def *def;

    part.pos.vx = m->t[0];
    part.pos.vy = m->t[1];
    part.pos.vz = m->t[2];
    part.step = zero_vector;
    part.script = 0;
    part.frame = 0;
    r = rand_below(16);
    if (r >= 5) {
        part.frame = 2;
    } else if (r > 0) {
        part.frame = 1;
    } else {
        part.frame = 0;
    }
    def = &anime_def_muzzle_flash;
    def->parts = &part;
    anime_new(0, 0, def);
}

// Preset 0x800A1828 near the matrix every third call (or with force), and 0x800A1844 in front of it:
// with gamed_flags 0x810 on half the calls at random, else every fifth call (or with force).
void anime_muzzle_smoke(MATRIX *m, int force)
{
    anime_part part;
    MATRIX rot;
    SVECTOR v;
    int a, b;
    anime_def *def;
    anime_part *p;

    a = 3;
    b = 5;
    p = &part;
    part.pos.vx = m->t[0];
    part.pos.vy = m->t[1];
    part.pos.vz = m->t[2];
    if (anime_commands % a == 0 || force) {
        v.vx = rand_below(32) - 100;
        v.vy = rand_below(16) - 10;
        v.vz = rand_below(16) + 40;
        geom_set_matrix(m);
        geom_move(&v);
        ReadRotMatrix(&rot);
        part.step.vx = rot.t[0] - m->t[0];
        part.step.vy = rot.t[1] - m->t[1];
        part.step.vz = rot.t[2] - m->t[2];
        part.script = 0;
        part.frame = 0;
        def = &anime_def_shell;
        def->parts = p;
        anime_new(0, 0, def);
    }
    if ((rand_below(8) >= 4 && gamed_flags == 2064) ||
        ((anime_commands % b == 0 || force) && gamed_flags != 2064)) {
        p = &part;
        v.vx = 0;
        v.vy = 0;
        v.vz = 0;
        geom_set_matrix(m);
        geom_move(&v);
        ReadRotMatrix(&rot);
        part.pos.vx = rot.t[0];
        part.pos.vy = rot.t[1];
        part.pos.vz = rot.t[2];
        v.vx = 0;
        v.vy = -10;
        v.vz = rand_below(8);
        geom_move(&v);
        ReadRotMatrix(&rot);
        part.script = 0;
        part.frame = 0;
        def = &anime_def_smoke;
        def->parts = p;
        part.step.vx = rot.t[0] - part.pos.vx;
        part.step.vy = rot.t[1] - part.pos.vy;
        part.step.vz = rot.t[2] - part.pos.vz;
        anime_new(0, 0, def);
    }
    if (anime_commands++ >= b * a - 1) {
        anime_commands = 0;
    }
}

// Preset 0x800A1828 above the matrix, then three of 0x800A1860 higher up (kind other than 1) or one of
// 0x800A1844 at m2 (kind 1), then 0x800A1844 at the matrix.
void anime_socom_flash(MATRIX *m, MATRIX *m2, int kind)
{
    anime_part part;
    MATRIX rot;
    SVECTOR v;
    int r;
    anime_def *def;
    anime_part *p;

    p = &part;
    v.vx = 0;
    v.vy = -130;
    v.vz = 0;
    geom_set_matrix(m);
    geom_move(&v);
    ReadRotMatrix(&rot);
    part.pos.vx = rot.t[0];
    part.pos.vy = rot.t[1];
    part.pos.vz = rot.t[2];
    v.vx = rand_below(32) - 100;
    v.vy = rand_below(32) + 15;
    v.vz = rand_below(64) + 100;
    geom_move(&v);
    ReadRotMatrix(&rot);
    part.script = 1;
    part.frame = 0;
    def = &anime_def_shell;
    def->parts = p;
    part.step.vx = rot.t[0] - part.pos.vx;
    part.step.vy = rot.t[1] - part.pos.vy;
    part.step.vz = rot.t[2] - part.pos.vz;
    anime_new(0, 0, def);
    if (kind != 1) {
        part.step = zero_vector;
        r = rand_below(16);
        if (r >= 7) {
            part.frame = 3;
        } else if (r >= 5) {
            part.frame = 2;
        } else if (r >= 3) {
            part.frame = 1;
        } else {
            part.frame = 0;
        }
        def = &anime_def_flash;
        def->parts = &part;
        v.vx = 0;
        v.vy = -270;
        v.vz = 0;
        geom_set_matrix(m);
        geom_move(&v);
        ReadRotMatrix(&rot);
        p->pos.vx = rot.t[0];
        p->pos.vy = rot.t[1];
        p->pos.vz = rot.t[2];
        part.script = 0;
        anime_new(0, 0, def);
        v.vx = 0;
        v.vy = -370;
        v.vz = 0;
        geom_set_matrix(m);
        geom_move(&v);
        ReadRotMatrix(&rot);
        p->pos.vx = rot.t[0];
        p->pos.vy = rot.t[1];
        p->pos.vz = rot.t[2];
        part.script = 1;
        anime_new(0, 0, def);
        v.vx = 0;
        v.vy = -420;
        v.vz = 0;
        geom_set_matrix(m);
        geom_move(&v);
        ReadRotMatrix(&rot);
        p->pos.vx = rot.t[0];
        p->pos.vy = rot.t[1];
        p->pos.vz = rot.t[2];
        part.script = 2;
        anime_new(0, 0, def);
    } else {
        geom_set_matrix(m2);
        v.vx = 0;
        v.vy = 0;
        v.vz = 0;
        geom_move(&v);
        ReadRotMatrix(&rot);
        part.pos.vx = rot.t[0];
        part.pos.vy = rot.t[1];
        part.pos.vz = rot.t[2];
        v.vx = 0;
        v.vy = -10;
        v.vz = rand_below(8);
        geom_move(&v);
        ReadRotMatrix(&rot);
        part.script = 2;
        def = &anime_def_smoke;
        def->parts = p;
        part.step.vx = rot.t[0] - part.pos.vx;
        part.step.vy = rot.t[1] - part.pos.vy;
        part.step.vz = rot.t[2] - part.pos.vz;
        anime_new(0, 0, def);
    }
    geom_set_matrix(m);
    p = &part;
    v.vx = 0;
    v.vy = 0;
    v.vz = 0;
    geom_move(&v);
    ReadRotMatrix(&rot);
    part.pos.vx = rot.t[0];
    part.pos.vy = rot.t[1];
    part.pos.vz = rot.t[2];
    v.vx = 0;
    v.vy = 0;
    v.vz = rand_below(8);
    geom_move(&v);
    ReadRotMatrix(&rot);
    part.script = 0;
    def = &anime_def_smoke;
    def->parts = p;
    part.step.vx = rot.t[0] - part.pos.vx;
    part.step.vy = rot.t[1] - part.pos.vy;
    part.step.vz = rot.t[2] - part.pos.vz;
    anime_new(0, 0, def);
}

// Preset 0x800A18D0 at the matrix's place, script 0 or 1 at random.
void anime_magazine_drop(MATRIX *m)
{
    anime_part part;
    anime_def *def;

    part.pos.vx = m->t[0];
    part.pos.vy = m->t[1];
    part.pos.vz = m->t[2];
    part.step = zero_vector;
    part.script = rand_below(2);
    part.frame = 0;
    def = &anime_def_magazine;
    def->parts = &part;
    anime_new(0, 0, def);
}

// Preset 0x800A1908 1500 up the matrix's y axis.
void anime_launch_smoke(MATRIX *m)
{
    SVECTOR v;
    SVECTOR out;
    MATRIX mat;
    anime_part part;
    anime_def *def;

    mat = *m;
    v.vx = 0;
    v.vy = -1500;
    v.vz = 0;
    ApplyMatrixSV(&mat, &v, &out);
    part.pos.vx = out.vx + m->t[0];
    part.pos.vy = out.vy + m->t[1];
    part.pos.vz = out.vz + m->t[2];
    part.step.vx = 0;
    part.step.vy = 0;
    part.step.vz = 0;
    part.script = 0;
    part.frame = 0;
    def = &anime_def_launch_smoke;
    def->parts = &part;
    anime_new(0, 0, def);
}

// Preset 0x800A1924: three parts thrown out from pos around rot's turn, and a fourth that stays.
void anime_claymore_flash(SVECTOR *pos, SVECTOR *rot)
{
    SVECTOR v;
    SVECTOR r;
    anime_part parts[4];
    int i;
    anime_def *def;

    r.vx = rot->vx;
    r.vy = rot->vy - 448;
    r.vz = rot->vz;
    v.vx = 0;
    v.vy = 30;
    for (i = 0; i < 3; i++) {
        v.vz = rand_below(64) + 150;
        parts[i].pos = *pos;
        r.vy += 128;
        geom_place(pos, &r);
        geom_rotate(&v, &parts[i].step, 1);
        parts[i].script = 0;
        parts[i].frame = 0;
    }
    parts[3].pos = *pos;
    parts[3].step = zero_vector;
    parts[3].script = 1;
    parts[3].frame = 0;
    def = &anime_def_claymore;
    def->parts = parts;
    anime_new(0, 0, def);
}

// Preset 0x800A18EC: eight parts thrown out from pos all round.
void anime_smoke_burst(SVECTOR *pos)
{
    SVECTOR rot;
    SVECTOR v;
    SVECTOR out;
    MATRIX mat;
    anime_part parts[8];
    int i;
    anime_def *def;

    rot.vx = 0;
    rot.vz = 0;
    v.vx = 0;
    v.vy = 0;
    for (i = 0; i < 8; i++) {
        rot.vy = i << 9;
        v.vz = rand_around(16) + 40;
        parts[i].frame = 0;
        parts[i].pos = *pos;
        parts[i].script = 0;
        RotMatrixYXZ(&rot, &mat);
        ApplyMatrixSV(&mat, &v, &out);
        parts[i].step.vx = out.vx;
        parts[i].step.vy = out.vy;
        parts[i].step.vz = out.vz;
    }
    def = &anime_def_smoke_burst;
    def->parts = parts;
    anime_new(0, 0, def);
}

// As anime_muzzle_flash with preset 0x800A1860.
void anime_small_flash(MATRIX *m)
{
    anime_part part;
    int r;
    anime_def *def;

    part.pos.vx = m->t[0];
    part.pos.vy = m->t[1];
    part.pos.vz = m->t[2];
    part.step = zero_vector;
    part.script = 0;
    part.frame = 0;
    r = rand_below(16);
    if (r >= 5) {
        part.frame = 2;
    } else if (r > 0) {
        part.frame = 1;
    } else {
        part.frame = 0;
    }
    def = &anime_def_flash;
    def->parts = &part;
    anime_new(0, 0, def);
}

// Preset 0x800A1908 at the matrix's place.
void anime_smoke_puff(MATRIX *m)
{
    SVECTOR v;
    SVECTOR out;
    MATRIX mat;
    anime_part part;
    anime_def *def;

    mat = *m;
    v.vx = 0;
    v.vy = 0;
    v.vz = 0;
    ApplyMatrixSV(&mat, &v, &out);
    part.pos.vx = out.vx + m->t[0];
    part.pos.vy = out.vy + m->t[1];
    part.pos.vz = out.vz + m->t[2];
    part.step.vx = 0;
    part.step.vy = 0;
    part.step.vz = 0;
    part.script = 0;
    part.frame = 0;
    def = &anime_def_launch_smoke;
    def->parts = &part;
    anime_new(0, 0, def);
}

// Three of preset 0x800A187C along the matrix's z axis (300, 750, 990), with one cell of four at random.
void anime_long_flash(MATRIX *m)
{
    anime_part part;
    SVECTOR v;
    MATRIX rot;
    int r;
    anime_def *def;
    SVECTOR *pos;

    pos = &part.pos;
    part.step = zero_vector;
    r = rand_below(16);
    if (r >= 7) {
        part.frame = 3;
    } else if (r >= 5) {
        part.frame = 2;
    } else if (r >= 3) {
        part.frame = 1;
    } else {
        part.frame = 0;
    }
    def = &anime_def_long_flash;
    def->parts = &part;
    v.vx = 0;
    v.vy = 0;
    v.vz = 300;
    geom_set_matrix(m);
    geom_move(&v);
    ReadRotMatrix(&rot);
    pos->vx = rot.t[0];
    pos->vy = rot.t[1];
    pos->vz = rot.t[2];
    part.script = 0;
    anime_new(0, 0, def);
    v.vx = 0;
    v.vy = 0;
    v.vz = 750;
    geom_set_matrix(m);
    geom_move(&v);
    ReadRotMatrix(&rot);
    pos->vx = rot.t[0];
    pos->vy = rot.t[1];
    pos->vz = rot.t[2];
    part.script = 1;
    anime_new(0, 0, def);
    v.vx = 0;
    v.vy = 0;
    v.vz = 990;
    geom_set_matrix(m);
    geom_move(&v);
    ReadRotMatrix(&rot);
    pos->vx = rot.t[0];
    pos->vy = rot.t[1];
    pos->vz = rot.t[2];
    part.script = 2;
    anime_new(0, 0, def);
}

// Preset 0x800A1940 at pos.
void anime_small_explosion(SVECTOR *pos)
{
    anime_part part;
    anime_def *def;

    memset(&part, 0, sizeof(part));
    part.pos = *pos;
    def = &anime_def_small_explosion;
    def->parts = &part;
    anime_new(0, 0, def);
}

// Three of preset 0x800A1860 up the matrix (270, 370, 420), with one cell of four at random.
void anime_flash_column(MATRIX *m)
{
    SVECTOR v;
    anime_part part;
    anime_def *def;

    part.step = zero_vector;
    def = &anime_def_flash;
    def->parts = &part;
    part.frame = rand_below(4);
    v.vx = 0;
    v.vy = -270;
    v.vz = 0;
    geom_set_matrix(m);
    geom_transform(&v, &part.pos, 1);
    part.script = 0;
    anime_new(0, 0, def);
    v.vx = 0;
    v.vy = -370;
    v.vz = 0;
    geom_set_matrix(m);
    geom_transform(&v, &part.pos, 1);
    part.script = 1;
    anime_new(0, 0, def);
    v.vx = 0;
    v.vy = -420;
    v.vz = 0;
    geom_set_matrix(m);
    geom_transform(&v, &part.pos, 1);
    part.script = 2;
    anime_new(0, 0, def);
}

// Preset 0x800A195C at pos, moving in a direction that turns with gv_frame_count.
void anime_cigarette_smoke(SVECTOR *pos)
{
    SVECTOR rot;
    SVECTOR v;
    anime_part part;
    anime_def *def;

    rot = zero_vector;
    rot.vy = gv_frame_count << 7;
    part.pos = *pos;
    v.vx = 0;
    v.vy = rand_below(2) + 10;
    v.vz = 2;
    geom_place(&zero_vector, &rot);
    geom_transform(&v, &part.step, 1);
    part.script = 0;
    def = &anime_def_cigarette;
    def->parts = &part;
    anime_new(0, 0, def);
}

// Preset 0x800A1898 at pos, with one cell of four at random.
void anime_flash_unlit(SVECTOR *pos)
{
    anime_part part;
    anime_def *def;

    part.pos = *pos;
    part.step.vx = 0;
    part.step.vy = 0;
    part.step.vz = 0;
    part.script = 0;
    part.frame = rand_below(4);
    def = &anime_def_flash_unlit;
    def->parts = &part;
    anime_new(0, 0, def);
}

// Texture coordinates of cell frame (rows of cols cells), and the blending, into a packet.
void anime_set_cell(POLY_FT4 *pk, dg_texture *tex, int frame, anime_work *work)
{
    int row, col;
    short n;
    unsigned short x;

    row = frame / work->cols;
    col = frame % work->cols;
    n = tex->w + 1;
    x = tex->u;
    pk->u0 = pk->u2 = x + (n * col) / work->cols;
    pk->u1 = pk->u3 = x + (n * (col + 1)) / work->cols - 1;
    n = tex->h + 1;
    x = tex->v;
    pk->v0 = pk->v1 = x + (n * row) / work->rows;
    pk->v2 = pk->v3 = x + (n * (row + 1)) / work->rows - 1;
    pk->tpage = tex->tpage;
    pk->clut = tex->clut;
    if ((work->abr & 0xFFFC) == 0) {
        pk->tpage &= ~0x60;
        pk->tpage |= work->abr << 5;
    }
}

// Part i's packet in this buffer, when the buffer's bit is set: with part 0's cell, whichever part i is.
void anime_update_cell(anime_work *work, int i)
{
    if (work->redraw & (gv_buffer + 1)) {
        anime_set_cell((POLY_FT4 *)work->prim->packs[gv_buffer] + i, work->tex, work->items[0].frame, work);
        work->redraw &= ~(gv_buffer + 1);
    }
}

// A big-endian value; with flags 0x80 a random one below it (above it, if negative).
short anime_read_value(unsigned char *p, int flags)
{
    short v;

    v = (p[0] << 8) | p[1];
    if (flags & 0x80) {
        if (v < 0) {
            return -(rand() % -v);
        }
        return rand() % v;
    }
    return v;
}

void anime_read_vector(SVECTOR *v, unsigned char *p, int flags)
{
    v->vx = anime_read_value(p, flags);
    v->vy = anime_read_value(p + 2, flags);
    v->vz = anime_read_value(p + 4, flags);
}

void anime_add_vector(SVECTOR *v, unsigned char *p, int flags)
{
    v->vx += anime_read_value(p, flags);
    v->vy += anime_read_value(p + 2, flags);
    v->vz += anime_read_value(p + 4, flags);
}

// Command 1: the cell (255 the next, 254 one at random).
int anime_cmd_cell(anime_work *work, int i)
{
    anime_item *item;
    int f;

    item = &work->items[i];
    f = item->pc[1];
    if (f == 255) {
        if (++item->frame >= work->frames) {
            item->frame = 0;
        }
    } else if (f == 254) {
        item->frame = rand() % work->frames;
    } else {
        item->frame = f;
    }
    work->redraw = 3;
    item->pc += 2;
    return 0;
}

// Command 2: frames to wait.
int anime_cmd_wait(anime_work *work, int i)
{
    anime_item *item;

    item = &work->items[i];
    item->time = anime_read_value(item->pc + 1, item->pc[0]);
    item->pc += 3;
    return 1;
}

// Command 3.
int anime_cmd_place(anime_work *work, int i)
{
    anime_item *item;

    item = &work->items[i];
    anime_read_vector(&work->pos[i], item->pc + 1, item->pc[0]);
    item->pc += 7;
    return 0;
}

// Command 4.
int anime_cmd_move(anime_work *work, int i)
{
    anime_item *item;

    item = &work->items[i];
    anime_add_vector(&work->pos[i], item->pc + 1, item->pc[0]);
    item->pc += 7;
    return 0;
}

// Command 5.
int anime_cmd_step(anime_work *work, int i)
{
    anime_item *item;

    item = &work->items[i];
    anime_read_vector(&item->step, item->pc + 1, item->pc[0]);
    item->pc += 7;
    return 0;
}

// Command 6.
int anime_cmd_add_step(anime_work *work, int i)
{
    anime_item *item;

    item = &work->items[i];
    anime_add_vector(&item->step, item->pc + 1, item->pc[0]);
    item->pc += 7;
    return 0;
}

// Command 7: blending for both buffers' packets (4 or more none).
int anime_cmd_blend(anime_work *work, int i)
{
    anime_item *item;
    POLY_FT4 *pk;
    int j;

    item = &work->items[i];
    work->abr = item->pc[1];
    if ((work->abr & ~3) == 0) {
        for (j = 0; j < 2; j++) {
            pk = (POLY_FT4 *)work->prim->packs[j];
            pk += i;
            pk->code |= 2;
            pk->tpage &= ~0x60;
            pk->tpage |= work->abr << 5;
        }
    } else {
        for (j = 0; j < 2; j++) {
            pk = (POLY_FT4 *)work->prim->packs[j];
            pk += i;
            pk->code &= ~2;
        }
    }
    item->pc += 2;
    return 0;
}

// Command 8: added to the colour.
int anime_cmd_color(anime_work *work, int i)
{
    anime_item *item;
    unsigned char c[3];
    unsigned char *p;
    int k;

    item = &work->items[i];
    p = item->pc;
    for (k = 0; k < 3; k++) {
        c[k] = *++p;
    }
    item->r += c[0];
    item->g += c[1];
    item->b += c[2];
    item->pc += 4;
    return 0;
}

// Each part's colour into this buffer's packets.
void anime_put_colors(anime_work *work)
{
    anime_item *item;
    POLY_FT4 *pk;
    int i;

    pk = (POLY_FT4 *)work->prim->packs[gv_buffer];
    item = work->items;
    for (i = work->n; i > 0; i--, pk++, item++) {
        pk->r0 = item->r;
        pk->g0 = item->g;
        pk->b0 = item->b;
    }
}

// Command 9: a light at the part (light_add, radius 512).
int anime_cmd_light(anime_work *work, int i)
{
    anime_item *item;

    item = &work->items[i];
    light_add(&work->pos[i], 512, anime_read_value(item->pc + 1, 0));
    item->pc += 3;
    return 0;
}

// Command 10: added to the size.
int anime_cmd_grow(anime_work *work, int i)
{
    anime_item *item;
    short d[2];
    unsigned char *p;
    int k;

    item = &work->items[i];
    p = item->pc + 1;
    for (k = 0; k < 2; k++) {
        d[k] = anime_read_value(p, 0);
        p += 2;
    }
    work->size[2] += d[0];
    work->size[3] += d[1];
    work->size[0] = work->size[2] / 2;
    work->size[1] = work->size[3] / 2;
    item->pc += 5;
    return 0;
}

// Command 11: a sound at the part.
int anime_cmd_sound(anime_work *work, int i)
{
    anime_item *item;

    item = &work->items[i];
    sound_play_at(&work->pos[i], item->pc[1]);
    item->pc += 2;
    return 0;
}

// Command 12: repeat from here, the value times (0 for ever).
int anime_cmd_repeat(anime_work *work, int i)
{
    anime_item *item;
    short v;
    int d;

    item = &work->items[i];
    v = anime_read_value(item->pc + 1, 0);
    d = ++item->depth;
    item->pc += 3;
    item->counts[d] = v;
    item->loops[d] = item->pc;
    return 0;
}

// Command 13: back to the repeat's start until its count is done.
int anime_cmd_again(anime_work *work, int i)
{
    anime_item *item;
    int d;
    short c;

    item = &work->items[i];
    d = item->depth;
    c = --item->counts[d];
    if (c > 0) {
        item->pc = item->loops[d];
    } else if (c == 0) {
        item->depth--;
        item->pc++;
    } else {
        item->pc = item->loops[d];
    }
    return 0;
}

// Command 14: the script again, from the next frame.
int anime_cmd_restart(anime_work *work, int i)
{
    anime_item *item;

    item = &work->items[i];
    item->pc = item->start;
    return 1;
}

// Command 15.
int anime_cmd_end(anime_work *work, int i)
{
    work->prim->flags |= 0x100;
    GV_DestroyActor(&work->head);
    return 1;
}

void anime_step(SVECTOR *pos, anime_item *item)
{
    pos->vx += item->step.vx;
    pos->vy += item->step.vy;
    pos->vz += item->step.vz;
}

// Runs each part's commands until one waits; an unknown command ends the actor.
void anime_act(anime_work *work)
{
    anime_item *item;
    SVECTOR *pos;
    int i;
    unsigned int cmd;

    item = work->items;
    work->prim->flags &= ~0x100;
    pos = work->pos;
    for (i = 0; i < work->n; i++, item++) {
        if (item->time <= 0) {
            do {
                cmd = *item->pc & 0x7F;
                if (cmd >= 16) {
                    fprintf(1, " SCRIPT ACT ERR!! \n");
                    GV_DestroyActor(&work->head);
                    break;
                }
            } while (!((anime_command *)&anime_commands)[cmd](work, i));
        }
        anime_step(pos, item);
        anime_update_cell(work, i);
        pos++;
        item->time--;
    }
    anime_put_colors(work);
    GM_CurrentMap = work->map;
    if (work->follow) {
        geom_set_matrix(work->follow);
        geom_read_matrix_2(&work->prim->world);
    }
}

void anime_die(anime_work *work)
{
    dg_prim *prim;

    prim = work->prim;
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
}

// Each part's script from the preset's.
int anime_set_scripts(anime_work *work, anime_def *def)
{
    unsigned char *scripts[4];
    unsigned char *p;
    anime_part *part;
    anime_item *item;
    int n, i;

    p = def->scripts;
    n = p[2];
    if (n >= 5) {
        assertion_failed("anime.c", 695);
    }
    p += 3;
    for (i = 0; i < n; i++) {
        scripts[i] = def->scripts + ((p[0] << 8) + p[1]);
        p += 2;
    }
    part = def->parts;
    item = work->items;
    for (i = 0; i < work->n; item++, part++, i++) {
        if (part->script > n) {
            assertion_failed("anime.c", 709);
        }
        item->pc = item->start = scripts[part->script];
    }
    return 0;
}

// Both buffers' packets: cell, blending and shade.
void anime_init_packs(anime_work *work, int shade)
{
    POLY_FT4 *packs[2];
    dg_texture *tex;
    dg_prim *prim;
    anime_item *item;
    POLY_FT4 *pk;
    int i, j, col, row;
    int ot;
    short n;
    unsigned short x;

    prim = work->prim;
    tex = work->tex;
    packs[0] = (POLY_FT4 *)prim->packs[0];
    packs[1] = (POLY_FT4 *)prim->packs[1];
    ot = work->ot_offset;
    prim->ot_offset = ot;
    item = work->items;
    for (i = 0; i < work->n; item++, i++) {
        row = item->frame / work->cols;
        col = item->frame % work->cols;
        for (j = 0; j < 2; j++) {
            pk = packs[j] + i;
            setlen(pk, 9);
            setcode(pk, 0x2C);
            n = tex->w + 1;
            x = tex->u;
            pk->u0 = pk->u2 = x + (n * col) / work->cols;
            pk->u1 = pk->u3 = x + (n * (col + 1)) / work->cols - 1;
            n = tex->h + 1;
            x = tex->v;
            pk->v0 = pk->v1 = x + (n * row) / work->rows;
            pk->v2 = pk->v3 = x + (n * (row + 1)) / work->rows - 1;
            pk->tpage = tex->tpage;
            pk->clut = tex->clut;
            if ((work->abr & 0xFFFC) == 0) {
                pk->code |= 2;
                pk->tpage &= ~0x60;
                pk->tpage |= work->abr << 5;
            } else {
                pk->code &= ~2;
            }
            pk->r0 = shade;
            pk->g0 = shade;
            pk->b0 = shade;
        }
    }
}

// prim_make, the primitive queued in its channel and shown in the current maps.
static __inline__ dg_prim *anime_get_prim(int flags, int n, int chanl, SVECTOR *v, void *extra)
{
    dg_prim *prim;

    prim = prim_make(flags, n, chanl, v, extra);
    if (prim) {
        chanl_queue_prim(prim);
        prim->groups = GM_CurrentMap;
    }
    return prim;
}

// From the preset; -1 without a primitive.
int anime_init(anime_work *work, int map, anime_def *def)
{
    dg_prim *prim;
    anime_part *part;
    anime_item *item;
    anime_item *p;
    int n, i;

    work->redraw = 3;
    work->map = map;
    work->cols = def->cols;
    work->rows = def->rows;
    work->frames = def->frames;
    work->abr = def->abr;
    n = def->n;
    work->n = n;
    work->ot_offset = def->ot_offset;
    part = def->parts;
    for (i = 0; i < n; i++, part++) {
        work->pos[i] = part->pos;
    }
    work->size[0] = def->w / 2;
    work->size[1] = def->h / 2;
    work->size[2] = def->w;
    work->size[3] = def->h;
    work->prim = prim = anime_get_prim(1042, n, 0, work->pos, work->size);
    if (!prim) {
        return -1;
    }
    work->tex = text_get(def->tex);
    p = work->items;
    item = work->items;
    part = def->parts;
    for (i = 0; i < n; i++, item++, part++) {
        p->time = 0;
        p++;
        item->frame = part->frame;
        item->step = part->step;
        item->r = item->g = item->b = def->shade;
        item->depth = 255;
    }
    anime_init_packs(work, def->shade);
    work->prim->flags |= 0x100;
    if (anime_set_scripts(work, def) < 0) {
        return -1;
    }
    return 0;
}

// Actor level 6, 76 bytes and 60 a part; follow, if given, places the sprites each frame.
void *anime_new(MATRIX *follow, int map, anime_def *def)
{
    anime_work *work;
    int n;

    n = def->n;
    work = actor_new(6, sizeof(anime_work) - sizeof(anime_item) + n * (sizeof(anime_item) + sizeof(SVECTOR)));
    if (work) {
        work->pos = (SVECTOR *)&work->items[n];
        actor_set_routines(&work->head, (actor_routine)anime_act, (actor_routine)anime_die, "anime.c");
        if (anime_init(work, map, def) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        work->follow = follow;
    }
    return work;
}

// anime_new with the sprites placed once, at world.
void *anime_new_at(MATRIX *world, int map, anime_def *def)
{
    anime_work *work;

    work = anime_new(0, map, def);
    if (work && world) {
        work->prim->world = *world;
    }
    return work;
}

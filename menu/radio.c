// The codec: its screen (the frequency, the signal meter, the labels and the CALL sign, lit parts copied with a
// glow), its text window and choice lists, and its routine.
#include "sdk.h"
#include "actor.h"
#include "cache.h"
#include "chanl.h"
#include "dgd.h"
#include "display.h"
#include "error.h"
#include "fs.h"
#include "gamed.h"
#include "gcl.h"
#include "gvd.h"
#include "jimctrl.h"
#include "mem.h"
#include "sound.h"
#include "strctrl.h"
#include "menuman.h"
#include "menufont.h"
#include "menuitem.h"
#include "menuweapon.h"
#include "radar.h"
#include "radio.h"
#include "textfont.h"

void radio_cmd_new(menu_work *work);
void radio_cmd_free(menu_work *work);
void radio_open_call(menu_work *work, int freq, unsigned long pos);
void radio_faces_open(menu_work *work, int animate);
void radio_faces_off(menu_work *work, int sound);
int radio_load_left(void);
void radio_load(void);
void radio_resume();                    // no prototype: one call passes the work, which it does not take
void radio_close_call(void);
void radio_cmd_reset(void);
void radio_faces_update(menu_work *work, radio_cmd *cmd);
int radio_faces_closed(void);
void jimaku_close(void);
int radio_calls_get(int freq);
int ds_update(menu_work *work, pad_state *pad);
void ds_open_save(int args, int n);
void ds_open_load(int args);
void rmem_draw(menu_work *work, unsigned long *ot);
void rmem_open(menu_work *work);
void rmem_close(menu_work *work);
int rmem_input(menu_work *work, pad_state *pad);
void rmem_select(int freq);

extern int GM_GameStatus;               // gamed.c's

static __inline__ void *radio_alloc(menu_prims *prims, int size)
{
    void *p;

    p = prims->next;
    prims->next = (unsigned char *)p + size;
    return p;
}

// For each digit 0 to 9, its seven segments, a bit each (also read by radar.c).
unsigned char digit_segments[10] = {0x77, 0x24, 0x5D, 0x6D, 0x2E, 0x6B, 0x7B, 0x25, 0x7F, 0x6F};

// The frequency's last three digits, and its first two.
radio_digits radio_large = {
    {{1, 0, 7, 2}, {0, 1, 2, 7}, {7, 1, 2, 7}, {1, 7, 7, 2}, {0, 9, 2, 7}, {7, 9, 2, 7}, {1, 15, 7, 2}},
    0x3D472E, 0x3D472E,
};
radio_digits radio_small = {
    {{1, 0, 5, 2}, {0, 1, 2, 6}, {5, 1, 2, 6}, {1, 6, 5, 2}, {0, 8, 2, 6}, {5, 8, 2, 6}, {1, 13, 5, 2}},
    0x3D472E, 0x3D472E,
};

// The x step after each digit of the frequency (the fifth, read after the last digit, unused), and the screen's
// frame: tiles of x, y, w, h and colour with the TILE code.
radio_layout radio_screen = {
    {10, 10, 15, 12},
    {
        {120, 58, 80, 48, 0x601A1F13}, {116, 55, 5, 2, 0x60293020}, {199, 55, 5, 2, 0x60293020},
        {116, 107, 5, 2, 0x60293020}, {199, 107, 5, 2, 0x60293020}, {121, 55, 78, 1, 0x60293020},
        {121, 108, 78, 1, 0x60293020}, {129, 38, 62, 10, 0x601A1F13}, {129, 117, 62, 10, 0x601A1F13},
        {90, 76, 25, 11, 0x601A1F13}, {205, 76, 25, 11, 0x601A1F13}, {84, 38, 43, 1, 0x601A1F13},
        {193, 38, 43, 1, 0x601A1F13}, {84, 126, 43, 1, 0x601A1F13}, {193, 126, 43, 1, 0x601A1F13},
        {91, 46, 36, 1, 0x601A1F13}, {193, 46, 36, 1, 0x601A1F13}, {91, 118, 36, 1, 0x601A1F13},
        {193, 118, 36, 1, 0x601A1F13},
    },
};

// The two tuning arrows' corners: pointing right, pointing left.
unsigned char radio_arrows[2][6] = {{222, 81, 214, 77, 214, 85}, {98, 81, 106, 77, 106, 85}};

// The call waiting (set by the script's radio command).
radio_call_state radio_call = {0, 0, -1, 0};

// Which side of each segment is cut: 1 and 2 across, 3 and 4 down.
unsigned char radio_seg_cuts[7] = {2, 4, 3, 1, 4, 3, 1};

int radio_meter;                        // the signal meter's level, 0 to 8
unsigned long radio_call_clut;          // the CALL sign's palette
int radio_labels;                       // the lit labels: 1 PTT, 2 MEMORY, 4 and 8 the arrows
char *radio_text_shown;                 // the text in the window; 0 for none
int radio_proc;                         // the script procedure run when the codec shuts; -1 none
// How the codec was opened (15 by the player; 1 or 2 by a call, with bits 0x10 and 0x20 by its kind) and the
// frequency called, passed to radio_proc.
radio_how radio_opened;
int radio_last_dir;                     // the tuning direction held: -1 left, 1 right
int radio_vox;                          // the voice stream stopped when the codec opened; -1 none
short radio_dim_level;                  // the screen darkened by this, 0 to 255
int radio_vblanks;                      // dgd_vblanks before the codec opened

// Darkens the whole screen by a level, 0 to 255.
void radio_dim(menu_work *work, unsigned long *ot, int level)
{
    TILE *t;
    DR_TPAGE *tp;

    t = (TILE *)work->prims->next;
    work->prims->next += sizeof(TILE);
    if (level > 255) {
        level = 255;
    }
    if (level < 0) {
        level = 0;
    }
    setlen(t, 3);
    *(unsigned long *)&t->r0 = level << 16 | level << 8 | level;
    setcode(t, 0x62);
    t->w = 320;
    t->x0 = 0;
    t->y0 = 0;
    t->h = 224;
    addPrim(ot, t);
    tp = (DR_TPAGE *)work->prims->next;
    work->prims->next += sizeof(DR_TPAGE);
    setlen(tp, 1);
    tp->code[0] = 0xE100045F;
    addPrim(ot, tp);
}

// A digit of seven segments, each a four-sided outline with one side cut.
void radio_draw_digit(menu_prims *prims, int x, int y, int n, radio_digits *look, int semi)
{
    LINE_F4 *l;
    unsigned char *p;
    unsigned long color;
    int bits;
    int bit;
    int cut;
    int i;

    bits = digit_segments[n];
    bit = 1;
    for (i = 0; i < 7; i++, bit <<= 1) {
        if (bits & bit) {
            color = look->on;
        } else {
            color = look->off;
            if (color == 0) {
                continue;
            }
        }
        p = prims->next;
        prims->next = p + sizeof(LINE_F4);
        l = (LINE_F4 *)p;
        *(unsigned long *)&l->r0 = color;
        l->x0 = look->seg[i][0] + x;
        l->y0 = look->seg[i][1] + y;
        cut = radio_seg_cuts[i];
        if (cut < 3) {
            l->x1 = l->x0 + look->seg[i][2] - 1;
            l->y1 = l->y0;
            l->x2 = l->x1;
            l->y2 = l->y0 + look->seg[i][3] - 1;
            l->x3 = l->x0;
            l->y3 = l->y2;
            if (cut == 1) {
                l->x0++;
                l->x1--;
            } else {
                l->x2--;
                l->x3++;
            }
        } else {
            l->x1 = l->x0;
            l->y1 = l->y0 + look->seg[i][3] - 1;
            l->x2 = l->x1 + look->seg[i][2] - 1;
            l->y2 = l->y1;
            l->x3 = l->x2;
            l->y3 = l->y0;
            if (cut == 3) {
                l->y0++;
                l->y1--;
            } else {
                l->y2--;
                l->y3++;
            }
        }
        setLineF4(l);
        if (semi) {
            l->code |= 2;
        } else {
            l->code &= ~2;
        }
        addPrim(prims->ot, l);
    }
}

// The frequency's point.
void radio_draw_point(menu_prims *prims, int x, int y, unsigned long color)
{
    TILE *t;

    t = (TILE *)prims->next;
    prims->next += sizeof(TILE);
    setlen(t, 3);
    t->w = 2;
    t->h = 2;
    t->x0 = x + 11;
    *(unsigned long *)&t->r0 = color;
    t->y0 = y + 15;
    setcode(t, 0x60);
    addPrim(prims->ot, t);
}

// A frequency of five digits, as 140.85: the first two small, the point after the third.
void radio_draw_freq(menu_prims *prims, int x, int y, int freq)
{
    radio_digits *look;
    unsigned long color;
    int div;
    int i;

    color = 0x3D472E;
    look = &radio_small;
    i = 0;
    div = 10000;
    radio_small.on = color;
    radio_small.off = 0;
    do {
        radio_draw_digit(prims, x, y, freq / div % 10, look, 0);
        if (div == 100) {
            radio_draw_point(prims, x, y, color);
        } else if (div == 1000) {
            look = &radio_large;
            y -= 2;
            radio_large.on = color;
            radio_large.off = 0;
        }
        x += radio_screen.steps[i];
        div /= 10;
        i++;
    } while (div > 0);
}

// The frequency's unlit segments: 88.888.
void radio_draw_freq_back(menu_prims *prims, int x, int y)
{
    radio_digits *look;
    unsigned long color;
    int i;

    color = 0x3D472E;
    look = &radio_small;
    radio_small.on = color;
    for (i = 0; i < 5; i++) {
        radio_draw_digit(prims, x, y, 8, look, 0);
        if (i == 1) {
            look = &radio_large;
            radio_large.on = color;
            y -= 2;
        } else if (i == 2) {
            radio_draw_point(prims, x, y, color);
        }
        x += radio_screen.steps[i];
    }
}

// The signal meter: lines growing longer down to 43, every fifth left out, lit from the bottom by level (0 to 8);
// a level below 0 draws them all, as unlit.
void radio_draw_meter(menu_prims *prims, int x, int y, int level)
{
    TILE *t;
    unsigned long off;
    unsigned long color;
    int w;
    int i;

    off = (level >> 31) & 0x3D472E;
    level *= 5;
    for (i = 1; i < 44; i++) {
        if (i % 5 == 0) {
            continue;
        }
        if (44 - i < level) {
            color = 0x3D472E;
        } else {
            color = off;
            if (color == 0) {
                continue;
            }
        }
        w = 300 / i + 3;
        t = (TILE *)prims->next;
        prims->next += sizeof(TILE);
        t->x0 = x;
        t->y0 = y + i;
        if (w > 76) {
            w = 76;
        }
        t->h = 1;
        setlen(t, 3);
        t->w = w;
        *(unsigned long *)&t->r0 = color;
        setcode(t, 0x60);
        addPrim(prims->ot, t);
    }
}

// Loads the CALL sign (the menus' resource "call", a TIM): its palette to VRAM (960, 371), its picture to
// (960, 372).
void radio_load_call(void)
{
    RECT r;
    unsigned char *p;
    unsigned char *pix;
    RECT *image;

    p = GV_GetCache(cache_name_id("call", 'r'));
    if (p == 0) {
        assertion_failed("radio.c", 378);
    }
    r.x = 960;
    r.y = 371;
    r.w = 16;
    r.h = 1;
    LoadImage(&r, (unsigned long *)(p + 20));
    pix = &p[((unsigned long *)p)[2] / 2 * 2 + 20];
    image = (RECT *)(pix - 8);
    radio_call_clut = getClut(r.x, r.y);
    image->x = 960;
    image->y = 372;
    LoadImage(image, (unsigned long *)pix);
}

// The CALL sign, added on to the screen.
void radio_draw_call(menu_prims *prims)
{
    SPRT *s;
    DR_TPAGE *tp;

    s = (SPRT *)prims->next;
    prims->next += sizeof(SPRT);
    *(unsigned long *)&s->r0 = 0x80808080;
    s->u0 = 0;
    s->v0 = 116;
    s->clut = radio_call_clut;
    setlen(s, 4);
    s->x0 = 130;
    s->y0 = 49;
    s->w = 60;
    s->h = 12;
    setcode(s, 0x66);
    addPrim(prims->ot, s);
    tp = (DR_TPAGE *)prims->next;
    prims->next += sizeof(DR_TPAGE);
    setlen(tp, 1);
    tp->code[0] = 0xE100043F;
    addPrim(prims->ot, tp);
}

// Tiles from a table, moved by x and y.
void radio_draw_tiles(menu_prims *prims, radio_tile *tiles, int n, int x, int y)
{
    TILE *t;
    radio_tile *e;

    e = tiles;
    for (; n > 0; n--, e++) {
        t = (TILE *)prims->next;
        prims->next += sizeof(TILE);
        setlen(t, 3);
        *(unsigned long *)&t->r0 = e->color;
        t->x0 = e->x + x;
        t->y0 = e->y + y;
        t->w = e->w;
        t->h = e->h;
        addPrim(prims->ot, t);
    }
}

// A tuning arrow (0 right, 1 left): a filled triangle and its outline.
// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
void radio_draw_arrow(menu_prims *prims, int x, int y, unsigned long color, int which)
{
    radio_arrow_prim *p;
    unsigned char *q;
    unsigned char *c;

    p = (radio_arrow_prim *)prims->next;
    prims->next += sizeof(radio_arrow_prim);
    setlen(&p->tri, 4);
    *(unsigned long *)&p->tri.r0 = color;
    setcode(&p->tri, 0x20);
    setlen(&p->line, 6);
    p->line.pad = 0x55555555;
    *(unsigned long *)&p->line.r0 = color;
    setcode(&p->line, 0x4C);
    c = radio_arrows[which];
    p->line.x3 = p->tri.x0 = p->line.x0 = c[0] + x;
    p->line.y3 = p->tri.y0 = p->line.y0 = c[1] + y;
    p->tri.x1 = p->line.x1 = c[2] + x;
    p->tri.y1 = p->line.y1 = c[3] + y;
    p->tri.x2 = p->line.x2 = c[4] + x;
    p->tri.y2 = p->line.y2 = c[5] + y;
    addPrim(prims->ot, &p->tri);
    addPrim(prims->ot, &p->line);
}

// The labels by their bits (radio_labels'), or all of them for -1: PTT, MEMORY and the two arrows.
void radio_draw_labels(menu_prims *prims, int x, int y, int bits)
{
    menu_text t;
    menu_text t2;
    unsigned long color;

    // Unlit and lit in one colour: the lit parts are brightened by the glow.
    if (bits < 0) {
        bits = 15;
        color = 0x3D472E;
    } else {
        color = 0x3D472E;
    }
    if (bits & 1) {
        t.x = x + 144;
        t.y = y + 40;
        t.color = color | 0x64000000;
        t.flags = 0;
        menu_draw_large(prims, &t, "P#3T#3T");
    }
    if (bits & 2) {
        t2.x = x + 134;
        t2.y = y + 119;
        t2.color = color | 0x64000000;
        t2.flags = 0;
        menu_draw_large(prims, &t2, "MEMORY");
    }
    if (bits & 4) {
        radio_draw_arrow(prims, x, y, color, 0);
    }
    if (bits & 8) {
        radio_draw_arrow(prims, x, y, color, 1);
    }
}

// Copies a w by h part of the screen at (x, y), as drawn this frame, to (to_x, to_y) with a glow (eight copies
// around it at half strength, the corners at a quarter, added on), and blacks the part copied.
// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
void radio_draw_glow(menu_prims *prims, int x, int y, int w, int h, int to_x, int to_y)
{
    TILE *t;
    unsigned char *q;
    DR_TPAGE *tp;
    SPRT *sp;
    SPRT *s;
    int color;
    int c;
    int dx;
    int dy;

    t = (TILE *)prims->next;
    prims->next += sizeof(TILE);
    setlen(t, 3);
    *(unsigned long *)&t->r0 = 0;
    t->x0 = x;
    t->y0 = y;
    t->w = w;
    setcode(t, 0x60);
    t->h = h;
    addPrim(prims->ot, t);
    tp = radio_alloc(prims, sizeof(DR_TPAGE) + sizeof(SPRT));
    sp = (SPRT *)(tp + 1);
    color = 0x808080;
    if (gv_buffer == 0) {
        setlen(tp, 1);
        tp->code[0] = 0xE1000320;
        sp->u0 = x;
    } else {
        setlen(tp, 1);
        tp->code[0] = 0xE1000324;
        sp->u0 = x + 64;
    }
    setlen(sp, 4);
    setcode(sp, 0x64);
    *(unsigned long *)&sp->r0 = color | 0x66000000;
    sp->v0 = y;
    sp->w = w;
    sp->h = h;
    sp->x0 = to_x;
    sp->y0 = to_y;
    addPrim(prims->ot, sp);
    color >>= 1;
    for (dy = -1; dy < 2; dy++) {
        for (dx = -1; dx < 2; dx++) {
            c = color;
            if (abs(dx) + abs(dy) == 2) {
                c >>= 1;
            }
            if (dx == 0 && dy == 0) {
                continue;
            }
            s = (SPRT *)prims->next;
            prims->next += sizeof(SPRT);
            *s = *sp;
            *(unsigned long *)&s->r0 = c | 0x66000000;
            s->x0 += dx;
            s->y0 += dy;
            addPrim(prims->ot, s);
        }
    }
    addPrim(prims->ot, tp);
}

// A bright band 8 high moving down the screen (copied from it and added on), a step each two frames.
// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
void radio_draw_scan(menu_prims *prims)
{
    DR_TPAGE *tp1;
    DR_TPAGE *tp2;
    SPRT *s;
    SPRT *s2;
    unsigned long tpage1;
    unsigned long tpage2;
    int y;
    int u;
    int w;
    int u2;
    int w2;

    y = gv_frame_count / 2 % 128;
    tp1 = radio_alloc(prims, sizeof(DR_TPAGE) * 2);
    tp2 = tp1 + 1;
    if (gv_buffer == 0) {
        tpage1 = 0xE1000320;
        tpage2 = 0xE1000324;
        u = 0;
        w = 256;
        u2 = 0;
        w2 = 64;
    } else {
        tpage1 = 0xE1000324;
        tpage2 = 0xE1000328;
        u = 64;
        w = 192;
        u2 = 0;
        w2 = 128;
    }
    setlen(tp1, 1);
    tp1->code[0] = tpage1;
    setlen(tp2, 1);
    tp2->code[0] = tpage2;
    s = (SPRT *)prims->next;
    prims->next += sizeof(SPRT);
    setlen(s, 4);
    s->h = 8;
    s->y0 = y;
    s->v0 = y;
    *(unsigned long *)&s->r0 = 0x181818;
    s->x0 = 0;
    s->w = w;
    s->u0 = u;
    setcode(s, 0x66);
    addPrim(prims->ot, s);
    addPrim(prims->ot, tp1);
    s2 = (SPRT *)prims->next;
    prims->next += sizeof(SPRT);
    *s2 = *s;
    s2->x0 = w;
    s2->w = w2;
    s2->u0 = u2;
    addPrim(prims->ot, s2);
    addPrim(prims->ot, tp2);
}

// The codec's screen: the lit parts drawn below it and copied up with the glow, then the unlit parts and the
// frame. Not drawn in states 11 and 14.
void radio_draw_screen(menu_work *work, int freq)
{
    menu_prims *prims;
    DR_STP *stp;
    DR_TPAGE *tp;

    if (work->radio_state == 11 || work->radio_state == 14) {
        return;
    }
    prims = work->prims;
    radio_draw_glow(prims, 0, 128, 140, 89, 90, 30);
    radio_draw_labels(prims, -90, 90, radio_labels);
    radio_draw_freq(prims, 51, 178, freq);
    radio_draw_meter(prims, 32, 149, radio_meter);
    radio_draw_labels(prims, 0, -8, -1);
    radio_draw_freq_back(prims, 141, 80);
    radio_draw_meter(prims, 122, 51, -1);
    radio_draw_tiles(prims, radio_screen.frame, 19, 0, -8);
    stp = (DR_STP *)prims->next;
    prims->next += sizeof(DR_STP);
    SetDrawStp(stp, 1);
    addPrim(prims->ot, stp);
    tp = (DR_TPAGE *)prims->next;
    prims->next += sizeof(DR_TPAGE);
    setlen(tp, 1);
    tp->code[0] = 0xE100041F;
    addPrim(prims->ot, tp);
}

RECT radio_text_rect = {960, 260, 63, 76};
int radio_freq = 14000;                 // the frequency tuned, 14000 to 14199 (140.00 to 141.99)
int radio_hold = 0;                     // frames the tuning direction has been held
short radio_fade_step = 0;              // added to radio_dim_level each frame
int radio_drift = -1;                   // the signal meter's step while a voice plays

// Opens the text window: its text state and buffer in one block from mem_alloc, its text drawn into VRAM
// (960, 260) in four colours. Nothing if open.
void radio_text_open(menu_work *work)
{
    font_text f;
    font_text *fp;
    unsigned char *buf;

    if (work->radio_text != 0) {
        return;
    }
    fp = &f;
    mem_clear((char *)fp, sizeof(font_text));
    ClearImage(&radio_text_rect, 0, 0, 0);
    font_open(fp, &radio_text_rect, 960, 510);
    font_layout(fp, -1, -1, 0, 6, 2, 0);
    buf = mem_alloc(0, font_buffer_size(fp) + sizeof(font_text));
    if (buf == 0) {
        assertion_failed("radio.c", 781);
    }
    font_set_buffer(fp, buf + sizeof(font_text));
    font_set_color(fp, 0, 0x6739, 0);
    font_set_color(fp, 1, 0x3BEF, 0);
    font_set_color(fp, 2, 0x3A4B, 0);
    font_set_color(fp, 3, 0x1094, 0);
    font_upload_clut(fp);
    work->radio_text = buf;
    *(font_text *)buf = *fp;
    radio_text_shown = 0;
}

// Puts a text in the window.
void radio_text_print(menu_work *work, char *s)
{
    font_text *f;

    f = (font_text *)work->radio_text;
    radio_text_shown = s;
    font_print(f, s);
    font_upload(f);
}

// Empties the window.
void radio_text_clear(menu_work *work)
{
    font_text *f;

    f = (font_text *)work->radio_text;
    radio_text_shown = 0;
    font_clear(f);
    font_upload(f);
}

// The window, centred on its widest line, at y 132. Returns 0 if nothing is shown.
// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
int radio_text_draw(menu_work *work, unsigned long *ot)
{
    SPRT *s;
    font_text *f;

    if (radio_text_shown == 0) {
        return 0;
    }
    s = (SPRT *)work->prims->next;
    f = (font_text *)work->radio_text;
    work->prims->next += sizeof(SPRT);
    setRGB0(s, 128, 128, 128);
    s->u0 = radio_text_rect.x % 64 * 4;
    s->w = 252;
    s->h = 76;
    s->clut = getClut(960, 510);
    s->v0 = radio_text_rect.y;
    setlen(s, 4);
    s->y0 = 132;
    setcode(s, 0x64);
    s->x0 = (320 - f->widest) / 2;
    addPrim(ot, s);
    return 1;
}

// Shuts the window and frees its memory.
void radio_text_close(menu_work *work)
{
    GV_FreeMemory(0, (char *)work->radio_text);
    work->radio_text = 0;
    radio_text_shown = 0;
}

// A choice list from the script's strings, one line each, the cursor's lit; up and down move the cursor (a sound
// when it moves), circle chooses: its number goes to var_link[5] and 1 is returned.
// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
int radio_choose(menu_work *work, unsigned long *ot, pad_state *pad)
{
    radio_cmd *cmd;
    font_text *f;
    char *s;
    int prev;
    int width;
    int done;
    int lit;
    int y;
    int i;

    cmd = work->radio_cmd;
    prev = cmd->cur;
    radio_text_shown = (char *)cmd->args;
    f = (font_text *)work->radio_text;
    if ((pad->press & 0x1000) && prev > 0) {
        cmd->cur = prev - 1;
    }
    if (pad->press & 0x4000) {
        cmd->cur++;
    }
    width = 0;
    done = 0;
    y = f->ygap;
    font_clear(f);
    GCL_SetArgTop(cmd->args);
    i = 0;
    do {
        lit = 0;
        s = parse_string(parse_next());
        if (i == cmd->cur) {
            lit = 1;
            done = 1;
        }
        if (parse_next() == 0) {
            if (done == 0) {
                cmd->cur = i;
                lit = 1;
            }
            done = -1;
        }
        font_draw(f, 0, y, s, lit);
        if (width < f->widest) {
            width = f->widest;
        }
        y += 18;
        i++;
    } while (done >= 0);
    if (prev != cmd->cur) {
        sound_play_with(0, 63, 31);
    }
    font_upload(f);
    f->widest = width;
    if (pad->press & 0x20) {
        var_link[5] = cmd->cur;
        radio_text_clear(work);
        return 1;
    }
    return 0;
}

// The blinking mark at the bottom right that more text follows.
void radio_draw_more(menu_work *work, unsigned long *ot)
{
    POLY_F3 *p;

    if (gv_frame_count % 16 < 4) {
        return;
    }
    p = (POLY_F3 *)work->prims->next;
    work->prims->next += sizeof(POLY_F3);
    setlen(p, 4);
    p->x1 = 288;
    p->y1 = 210;
    *(unsigned long *)&p->r0 = 0x80808080;
    setcode(p, 0x20);
    p->x0 = p->x1 - 4;
    p->x2 = p->x1 + 4;
    p->y0 = p->y2 = p->y1 - 4;
    addPrim(ot, p);
}

// Calls the frequency tuned: the conversation found for it (state 2), or none (state 9).
void radio_tune(menu_work *work)
{
    int proc;

    radio_text_open(work);
    work->radio_timer = 30;
    sound_play_with(0, 63, 86);
    proc = radio_calls_get(radio_freq);
    if (proc >= 0) {
        radio_open_call(work, radio_freq, proc);
        work->radio_state = 2;
        radio_opened.flags = 0;
        radio_opened.freq = radio_freq;
    } else {
        work->radio_state = 9;
    }
}

// The codec's states each frame, the screen fading by radio_fade_step, then the codec drawn.
void radio_update(menu_work *work, unsigned long *ot, pad_state *pad)
{
    radio_cmd *cmd;
    radio_cmd *cmd5;
    radio_cmd *cmd7;
    DR_TPAGE *tp;
    DR_TPAGE *tp2;
    char *s;
    int dir;
    int n;

    if (radio_fade_step != 0 || radio_dim_level != 0) {
        if (radio_fade_step != 0) {
            radio_dim_level += radio_fade_step;
            if (radio_dim_level >= 255) {
                radio_dim_level = 255;
                radio_fade_step = 0;
            } else if (radio_dim_level <= 0) {
                radio_dim_level = 0;
                radio_fade_step = 0;
            }
        }
        radio_dim(work, ot, radio_dim_level);
    }
    switch (work->radio_state) {
    case 0:
        if (radio_fade_step == 0) {
            work->radio_state = 1;
        }
        break;
    case 1:
        if (radio_call.freq > 0) {
            if (radio_call.timer < 0) {
                radio_opened.flags = ~radio_call.timer << 4 | 2;
            } else {
                radio_opened.flags = 1;
            }
            radio_opened.freq = radio_call.freq;
            radio_freq = radio_call.freq;
            radio_open_call(work, radio_freq, radio_call.proc);
            work->radio_state = 2;
            radio_text_open(work);
            radio_call.freq = 0;
            break;
        }
        radio_labels = 0;
        if (pad->press & 0x140) {
            work->radio_timer = 0;
            work->radio_state = 18;
        } else if (pad->press & 0x4000) {
            radio_labels = 2;
            rmem_open(work);
            work->radio_state = 10;
            sound_play_with(0, 63, 85);
        } else if (pad->press & 0x1020) {
            radio_labels = 1;
            radio_tune(work);
        } else if (pad->status & 0xA000) {
            if (pad->status & 0x8000) {
                dir = -1;
                radio_labels = 8;
            } else {
                dir = 1;
                radio_labels = 4;
            }
            if (radio_last_dir == dir) {
                if (radio_hold < 10) {
                    radio_hold++;
                } else if (dir != 0) {
                    radio_freq += dir;
                    sound_play_with(0, 63, 103);
                    radio_hold++;
                }
            } else {
                radio_hold = 0;
                radio_last_dir = dir;
                radio_freq += dir;
                sound_play_with(0, 63, 103);
            }
            if (radio_freq >= 14200) {
                radio_freq = 14000;
            } else if (radio_freq < 14000) {
                radio_freq = 14199;
            }
        } else {
            radio_last_dir = 0;
            radio_hold = 0;
        }
        if (gv_frame_count % 64 < 52) {
            menu_text_at(160, 130, 2);
            menu_text_color(46, 71, 61);
            menu_printf("PRESS SELECT TO EXIT");
            menu_text_reset();
        }
        break;
    case 10:
        rmem_draw(work, ot);
        n = rmem_input(work, pad);
        if (pad->press & 0x100) {
            work->radio_timer = 0;
            work->radio_state = 18;
            rmem_close(work);
            radio_text_close(work);
        } else if (n != 0) {
            rmem_close(work);
            radio_text_close(work);
            if (n < 0) {
                work->radio_state = 1;
            } else {
                radio_freq = n;
                radio_tune(work);
            }
        }
        break;
    case 2:
        if (--work->radio_timer > 0) {
            radio_load_left();
            break;
        }
        if (radio_load_left() > 0) {
            break;
        }
        radio_meter = 0;
        work->radio_state = 3;
        radio_load();
        work->radio_timer = 16;
        if (!(radio_opened.flags & 0x10)) {
            sound_play_with(0, 63, 108);
        }
        break;
    case 3:
        cmd = work->radio_cmd;
        if (cmd->kind == 5) {
            break;
        }
        if (work->radio_timer > 0) {
            if (work->radio_timer == 8) {
                if (radio_opened.flags & 0x10) {
                    radio_faces_open(work, 0);
                    radio_fade_step = -32;
                } else {
                    radio_faces_open(work, 1);
                }
            }
            radio_meter = (16 - --work->radio_timer) / 2;
            break;
        }
        switch (cmd->kind) {
        case 0:
            break;
        case 1:
            if (cmd->voice == 0) {
                radio_text_print(work, (char *)cmd->args);
                work->radio_state = 4;
                work->radio_timer = pad->status;
            } else {
                work->radio_state = 5;
                cmd->shown = 0;
                work->radio_timer = 0;
            }
            break;
        case 2:
            printf("set call freq %d\n", radio_freq);
            rmem_select(radio_freq);
            work->radio_state = 6;
            break;
        case 3:
            ds_open_save((int)cmd->args, cmd->cur);
            work->radio_state = 11;
            radio_fade_step = 32;
            break;
        case 4:
            work->radio_state = 16;
            break;
        }
        break;
    case 4:
        radio_draw_more(work, ot);
        if ((pad->release & 0xF0F0) && work->radio_timer == 0) {
            radio_resume();
            radio_text_clear(work);
            work->radio_state = 3;
        }
        if (!(pad->status & work->radio_timer)) {
            work->radio_timer = 0;
        } else {
            work->radio_timer = pad->status;
        }
        break;
    case 5:
        cmd5 = work->radio_cmd;
        if ((gv_frame_count & 3) == 0) {
            if (rand() % 4 <= 0) {
                if (radio_meter < 7) {
                    radio_drift = 1;
                }
            } else if (radio_meter >= 7) {
                radio_drift = -1;
            }
            if ((rand() & 7) == 0) {
                radio_drift = -radio_drift;
            }
            radio_meter += radio_drift;
            if (radio_meter >= 10) {
                radio_meter = 9;
            } else if (radio_meter < 6) {
                radio_meter = 6;
            }
        }
        if (cmd5->voice == 0) {
            work->radio_state = 3;
            break;
        }
        if (!(cmd5->flags & 1) && (pad->release & 0x40)) {
            radio_text_print(work, (char *)cmd5->args);
            radio_meter = 8;
            cmd5->voice = 0;
            cmd5->flags |= 0x100;
            GM_StreamPlayStop();
            if (cmd5->kind == 1) {
                work->radio_state = 4;
            } else {
                work->radio_state = 3;
            }
            break;
        }
        if (cmd5->kind == 2) {
            work->radio_state = 6;
        } else if (cmd5->kind != 1) {
            break;
        }
        s = jimctrl_current_text();
        if (cmd5->shown == s) {
            break;
        }
        if (s == 0) {
            radio_text_clear(work);
            radio_resume(work);
        } else {
            radio_text_print(work, (char *)cmd5->args);
        }
        cmd5->shown = s;
        break;
    case 9:
        if (work->radio_timer > 0) {
            if (--work->radio_timer == 0) {
                radio_text_print(work, "NO RESPONSE");
            }
            break;
        }
        radio_draw_more(work, ot);
        if (pad->press & 0xF0F0) {
            work->radio_state = 7;
        }
        break;
    case 6:
        if (!(radio_opened.flags & 0x20)) {
            radio_faces_off(work, 1);
        }
        work->radio_state = 7;
    case 7:
        cmd7 = work->radio_cmd;
        radio_meter = 0;
        if (radio_opened.flags & 0x20) {
            radio_text_close(work);
            radio_fade_step = 16;
            work->radio_timer = 0;
            work->radio_state = 19;
        } else if (cmd7->buf != 0) {
            if (radio_faces_closed() != 0) {
                radio_close_call();
                radio_cmd_reset();
            }
        } else {
            radio_text_close(work);
            if ((radio_opened.flags & 0xF) == 2) {
                work->radio_timer = 0;
                work->radio_state = 18;
            } else {
                work->radio_state = 1;
            }
        }
        break;
    case 18:
        if (radio_vox >= 0) {
            VoxStream(radio_vox, 0x40000000);
            work->radio_state = 17;
            radio_vox = -1;
        }
        sound_send(0x1FFFF21, 0);
        radio_fade_step = 16;
        work->radio_timer = 0;
        work->radio_state = 19;
        break;
    case 19:
        if (radio_fade_step != 0) {
            break;
        }
        if (work->radio_timer == 0 && (radio_opened.flags & 0x20)) {
            radio_close_call();
        }
        if (++work->radio_timer >= 3) {
            work->radio_state = 20;
        }
        break;
    case 11:
        if (radio_dim_level >= 255) {
            radio_dim_level = 0;
            radio_fade_step = 0;
            work->radio_state = 12;
        }
        break;
    case 12:
        if (ds_update(work, pad)) {
            work->radio_state = 13;
            radio_dim_level = 255;
            radio_fade_step = -32;
        }
        return;
    case 13:
        if (radio_dim_level > 0 || pad->status != 0) {
            break;
        }
        work->radio_state = 3;
        radio_resume();
        break;
    case 14:
        n = ds_update(work, pad);
        if (n == 0) {
            return;
        }
        radio_text_close(work);
        work->radio_state = 15;
        sound_send(0x1FFFF21, 0);
        radio_opened.freq = 0;
        if (n == 2) {
            GCL_RestoreVar();
            radio_freq = 14000;
            radio_opened.freq = fs_disc + 1;
        }
        return;
    case 15:
        work->radio_state = 20;
        return;
    case 16:
        if (radio_choose(work, ot, pad)) {
            work->radio_state = 3;
            radio_resume();
        }
        break;
    }
    radio_text_draw(work, ot);
    tp = (DR_TPAGE *)work->prims->next;
    work->prims->next += sizeof(DR_TPAGE);
    setlen(tp, 1);
    tp->code[0] = 0xE100041F;
    addPrim(ot, tp);
    radio_draw_scan(work->prims);
    radio_faces_update(work, work->radio_cmd);
    radio_draw_screen(work, radio_freq);
    tp2 = (DR_TPAGE *)work->prims->next;
    work->prims->next += sizeof(DR_TPAGE);
    setlen(tp2, 1);
    tp2->code[0] = 0xE100021F;
    addPrim(ot, tp2);
}

// The codec's states set back: none held, the timer at 8.
void radio_reset(menu_work *work)
{
    radio_hold = 0;
    radio_last_dir = 0;
    work->radio_timer = 8;
    work->radio_state = 0;
    radio_cmd_new(work);
}

void radio_closed(menu_work *work)
{
}

// The codec's routine (routine 4): opens the codec when select is pressed or a call opens it by itself, rings a
// call waiting (CALL and PUSH SELECT blink), runs the codec while open, and shuts it when it is done.
void radio_act(menu_work *work, unsigned long *ot)
{
    pad_state *pad;
    script_args args;
    int argv[2];
    int open;
    int n;
    int t;

    open = work->open;
    pad = work->pad;
    if (gamed_flags & 0x8000) {
        return;
    }
    if (open == 0) {
        if (GM_GameStatus & 0x2420) {
            return;
        }
        if (actor_pause_mask) {
            return;
        }
        if ((radio_call.freq > 0 && radio_call.timer < 0) || (pad->press & 0x100)) {
            radio_vblanks = dgd_vblanks;
            dgd_vblanks = 2;
            radio_opened.flags = 15;
            GM_GameStatus &= ~0x18000000;
            work->open = 4;
            menu_radar_off();
            jimaku_close();
            actor_pause_mask |= 1;
            chanl_stop_render();
            chanl_black_bg();
            gv_join_memory();
            radio_reset(work);
            radio_fade_step = -32;
            radio_dim_level = 255;
            if (radio_call.freq > 0) {
                radio_freq = radio_call.freq;
                if (radio_call.timer == -2 || radio_call.timer == -4) {
                    radio_fade_step = 0;
                    work->radio_state = 1;
                }
            }
            if (radio_call.forced) {
                radio_call.timer = -1;
            }
            work->radio_text = 0;
            n = strctrl_status();
            if (n != -1) {
                radio_vox = strctrl_last_code();
                printf("GetPotion %d\n", radio_vox);
            } else {
                radio_vox = n;
            }
            GM_StreamPlayStop();
            display_hold = 2;
            sound_send(0x1FFFF20, 0);
            if (radio_call.freq == 1 || radio_call.freq == 2) {
                radio_text_open(work);
                if (radio_call.freq == 1) {
                    ds_open_load(radio_call.proc);
                } else {
                    ds_open_save(radio_call.proc, 0);
                }
                work->radio_state = 14;
                radio_opened.flags = 1;
            }
        }
        if (radio_call.freq <= 0 || radio_call.timer <= 0) {
            return;
        }
        if (--radio_call.timer == 0) {
            if (radio_call.forced) {
                radio_call.timer = -1;
            } else {
                radio_call.freq = 0;
            }
            return;
        }
        if (!radio_call.forced && radio_call.timer < 81) {
            return;
        }
        t = (399 - radio_call.timer) % 40;
        if (t < 26 && t % 13 < 8) {
            radio_draw_call(work->prims);
            menu_text_color(255, 255, 255);
            menu_text_at(160, 63, 2);
            menu_printf("PUSH SELECT");
            menu_text_reset();
        }
        if (t == 0 && (radio_call.timer >= 241 || radio_call.forced)) {
            sound_play_with(0, 63, 16);
        }
        return;
    }
    if (open != 4) {
        return;
    }
    if (work->radio_state == 20 && strctrl_status() != 0) {
        work->open = 0;
        menu_radar_on();
        radio_cmd_free(work);
        gv_split_memory();
        actor_pause_mask &= ~1;
        chanl_resume_render();
        radio_closed(work);
        DrawSync(0);
        menuitem_load_current(work);
        menuweapon_load_current(work);
        radar_load_image();
        GM_GameStatus &= ~0x80000;
        printf("callback type %d proc %X\n", radio_opened.flags, radio_proc);
        if (radio_opened.flags != 15 && radio_proc > 0) {
            args.argc = 2;
            args.argv = argv;
            argv[0] = radio_opened.flags & 0xF;
            argv[1] = radio_opened.freq;
            printf("ExecProc\n");
            GCL_ExecProc(radio_proc, &args);
        }
        display_hold = 3;
        chanl_restore_bg();
        dgd_vblanks = radio_vblanks;
        printf("EXIT MUSENKI\n");
        return;
    }
    radio_update(work, ot, pad);
}

void radio_init(menu_work *work)
{
    work->routines[4] = radio_act;
    work->active |= 0x10;
}

void radio_die(menu_work *work)
{
    work->active &= ~0x10;
}

// A call waiting (the script's radio command, option c): kind 0 rings for 360 frames, 1 to 4 make the codec open by
// itself (as the timer, negated), 5 on waits for the player, ringing; the CALL sign is loaded.
void radio_set_call(int freq, int proc, int kind)
{
    radio_call.freq = freq;
    radio_call.proc = proc;
    if (kind == 0) {
        radio_call.timer = 360;
        radio_call.forced = 0;
        radio_load_call();
        return;
    }
    if (kind >= 5) {
        radio_load_call();
        radio_call.forced = 1;
        radio_call.timer = 40;
        pad_mask = 256;
        GM_GameStatus |= 0x8000000;
    } else {
        radio_call.timer = -kind;
        radio_call.forced = 0;
    }
    GM_GameStatus |= 0x80000;
}

// A call that opens the codec now, with the procedure run after.
void radio_call_now(int script_proc, int proc, int freq)
{
    radio_call.timer = -1;
    radio_call.freq = freq;
    radio_call.proc = proc;
    radio_proc = script_proc;
    radio_opened.flags = 1;
}

// No call waiting and no procedure (the script's radio command, option r; menuman_reset).
void radio_call_reset(void)
{
    radio_call.freq = 0;
    radio_call.proc = 0;
    radio_call.timer = 0;
    radio_call.forced = 0;
    radio_proc = -1;
}

// The procedure run when the codec shuts (the script's radio command, option p).
void radio_set_proc(int proc)
{
    radio_proc = proc;
}

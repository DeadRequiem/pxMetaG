// The menus' lettering: the numbers, the small and large fonts with their alignment, the magazine's rounds, the
// two marks the item cell shows, and a flat triangle for others.
#include "sdk.h"
#include "cache.h"
#include "menuman.h"
#include "menupanel.h"
#include "menufont.h"

static __inline__ void *menufont_alloc(menu_prims *prims, int size)
{
    void *p;

    p = prims->next;
    prims->next += size;
    return p;
}

// The punctuation the fonts have, after the letters in the font picture, with its width. Searched until a 0, which
// is the next file's first word: the table has no end of its own.
unsigned char menufont_signs[12][2] = {
    {'.', 2}, {'@', 2}, {':', 2}, {'_', 4}, {'!', 2}, {'?', 6},
    {'+', 6}, {'-', 6}, {'/', 6}, {'*', 6}, {'{', 3}, {'}', 3},
};

RECT menufont_num_rect = {960, 488, 64, 10};

SPRT menufont_num_sprt;                 // a digit of the numbers
SPRT menufont_small_sprt;               // a letter of the small font
SPRT menufont_large_sprt;               // a letter of the large font
menu_image menufont_blocked;           // the mark on an item or weapon that cannot be equipped now
menu_image menufont_frozen;            // the mark on the ration and ketchup while frozen (var_link[69] 1)

// Loads the numbers and the small font (the menus' resource "num", a TIM: its palette to VRAM (960, 511), the first
// colour made clear, its picture to (960, 488)), then the large font.
void menufont_init(menu_work *work)
{
    RECT r;
    RECT pal;
    unsigned char *p;

    r = menufont_num_rect;
    p = GV_GetCache(cache_name_id("num", 'r'));
    *(short *)(p + 20) = 0;
    pal.x = 960;
    pal.y = 511;
    pal.w = 16;
    pal.h = 1;
    LoadImage(&pal, (unsigned long *)(p + 20));
    LoadImage(&r, (unsigned long *)&p[((unsigned long *)p)[2] / 2 * 2 + 20]);
    setlen(&menufont_num_sprt, 4);
    setcode(&menufont_num_sprt, 0x64);
    setRGB0(&menufont_num_sprt, 128, 128, 128);
    menufont_num_sprt.u0 = 156;
    menufont_num_sprt.v0 = 232;
    menufont_num_sprt.w = 6;
    menufont_num_sprt.h = 7;
    menufont_num_sprt.clut = getClut(960, 511);
    setlen(&menufont_small_sprt, 4);
    setcode(&menufont_small_sprt, 0x64);
    setRGB0(&menufont_small_sprt, 128, 128, 128);
    menufont_small_sprt.u0 = 0;
    menufont_small_sprt.v0 = 237;
    menufont_small_sprt.w = 6;
    menufont_small_sprt.h = 5;
    menufont_small_sprt.clut = getClut(960, 511);
    menufont_load_large();
}

void menufont_die(menu_work *work)
{
}

// A number at the text's place, right to left from its x, padded with zeros to the count in flags bits 8 on if
// flags has 0x40; then placed by the alignment in flags bits 0-3 (0 left, 1 right, 2 centred) and the text's x moved
// on.
void menu_draw_number(menu_prims *prims, menu_text *t, int n)
{
    SPRT *s;
    SPRT *first;
    SPRT *p;
    unsigned long *ot;
    unsigned long color;
    int pad;
    int x;
    int d;
    int dx;

    x = 0;
    first = 0;
    ot = prims->ot;
    color = t->color;
    pad = 0;
    if (t->flags & 0x40) {
        pad = t->flags >> 8;
    }
    do {
        s = (SPRT *)prims->next;
        x -= 6;
        prims->next += sizeof(SPRT);
        d = n % 10;
        n /= 10;
        if (first == 0) {
            first = s;
        }
        *s = menufont_num_sprt;
        *(unsigned long *)&s->r0 = color;
        s->x0 = x;
        s->y0 = t->y;
        pad--;
        s->u0 = d * 6 - 100;
        addPrim(ot, s);
    } while (n > 0 || pad > 0);
    if (first == 0) {
        return;
    }
    switch (t->flags & 0xF) {
    case 0:
    default:
        dx = t->x - x;
        t->x = dx;
        break;
    case 1:
        dx = t->x;
        t->x += x;
        break;
    case 2:
        dx = t->x - x / 2;
        break;
    }
    for (p = first; p < (SPRT *)prims->next; p++) {
        p->x0 += dx;
    }
}

// Moves the letters from first to end by the alignment in flags bits 0-3 (0 left, 1 right, 2 centred) from x, for a
// line w wide. Returns the x after the line (for centred, w).
int menu_text_align(SPRT *first, SPRT *end, int x, int w, int flags)
{
    int dx;

    if (first == 0 || first >= end) {
        return x;
    }
    switch (flags & 0xF) {
    case 0:
    default:
        dx = x;
        x = w + dx;
        break;
    case 1:
        x -= w;
        dx = x;
        break;
    case 2:
        dx = x - w / 2;
        x = w;
        break;
    }
    for (; first < end; first++) {
        first->x0 += dx;
    }
    return x;
}

// A text in the small font: digits and letters (any case), the signs of menufont_signs, a space (4) and # (6);
// a line break moves down 8.
void menu_draw_text(menu_prims *prims, menu_text *t, char *str)
{
    unsigned char *s;
    SPRT *sp;
    SPRT *first;
    unsigned long *ot;
    unsigned long color;
    unsigned char *sign;
    unsigned char ch;
    int c;
    int u;
    int v;
    int w;
    int x;
    int k;

    first = 0;
    s = (unsigned char *)str;
    ot = prims->ot;
    color = t->color;
    x = 0;
    for (; (ch = *s) != 0; s++) {
        if (ch == '\n') {
            menu_text_align(first, (SPRT *)prims->next, t->x, x, t->flags);
            t->y += 8;
            first = (SPRT *)prims->next;
            x = 0;
            continue;
        }
        c = ch | 0x20;
        if ((unsigned)(c - '0') < 10) {
            u = (c - '0') * 6;
            v = 488;
            w = 6;
        } else if ((unsigned)(c - 'a') < 26) {
            u = (c - 'a') * 6;
            v = 493;
            if (c == 'i') {
                w = 3;
                x++;
            } else {
                w = 6;
            }
        } else if (c == ' ') {
            x += 4;
            continue;
        } else if (c == '#') {
            x += 6;
            continue;
        } else {
            for (sign = menufont_signs[0], k = 0;; sign += 2, k += 6) {
                if (*sign == 0) {
                    goto next;
                }
                if (*sign == c) {
                    break;
                }
            }
            u = k + 60;
            w = sign[1];
            v = 488;
            if (w < 3) {
                x++;
                w++;
            }
        }
        sp = (SPRT *)prims->next;
        prims->next += sizeof(SPRT);
        if (first == 0) {
            first = sp;
        }
        *sp = menufont_small_sprt;
        *(unsigned long *)&sp->r0 = color;
        sp->x0 = x;
        sp->y0 = t->y;
        x += w;
        sp->u0 = u;
        sp->v0 = v;
        addPrim(ot, sp);
    next:;
    }
    t->x = menu_text_align(first, (SPRT *)prims->next, t->x, x, t->flags);
}

// The magazine's rounds: size marks 3 apart leftwards from x, the first rounds lit (the first red of them red).
void menu_draw_rounds(menu_work *work, unsigned long *ot, int x, int y, int rounds, int size, int red)
{
    SPRT *s;
    int i;

    for (i = 0; i < size; i++) {
        s = menufont_alloc(work->prims, sizeof(SPRT));
        x -= 3;
        *s = menufont_small_sprt;
        s->x0 = x;
        s->y0 = y;
        if (i < rounds) {
            if (i < red) {
                setRGB0(s, 128, 32, 32);
            }
            s->u0 = 216;
            s->v0 = 232;
        } else {
            s->u0 = 220;
            s->v0 = 232;
        }
        s->w = 4;
        s->h = 9;
        addPrim(ot, s);
    }
}

// A number at (x, y) by flags (see menu_draw_number), in grey. Returns the x after it.
int menu_number_at(menu_work *work, unsigned long *ot, int x, int y, int n, int flags)
{
    menu_text t;

    t.x = x;
    t.y = y;
    t.flags = flags;
    t.color = 0x64808080;
    menu_draw_number(work->prims, &t, n);
    return t.x;
}

// A count and its most, as 12/30: dark grey, red if the count is 0. Returns the x after it.
int menu_number_of(menu_work *work, int x, int y, int n, int most)
{
    menu_text t;
    SPRT *s;

    t.x = x;
    t.y = y;
    t.flags = 0;
    if (n == 0) {
        t.color = 0x64002080;
    } else {
        t.color = 0x64575757;
    }
    menu_draw_number(work->prims, &t, n);
    s = (SPRT *)work->prims->next;
    work->prims->next += sizeof(SPRT);
    *s = menufont_num_sprt;
    *(unsigned long *)&s->r0 = t.color;
    s->x0 = t.x;
    s->y0 = t.y;
    s->u0 = 224;
    addPrim(work->prims->ot, s);
    t.x += 6;
    menu_draw_number(work->prims, &t, most);
    return t.x;
}

// A text at (x, y) in the small font by flags, in grey. Returns the x after it.
int menu_print(menu_work *work, unsigned long *ot, int x, int y, char *s, int flags)
{
    menu_text t;

    t.x = x;
    t.y = y;
    t.flags = flags;
    t.color = 0x64808080;
    menu_draw_text(work->prims, &t, s);
    return t.x;
}

RECT menufont_large_rect = {960, 498, 0, 0};

// Loads the large font (menu resource 45, palette 44): its picture to VRAM (960, 498), its palette to (976, 511).
void menufont_load_large(void)
{
    menu_image image;
    RECT pal;

    menu_image_from_res(&image, 45, 44);
    menufont_large_rect.w = image.w / 4;
    menufont_large_rect.h = image.h;
    LoadImage(&menufont_large_rect, (unsigned long *)image.pixels);
    pal.x = 976;
    pal.y = 511;
    pal.w = 16;
    pal.h = 1;
    LoadImage(&pal, (unsigned long *)image.palette);
    *(unsigned long *)&menufont_large_sprt.r0 = 0x80808080;
    menufont_large_sprt.v0 = 242;
    menufont_large_sprt.w = 8;
    menufont_large_sprt.h = 6;
    setlen(&menufont_large_sprt, 4);
    setcode(&menufont_large_sprt, 0x64);
    menufont_large_sprt.u0 = 0;
    menufont_large_sprt.clut = getClut(pal.x, pal.y);
}

// A text in the large font, as menu_draw_text; #n moves on n - 48 pixels.
void menu_draw_large(menu_prims *prims, menu_text *t, char *str)
{
    unsigned char *s;
    SPRT *sp;
    SPRT *first;
    unsigned long *ot;
    unsigned long color;
    unsigned char *sign;
    unsigned char ch;
    int c;
    int u;
    int v;
    int w;
    int x;
    int k;

    first = 0;
    s = (unsigned char *)str;
    ot = prims->ot;
    color = t->color;
    x = 0;
    for (; (ch = *s) != 0; s++) {
        if (ch == '\n') {
            menu_text_align(first, (SPRT *)prims->next, t->x, x, t->flags);
            t->y += 8;
            first = (SPRT *)prims->next;
            x = 0;
            continue;
        }
        c = ch | 0x20;
        if ((unsigned)(c - '0') < 10) {
            u = (c - '0') * 8;
            v = 248;
            w = 9;
        } else if ((unsigned)(c - 'a') < 26) {
            u = (c - 'a') * 8;
            v = 242;
            if (c == 'i') {
                w = 4;
                x++;
            } else {
                w = 9;
            }
        } else if (c == ' ') {
            x += 4;
            continue;
        } else if (c == '#') {
            x += s[1] - '0';
            s++;
            continue;
        } else {
            for (sign = menufont_signs[0], k = 0;; sign += 2, k += 8) {
                if (*sign == 0) {
                    goto next;
                }
                if (*sign == c) {
                    u = k + 80;
                    w = sign[1];
                    v = 248;
                    if (w < 3) {
                        x++;
                        w++;
                    } else if (w == 6) {
                        w = 9;
                    }
                    break;
                }
            }
        }
        sp = (SPRT *)prims->next;
        prims->next += sizeof(SPRT);
        if (first == 0) {
            first = sp;
        }
        *sp = menufont_large_sprt;
        *(unsigned long *)&sp->r0 = color;
        sp->x0 = x;
        sp->y0 = t->y;
        x += w;
        sp->u0 = u;
        sp->v0 = v;
        addPrim(ot, sp);
    next:;
    }
    t->x = menu_text_align(first, (SPRT *)prims->next, t->x, x, t->flags);
}

// The two marks into VRAM (fixed slots 2 and 3).
void menufont_marks_load(void)
{
    menu_image_load_fixed(&menufont_blocked, 2);
    menu_image_load_fixed(&menufont_frozen, 3);
}

// The two marks (menu resources 40 and 48, palette 39), read and loaded.
void menufont_marks_get(void)
{
    menufont_blocked.slot = 0;
    menu_image_from_res(&menufont_blocked, 40, 39);
    menu_image_from_res(&menufont_frozen, 48, 39);
    menufont_marks_load();
}

// A mark at a cell's place.
void menu_draw_mark(menu_prims *prims, int x, int y, menu_image *image)
{
    SPRT *s;

    s = (SPRT *)prims->next;
    prims->next += sizeof(SPRT);
    *(unsigned long *)&s->r0 = 0x80808080;
    menu_image_sprite(s, image, x - 2, y + 6);
    setlen(s, 4);
    setcode(s, 0x64);
    addPrim(prims->ot, s);
}

void menu_draw_blocked(menu_prims *prims, int x, int y)
{
    menu_draw_mark(prims, x, y, &menufont_blocked);
}

void menu_draw_frozen(menu_prims *prims, int x, int y)
{
    menu_draw_mark(prims, x, y, &menufont_frozen);
}

// A flat triangle from three corners and a colour word (with its code).
void menu_draw_triangle(menu_prims *prims, menu_tri *tri)
{
    POLY_F3 *p;

    p = (POLY_F3 *)prims->next;
    prims->next += sizeof(POLY_F3);
    *(long *)&p->x0 = tri->v[0];
    *(long *)&p->x1 = tri->v[1];
    *(long *)&p->x2 = tri->v[2];
    *(unsigned long *)&p->r0 = tri->color;
    setlen(p, 4);
    setcode(p, 0x20);
    addPrim(prims->ot, p);
}

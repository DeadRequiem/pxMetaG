// The game's text: its font (12 by 12 kanji at 2 bits a pixel, narrower ASCII signs, small rubi signs for readings),
// laid out and drawn into a 4-bit buffer that goes to VRAM. The high 2 bits of each pixel pick one of four palettes.
#include "sdk.h"
#include "cache.h"
#include "gcl.h"
#include "textfont.h"

unsigned char *font_sets[4] = {0};      // 36 bytes a kanji; 0 the resident set, 2 a script's, 3 subtitles'

unsigned long *font_ascii = 0;          // a word for each ASCII sign: rows down << 28, width << 24, bitmap offset
unsigned char *font_bitmaps = 0;        // the ASCII signs' bitmaps
int font_rubi_on = 1;                   // readings drawn (the overline then sits 4 rows up, not 2)
unsigned char *font_rubi = 0;           // the rubi signs: 10 bytes each, a width then 6 rows
int font_overline = 0;                  // a line over the text, in a #T span
int font_palette = 0;
int font_in_span = 0;                   // in a #T or #R span, which ends at }
int font_rubi_state = 0;                // 1 a span begun, 2 a line broke inside it

unsigned char *font_data;               // the resident font file
int font_span_x;                        // the span the reading goes over: its start, its line's y, its end
int font_span_y;
int font_span_end;

// Loads the resident font and the rubi signs from the cache and turns the font's big-endian words round.
void font_load(void)
{
    unsigned long *p;
    unsigned char *b;

    font_data = GV_GetCache(cache_id(0xCA68, 'r'));
    if (font_data == 0) {
        return;
    }
    font_rubi = GV_GetCache(cache_id(0xE0E3, 'r'));
    *(unsigned long *)font_data = font_data[0] << 24 | font_data[1] << 16 | font_data[2] << 8 | font_data[3];
    *(unsigned long *)(font_data + 4) = font_data[4] << 24 | font_data[5] << 16 | font_data[6] << 8 | font_data[7];
    font_ascii = (unsigned long *)(font_data + 8);
    font_bitmaps = font_data + *(unsigned long *)font_data;
    font_sets[0] = font_data + *(unsigned long *)(font_data + 4);
    for (p = font_ascii; p < (unsigned long *)font_bitmaps; p++) {
        b = (unsigned char *)p;
        *p = b[0] << 24 | b[1] << 16 | b[2] << 8 | b[3];
    }
}

void font_set_kanji(int set, unsigned char *p)
{
    font_sets[set] = p;
}

void func_800471EC(void)
{
}

static const font_text font_blank = {0};

// A text window drawn into area of VRAM, its palettes at clut_x, clut_y.
void font_open(font_text *f, RECT *area, int clut_x, int clut_y)
{
    *f = font_blank;
    f->area = area;
    f->rect = *area;
    f->clut_rect.w = 16;
    f->clut_rect.h = 1;
    f->clut_rect.x = clut_x;
    f->clut_rect.y = clut_y;
    font_layout(f, -1, -1, 0, 0, 4, 0);
}

// Sets what is not negative; the characters and lines a window holds are kept within what its area takes.
// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
int font_layout(font_text *f, int cols, int rows, int xgap, int ygap, int tab, int flags)
{
    int max_cols;
    int max_rows;
    int n;

    if (flags >= 0) {
        f->flags = flags;
    }
    if (tab >= 0) {
        f->tab = tab;
    }
    if (xgap >= 0) {
        f->xgap = xgap;
    }
    if (ygap >= 0) {
        f->ygap = ygap;
    }
    max_cols = f->area->w * 4 / (f->xgap + 12);
    max_rows = f->area->h / (f->ygap + 12);
    if (!(flags & 2)) {
        n = max_cols;
    } else {
        n = max_cols + 1;
    }
    if (cols > 0 && cols <= n) {
        f->cols = cols;
    } else if (f->cols == 0 || f->cols > n) {
        f->cols = n;
    }
    if (rows > 0 && rows <= max_rows) {
        f->rows = rows;
    } else if (f->rows == 0 || f->rows > max_rows) {
        f->rows = max_rows;
    }
    return 0;
}

// Palette n: the background, two shades between, the colour.
// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
void font_set_color(font_text *f, int n, int color, int back)
{
    unsigned short *clut;
    int i;
    int r0;
    int g0;
    int b0;
    int r1;
    int g1;
    int b1;

    if (n < 4) {
        r0 = color & 0x1F;
        r1 = back & 0x1F;
        g0 = color >> 5 & 0x1F;
        g1 = back >> 5 & 0x1F;
        b0 = color >> 10 & 0x1F;
        b1 = back >> 10 & 0x1F;
        clut = f->clut + n * 4;
        clut[0] = back;
        clut[1] = (r0 + r1 * 2) / 3 | (g0 + g1 * 2) / 3 << 5 | (b0 + b1 * 2) / 3 << 10;
        clut[2] = (r0 * 2 + r1) / 3 | (g0 * 2 + g1) / 3 << 5 | (b0 * 2 + b1) / 3 << 10;
        clut[3] = color;
        for (i = 0; i < 4; i++) {
            if (clut[i] != 0) {
                clut[i] |= 0x8000;
            }
        }
    }
}

// Sizes the window's pixels from its layout; returns the bytes its buffer needs (the palettes first).
int font_buffer_size(font_text *f)
{
    f->width = (f->xgap + 12) * f->cols - f->xgap;
    f->pitch = (f->width + 7) / 8 * 4;
    f->height = (f->ygap + 12) * f->rows + 2;
    f->rect.w = f->pitch / 2;
    f->rect.h = f->height;
    return f->pitch * f->height + 32;
}

void font_set_buffer(font_text *f, unsigned char *buf)
{
    f->clut = (unsigned short *)buf;
    f->pixels = buf + 32;
}

unsigned short *font_buffer(font_text *f)
{
    return f->clut;
}

// A 2-byte code's kanji: set << 12 | its number from 1; 0 or less none.
// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
int font_kanji(int code)
{
    int c;
    int n;
    int set;

    c = code & ~0x6000;
    if (c <= 0x81FF) {
        n = c - 0x8101;
    } else if (c <= 0x82FF) {
        n = c - 0x8201;
    } else if (c <= 0x95FF) {
        n = c / 256 + 0x8F71;
        n = c - n;
    } else if (c <= 0x99FF) {
        n = c / 256 + 0x956B;
        n = (c - n) | 0x1000;
    } else {
        set = (c - 0x9A00) / 512;
        n = set * 512 + 0x9A00;
        c -= n;
        n = c / 256 + 1;
        n = (c - n) | (set + 2) << 12;
    }
    return n + 1;
}

unsigned long font_ascii_sign(int c)
{
    if (c > 0) {
        if (c > 128) {
            c -= 34;
        }
        c -= 32;
    }
    return font_ascii[c];
}

// Draws a kanji (12 rows of 3 bytes) at x, y; with none, fills its cell with the palette's background.
// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
void font_draw_kanji(unsigned char *buf, int x, int y, int pitch, unsigned char *kanji)
{
    unsigned char *p;
    unsigned char *q;
    unsigned char *glyph;
    unsigned char fill;
    int hi;
    int lo;
    unsigned char g;
    unsigned char v;
    unsigned int row;
    int col;
    int ly;
    int start;
    int shift;
    int bits;

    fill = font_palette << 6 | font_palette << 2;
    if (font_overline) {
        if (font_rubi_on) {
            ly = y - 4;
        } else {
            ly = y - 2;
        }
        p = buf + (x + 5) / 2;
        p[(ly - 1) * pitch] |= fill | 0x33;
        p[ly * pitch] |= fill | 0x33;
    }
    p = buf + x / 2 + y * pitch;
    glyph = kanji;
    if (!(x & 1)) {
        if (glyph == 0) {
            for (row = 0; row < 12; row++) {
                *p++ = fill;
                *p++ = fill;
                *p++ = fill;
                *p++ = fill;
                *p++ = fill;
                *p++ = fill;
                p += pitch - 6;
            }
            return;
        }
        for (row = 0; row < 12; row++) {
            *p++ = fill | (*glyph >> 6 | (*glyph & 0x30));
            *p++ = fill | ((*glyph & 0xC) >> 2 | (*glyph & 3) << 4);
            glyph++;
            *p++ = fill | (*glyph >> 6 | (*glyph & 0x30));
            *p++ = fill | ((*glyph & 0xC) >> 2 | (*glyph & 3) << 4);
            glyph++;
            *p++ = fill | (*glyph >> 6 | (*glyph & 0x30));
            *p = fill | ((*glyph & 0xC) >> 2 | (*glyph & 3) << 4);
            p = p + pitch - 5;
            glyph++;
        }
        return;
    }
    bits = 4;
    if (glyph == 0) {
        hi = fill & 0xF0;
        lo = fill & 0xF;
        for (row = 0; row < 12; row++) {
            *p = (*p & 0xF) | hi;
            p++;
            *p++ = fill;
            *p++ = fill;
            *p++ = fill;
            *p++ = fill;
            *p++ = fill;
            *p = (*p & 0xF0) | lo;
            p += pitch - 6;
        }
        return;
    }
    start = 1 - x % 2;
    fill = font_palette << 2;
    g = *glyph;
    for (row = 0; row < 12; row++) {
        shift = start * 4;
        q = p;
        for (col = 0; col < 12; col++) {
            v = fill | g >> 6;
            if (--bits == 0) {
                g = *++glyph;
                bits = 4;
            } else {
                g <<= 2;
            }
            *q |= v << (4 - shift);
            if (shift == 0) {
                q++;
                shift = 4;
            } else {
                shift = 0;
            }
        }
        p += pitch;
    }
}

// Draws ASCII sign c at x, y and returns its width; 0 draws a dash 18 wide, 255 and above nothing.
// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
int font_draw_ascii(unsigned char *buf, int x, int y, int pitch, unsigned char c)
{
    unsigned char *p;
    unsigned char *q;
    unsigned char *bits;
    unsigned long sign;
    unsigned char fill;
    unsigned char g;
    unsigned char v;
    int w;
    int h;
    int ly;
    int n;
    int start;
    int shift;
    int left;
    int row;
    int col;

    p = buf + x / 2 + y * pitch;
    if (c != 0 && c < 255) {
        sign = font_ascii_sign(c);
        bits = font_bitmaps + (sign & 0xFFFFFF);
        w = sign >> 24 & 0xF;
        h = 12;
        if (font_overline) {
            n = (w + 1) / 2 - 1;
            if (font_rubi_on) {
                ly = y - 4;
            } else {
                ly = y - 2;
            }
            fill = font_palette << 2 | font_palette << 6;
            q = buf + (x + n) / 2;
            q[(ly - 1) * pitch] |= fill | 0x33;
            q[ly * pitch] |= fill | 0x33;
        }
        p += pitch * (sign >> 28);
        left = 4;
        g = *bits++;
        fill = font_palette << 2;
        q = p;
        for (row = 0; row < h; row++) {
            shift = (1 - x % 2) * 4;
            for (col = 0; col < w; col++) {
                v = g >> 6;
                if (--left == 0) {
                    g = *bits++;
                    left = 4;
                } else {
                    g <<= 2;
                }
                v = fill | v;
                *q |= v << (4 - shift);
                if (shift == 0) {
                    q++;
                    shift = 4;
                } else {
                    shift = 0;
                }
            }
            p += pitch;
            q = p;
        }
    } else {
        if (c != 0) {
            return 0;
        }
        n = 18;
        start = x % 2;
        fill = font_palette << 6 | 0x33 | font_palette << 2;
        p += pitch * 5;
        if (start > 0) {
            n = start + 16;
            *p |= fill >> start * 4;
            p++;
        }
        while (n >= 2) {
            *p++ |= fill;
            n -= 2;
        }
        if (n > 0) {
            shift = (2 - n) * 4;
            *p |= fill << (4 - shift);
        }
        w = 18;
    }
    return w;
}

// The width a code takes: 0 for 0x8000, 12 for kanji, # and codes 0x8010 to 0x801F.
int font_code_width(int code)
{
    if (code == 0x8000) {
        return 0;
    }
    if (code > 0x80FF) {
        return 12;
    }
    if (code != 0x8023 && (unsigned int)(code - 0x8010) >= 16) {
        return font_ascii_sign(code & 0xFF) >> 24 & 0xF;
    }
    return 12;
}

void font_show_rubi(int on)
{
    font_rubi_on = on;
}

void font_span_start(int end, int x, int y)
{
    font_span_x = x;
    font_span_y = y;
    font_span_end = end;
}

void font_span_close(int end)
{
    font_span_end = end;
}

// A code's rubi sign from 1; 0 a space, -1 none.
int font_rubi_sign(int code)
{
    if (code <= 0x80FF) {
        if ((unsigned int)(code - 0x8030) < 10) {
            return code - 0x7FDF;
        }
        if ((unsigned int)(code - 0x8041) < 26) {
            return code - 0x7FE6;
        }
        if ((unsigned int)(code - 0x802D) < 2) {
            return code - 0x7FB8;
        }
        if (code == 0x807F) {
            return 118;
        }
        if (code == 0x802D) {
            return 117;
        }
        if (code == 0x8020) {
            return 0;
        }
    } else {
    if ((unsigned int)(code - 0x8201) < 77) {
        return code - 0x8200;
    }
    if (code == 0x824F) {
        return 78;
    }
    if (code == 0x8252) {
        return 79;
    }
    if (code == 0x8253) {
        return 80;
    }
    if (code == 0x9006) {
        return 117;
    }
    if (code == 0x9001) {
        return 0;
    }
    }
    return -1;
}

// The width of a reading up to its }, its signs counted into *count.
int font_rubi_width(int *count, unsigned char *s)
{
    unsigned char *rubi;
    unsigned char *p;
    int code;
    int w;
    int n;
    int i;

    rubi = font_rubi;
    w = 0;
    n = 0;
    p = s;
    for (;;) {
        if (*p < 0x80) {
            code = *p++ | 0x8000;
        } else {
            code = p[0] << 8 | p[1];
            p += 2;
        }
        code &= ~0x6000;
        if (code == 0x807D) {
            break;
        }
        i = font_rubi_sign(code);
        if (i < 0) {
            printf("Wrong rubi code %x\n", code);
            i = 0;
        }
        if (i == 0) {
            w += 4;
        } else {
            w += rubi[(i - 1) * 10];
        }
        n++;
    }
    *count = n;
    return w;
}

// Draws rubi sign n (from 0) at x, y; returns its width.
// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
int font_draw_rubi_sign(unsigned char *buf, int x, int y, int pitch, int n)
{
    unsigned char *p;
    unsigned char *q;
    unsigned char *src;
    unsigned char *sign;
    int w;
    unsigned char g;
    unsigned char v;
    int row;
    int col;
    int start;
    int shift;
    int left;

    start = 1 - x % 2;
    p = buf + x / 2 + y * pitch;
    sign = font_rubi + n * 10;
    w = *sign++;
    q = p;
    for (row = 0; row < 6; row++) {
        src = sign + row / 2 * 3;
        shift = start * 4;
        if (row & 1) {
            src++;
        }
        g = *src++;
        if (row & 1) {
            g <<= 4;
            left = 2;
        } else {
            left = 4;
        }
        for (col = 0; col < w; col++) {
            v = g >> 6;
            if (--left == 0) {
                g = *src++;
                left = 4;
            } else {
                g <<= 2;
            }
            *q |= v << (4 - shift);
            if (shift == 0) {
                q++;
                shift = 4;
            } else {
                shift = 0;
            }
        }
        p += pitch;
        q = p;
    }
    return w;
}

// Draws reading s over the span ending at x on the line at y, spread over the span (4 at most between signs).
// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
void font_draw_rubi(unsigned char *buf, int x, int y, int pitch, unsigned char *s)
{
    int count;
    int w;
    int span;
    int dy;
    int gap;
    int code;
    int i;

    if (buf == 0) {
        return;
    }
    w = font_rubi_width(&count, s);
    if (font_span_y < y) {
        span = font_span_end - font_span_x;
        if (x / 2 < span) {
            dy = font_span_y;
        } else {
            dy = y;
            font_span_x = 0;
            span = x;
        }
    } else {
        dy = y;
        span = x - font_span_x;
    }
    gap = 1;
    if (--count > 0 && w - span < 0) {
        gap = (span - w) / count;
        if (gap > 4) {
            gap = 4;
        }
        if (gap <= 0) {
            gap = 1;
        }
    }
    w += gap * count;
    x = font_span_x + (span - w) / 2;
    if (font_span_end < x + w) {
        x = font_span_end - w;
    }
    if (x < 0) {
        x = 0;
    }
    for (;;) {
        if (*s < 0x80) {
            code = *s++ | 0x8000;
        } else {
            code = s[0] << 8 | s[1];
            s += 2;
        }
        code &= ~0x6000;
        if (code == 0x807D) {
            break;
        }
        i = font_rubi_sign(code);
        if (i < 0) {
            printf("Wrong rubi code %x\n", code);
            i = 0;
        }
        if (i == 0) {
            x = x + 4 + gap;
        } else {
            x += font_draw_rubi_sign(buf, x, dy - 6, pitch, i - 1) + gap;
        }
    }
}

// Draws text s from x, y in palette: kanji and ASCII signs, # commands, line breaks, tabs, readings over spans.
// Returns 0 when all of s is drawn, 1 if a line wrapped, or 0x80000000 | the offset where it stopped (out of
// room, or at #W once something is drawn).
// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
int font_draw(font_text *f, int x, int y, unsigned char *s, int palette)
{
    unsigned char *pixels;
    unsigned char *mark;
    int drawn;
    int lines;
    int limit;
    int h;
    int pitch;
    int result;
    int c;
    unsigned char *p;
    int step;
    int code;
    int wrapped;
    int cx;
    int cy;
    unsigned char *glyph;
    int n;
    int k;
    int idx;
    int dy;
    int next;

    if (font_data == 0) {
        return 0;
    }
    lines = 0;
    limit = f->width;
    font_overline = 0;
    pixels = f->pixels;
    h = f->height;
    if (!(f->flags & 2)) {
        limit -= 12;
    }
    cx = x;
    p = s;
    result = 0;
    drawn = 0;
    font_palette = palette;
    f->widest = 0;
    f->bottom = f->ygap + 14;
    f->flags &= ~0x10;
    wrapped = 0;
    pitch = f->pitch;
    cy = y;
    if (*s == 0) {
        return result;
    }
    do {
        if (*p < 0x80) {
            code = *p | 0x8000;
        } else {
            code = p[0] << 8 | p[1];
        }
        c = code & ~0x6000;
        if (code <= 0x801F) {
            if (*p < 0x80) {
                code = *p++ | 0x8000;
            } else {
                code = p[0] << 8 | p[1];
                p += 2;
            }
            goto control;
        }
        if (c == 0x8023) {
            if (*p < 0x80) {
                p++;
            } else {
                p += 2;
            }
            if (*p < 0x80) {
                k = *p++ | 0x8000;
            } else {
                k = p[0] << 8 | p[1];
                p += 2;
            }
            k &= ~0x6000;
            switch (k) {
            case 0x8052:
                p += 2;
            case 0x807B:
                font_in_span = 1;
                if (font_rubi_on) {
                    font_rubi_state = 1;
                    font_span_start(limit, cx, cy);
                    if (*p < 0x80) {
                        k = *p | 0x8000;
                    } else {
                        k = p[0] << 8 | p[1];
                    }
                    if ((k & ~0x6000) == 0x8021) {
                        p += 2;
                    }
                } else {
                    if (*p < 0x80) {
                        k = *p | 0x8000;
                    } else {
                        k = p[0] << 8 | p[1];
                    }
                    k &= ~0x6000;
                    if (k == 0x8021) {
                        while (k != 0x9002) {
                            if (*p < 0x80) {
                                k = *p++ | 0x8000;
                            } else {
                                k = p[0] << 8 | p[1];
                                p += 2;
                            }
                            k &= ~0x6000;
                            if (k == 0x802C) {
                                break;
                            }
                        }
                    }
                }
                goto control;
            case 0x802D:
            case 0x9006:
                step = font_draw_ascii(pixels, cx, cy, pitch, 0);
                goto next;
            case 0x8053:
                code = 0x8009;
                goto control;
            case 0x8057:
                if (f->widest < cx) {
                    f->widest = cx;
                }
                if (drawn != 0) {
                    goto stop;
                }
                step = 0;
                goto next;
            case 0x8054:
                p += 2;
                if (f->ygap >= 3) {
                    font_overline = 1;
                }
                font_in_span = 1;
                goto control;
            case 0x8032:
                c = 0x807E;
                goto sign;
            case 0x901D:
                if ((var_link[2] & 7) == 2) {
                    c = 0x9024;
                } else {
                    c = 0x901D;
                }
                goto sign;
            case 0x901E:
            case 0x9024:
                switch (var_link[2] & 7) {
                case 0:
                    c = k;
                    break;
                case 1:
                    c = 0x9018;
                    break;
                case 2:
                    c = 0x901D;
                    break;
                }
                goto sign;
            case 0x8031:
                c = 0x8040;
                goto sign;
            case 0x804E:
                code = 0x800A;
                goto control;
            default:
                p -= 4;
                goto control;
            }
        }
        if (font_in_span && (c == 0x9002 || c == 0x9004 || c == 0x807D)) {
            if (font_rubi_state == 1 && (c == 0x9002 || c == 0x9004)) {
                font_draw_rubi(pixels, cx, cy, pitch, p + 2);
            }
            font_rubi_state = 0;
            do {
                if (*p < 0x80) {
                    c = *p++ | 0x8000;
                } else {
                    c = p[0] << 8 | p[1];
                    p += 2;
                }
                c &= ~0x6000;
            } while (c != 0x807D);
            if (*p < 0x80) {
                c = *p | 0x8000;
            } else {
                c = p[0] << 8 | p[1];
            }
            if (c == 0x8023) {
                if (*p < 0x80) {
                    p++;
                } else {
                    p += 2;
                }
            }
            font_overline = 0;
            font_in_span = 0;
            step = 0;
            goto next;
        }
        if (c == 0x807C) {
            if (*p < 0x80) {
                p++;
            } else {
                p += 2;
            }
            code = 0x800A;
        }
    control:
        if (code <= 0x801F) {
            switch (code) {
            case 0x800A:
                if (wrapped == 0) {
                    if (f->widest < cx) {
                        f->widest = cx;
                    }
                    cx = x;
                    lines++;
                    dy = f->ygap + 12;
                    cy += dy;
                    f->bottom = cy + 14;
                    if (cy + 11 >= h || (f->flags & 1) || lines >= f->rows) {
                        goto stop;
                    }
                } else {
                    wrapped = 0;
                }
                break;
            case 0x8009:
                n = (f->xgap + 12) * f->tab;
                if (n > 0) {
                    cx = (cx / n + 1) * n;
                }
                break;
            case 0x800C:
                if (*p < 0x80) {
                    code = *p++ | 0x8000;
                } else {
                    code = p[0] << 8 | p[1];
                    p += 2;
                }
                font_palette = code - 0x8030;
                break;
            }
        } else {
            mark = p;
            if (*p < 0x80) {
                code = *p++ | 0x8000;
            } else {
                code = p[0] << 8 | p[1];
                p += 2;
            }
            c = code & ~0x6000;
        sign:
            if (c <= 0x80FF) {
                step = font_draw_ascii(pixels, cx, cy, pitch, c & 0xFF) + f->xgap;
                if (c == 0x8021 || c == 0x803F) {
                    if (*p < 0x80) {
                        c = *p | 0x8000;
                    } else {
                        c = p[0] << 8 | p[1];
                    }
                    c &= ~0x6000;
                    if (c != 0x8021 && c != 0x803F) {
                        if ((unsigned int)(c - 0x8028) >= 2 && (unsigned int)(c - 0x9009) >= 6 && c != 0x9015) {
                            step += 8;
                        } else {
                            step += 2;
                        }
                    }
                }
            } else {
                idx = font_kanji(c);
                if (idx > 0) {
                    glyph = font_sets[idx >> 12] + ((idx & 0xFFF) - 1) * 36;
                } else {
                    glyph = 0;
                }
                font_draw_kanji(pixels, cx, cy, pitch, glyph);
                step = f->xgap + 12;
            }
            drawn = 1;
        next:
            if (*p < 0x80) {
                c = *p | 0x8000;
            } else {
                c = p[0] << 8 | p[1];
            }
            next = c & ~0x6000;
            n = font_code_width(next);
            if (n > 0 && cx + step + n + f->xgap - 1 >= limit) {
                if (!(f->flags & 2)) {
                    if (code & 0x2000) {
                        font_draw_kanji(pixels, cx, cy, pitch, 0);
                        p = mark;
                        step = 0;
                    } else if (c & 0x4000) {
                        code = next;
                        if (font_in_span && (code == 0x9002 || code == 0x9004 || code == 0x807D)) {
                            goto advance;
                        }
                        if (p[2] < 0x80) {
                            k = p[2] | 0x8000;
                        } else {
                            k = p[2] << 8 | p[3];
                        }
                        if (code == 0x9003 || !(k & 0x4000) || (k & ~0x6000) == 0x8123) {
                            if (*p < 0x80) {
                                code = *p++ | 0x8000;
                            } else {
                                code = p[0] << 8 | p[1];
                                p += 2;
                            }
                            c = code & ~0x6000;
                            if (c <= 0x80FF) {
                                step += font_draw_ascii(pixels, cx + step, cy, pitch, c & 0xFF);
                            } else {
                                idx = font_kanji(c);
                                if (idx > 0) {
                                    glyph = font_sets[idx >> 12] + ((idx & 0xFFF) - 1) * 36;
                                } else {
                                    glyph = 0;
                                }
                                font_draw_kanji(pixels, cx + step, cy, pitch, glyph);
                                step += 12;
                            }
                        }
                    }
                }
                if (font_rubi_state) {
                    font_span_close(cx + step);
                }
                result = 1;
                if (f->widest < cx + step) {
                    f->widest = cx + step;
                }
                wrapped = 1;
                cx = x;
                lines++;
                dy = f->ygap + 12;
                cy += dy;
                f->bottom = cy + 14;
                if (!(f->flags & 1) && cy + 11 < h && lines < f->rows) {
                    goto widest;
                }
                if (font_rubi_state) {
                    font_rubi_state = 2;
                }
                if (*p != 0) {
                    goto stop;
                }
                return 0;
            }
        advance:
            wrapped = 0;
            cx += step;
        widest:
            if (f->widest < cx) {
                f->widest = cx;
            }
        }
    } while (*p != 0);
    return result;
stop:
    if (f->widest < cx) {
        f->widest = cx;
    }
    return (p - s) | 0x80000000;
}

// Clears the window's pixels, unless they are clear already.
void font_clear(font_text *f)
{
    unsigned long *p;
    int n;

    if (!(f->flags & 0x10)) {
        n = f->pitch * f->height / sizeof(long);
        p = (unsigned long *)f->pixels;
        while (n > 0) {
            *p++ = 0;
            n--;
        }
        f->flags |= 0x10;
    }
}

void font_upload(font_text *f)
{
    LoadImage(&f->rect, (unsigned long *)f->pixels);
}

void font_upload_clut(font_text *f)
{
    LoadImage(&f->clut_rect, (unsigned long *)f->clut);
}

int font_print(font_text *f, unsigned char *s)
{
    font_clear(f);
    return font_draw(f, 0, f->ygap, s, f->palette);
}

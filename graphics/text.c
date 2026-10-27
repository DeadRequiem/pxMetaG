// Texture table: 512 slots by code (searched from code % 512), each with its tpage, clut and place in the
// page; the textures in use can be saved to resident memory and restored after a stage change.
#include "sdk.h"
#include "dg.h"
#include "error.h"
#include "resident.h"
#include "text.h"

int text_resident_count;
dg_texture *text_resident;

int text_last_missing = -1;             // last code reported missing

dg_texture text_none = {0};             // what an unknown code gets

dg_texture text_table[512];

// 1 + its slot if found; 0 + the first free slot if not; 0 + no slot (0) if the table is full.
int text_find(int code, dg_texture **out)
{
    dg_texture *t;
    int i, start;

    start = code % 512;
    t = &text_table[start];
    i = start;
    do {
        if (t->id == 0) {
            *out = t;
            return 0;
        }
        if (t->id == code) {
            *out = t;
            return 1;
        }
        i++;
        t++;
        if (i == 512) {
            t = text_table;
            i = 0;
        }
    } while (i != start);
    *out = 0;
    return 0;
}

void text_clear(void)
{
    dg_texture *t;
    int i;

    t = text_table;
    for (i = 512; i > 0; i--) {
        t->id = 0;
        t->resident = 0;
        t++;
    }
}

// Unknown code: text_none, and the code is reported (once).
dg_texture *text_get(int code)
{
    dg_texture *t;

    if (!text_find(code, &t)) {
        if (code != text_last_missing) {
            print_error("texture not found %d\n", code);
            text_last_missing = code;
        }
        t = &text_none;
    }
    return t;
}

// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
// mode 0 4-bit, 1 8-bit. A code already set may only be set again if it came from the resident copy.
void text_set(int code, int mode, int abr, RECT *img, RECT *clut, int extra)
{
    dg_texture *t;
    int x, y, w, h, u;
    short cx;
    int cy;

    if (text_find(code, &t)) {
        if (t->resident) {
            t->id = 0;
        } else {
            assertion_failed("text.c", 171);
        }
    }
    if (!t) {
        assertion_failed("text.c", 174);
    }
    if (t->id != 0) {
        assertion_failed("text.c", 175);
    }
    t->id = code;
    t->extra = extra;
    t->resident = 0;
    x = img->x;
    cx = clut->x;
    y = img->y;
    cy = clut->y;
    t->tpage = (x / 64 + (y / 256 << 4)) | (mode << 7 | abr << 5);
    t->clut = cx >> 4 | cy << 6;
    u = x % 64;
    w = img->w;
    h = img->h;
    if (mode == 0) {
        u <<= 2;
        w <<= 2;
    } else {
        u <<= 1;
        w <<= 1;
    }
    t->u = u;
    t->v = y % 256;
    t->w = w - 1;
    t->h = h - 1;
}

// x and w in VRAM's 16-bit units: 4- and 8-bit textures are scaled.
void text_image_rect(dg_texture *t, RECT *r)
{
    int tpage, x, y, w;

    tpage = t->tpage;
    x = (tpage & 0xF) << 6;
    y = (tpage & 0x10) << 4;
    switch (tpage & 0x180) {
    case 0:
        r->x = (t->u >> 2) + x;
        break;
    case 0x80:
        r->x = (t->u >> 1) + x;
        break;
    }
    r->y = t->v + y;
    r->h = t->h + 1;
    w = t->w + 1;
    switch (tpage & 0x180) {
    case 0:
        w /= 2;
    case 0x80:
        w /= 2;
    }
    r->w = w;
}

// case 1 can never match (the mode bits are 0x180): 8-bit textures get a 0-wide clut.
void text_clut_rect(dg_texture *t, RECT *r)
{
    int clut, x, y, w;

    clut = t->clut;
    x = (clut & 0x3F) << 4;
    y = (clut & 0x7FC0) / 64;
    w = 0;
    switch (t->tpage & 0x180) {
    case 0:
        w = 16;
        break;
    case 1:
        w = 256;
        break;
    }
    r->x = x;
    r->y = y;
    r->w = w;
    r->h = 1;
}

void text_clear_resident(void)
{
    text_resident_count = 0;
    text_resident = 0;
}

void text_save_resident(void)
{
    dg_texture *t, *dst;
    int i, n;

    if (text_resident) {
        assertion_failed("text.c", 287);
    }
    t = text_table;
    n = 0;
    for (i = 512; i > 0; i--) {
        if (t->id) {
            n++;
        }
        t++;
    }
    if (n) {
        text_resident_count = n;
        dst = (dg_texture *)resident_alloc(n * sizeof(dg_texture));
        text_resident = dst;
        t = text_table;
        for (i = 512; i > 0; i--) {
            if (t->id) {
                *dst++ = *t;
            }
            t++;
        }
    }
}

// Marked resident, so text_set may set them again.
void text_restore_resident(void)
{
    dg_texture *src, *t;
    int n;

    if (!text_resident) {
        return;
    }
    src = text_resident;
    for (n = text_resident_count; n > 0; n--) {
        text_find(src->id, &t);
        *t = *src;
        t->resident = 1;
        src++;
    }
}

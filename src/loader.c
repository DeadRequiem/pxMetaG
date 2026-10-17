// Graphics file loaders, run by cache_enter_file by extension letter (dgd_init registers them): models (k) and
// model archives (z) get their offsets made pointers and shared vertices linked to the parent's packets; PCX
// pictures (p) go to VRAM as textures; n, o, i, s only get their offsets made pointers.
#include "sdk.h"
#include "dg.h"
#include "error.h"
#include "cache.h"
#include "mem.h"
#include "gvd.h"
#include "text.h"
#include "loader.h"

unsigned char loader_corners[4] = { 0, 1, 3, 2 }; // packet corner of each polygon corner

unsigned char loader_line[128];         // one 16-colour line, its 4 planes unpacked

// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
// Each corner whose vertex has a pad gets index bit 0x80, and the pad becomes that point's byte offset in the
// parent's packets. Once only: a part whose corners already have 0x80 is left alone.
void loader_link_parent(dg_model *m, dg_model *parent)
{
    unsigned char *f, *g;
    SVECTOR *v, *w, *s;
    int n, k, c, seen, d;
    unsigned short pad;

    n = m->n_polys * 4;
    f = m->faces;
    v = m->vertices;
    seen = 0;
    for (; n > 0; n--, f++) {
        c = *f;
        s = &v[c];
        if (s->pad != -1) {
            seen |= c;
            *f = (unsigned int)c | 0x80;
        }
    }
    if (seen & 0x80) {
        return;
    }
    w = m->vertices;
    for (n = m->n_vertices; n > 0; n--, w++) {
        pad = w->pad;
        if (pad == 0xFFFF) {
            continue;
        }
        g = parent->faces;
        for (k = parent->n_polys * 4; k > 0; k--, g++) {
            if ((*g & 0x7F) == pad) {
                goto found;
            }
        }
        print_error("search %d failed\n", pad);
        assertion_failed("loader.c", 123);
    found:
        d = g - parent->faces;
        w->pad = d / 4 * 52 + loader_corners[d & 3] * 12 + 8;
    }
}

int loader_init_kmd(void *data, int id)
{
    dg_kmd *kmd;
    dg_model *part;
    int n;

    kmd = data;
    n = kmd->n_parts;
    if (kmd->count <= 0 || n >= 256 || n < kmd->count) {
        assertion_failed("loader.c", 148);
    }
    part = kmd->parts;
    while (--n >= 0) {
        if (part->vertices) {
            part->vertices = (SVECTOR *)((char *)part->vertices + (int)kmd);
        }
        if (part->faces) {
            part->faces = part->faces + (int)kmd;
        }
        if (part->normals) {
            part->normals = (SVECTOR *)((char *)part->normals + (int)kmd);
        }
        if (part->normal_idx) {
            part->normal_idx = (unsigned long *)((char *)part->normal_idx + (int)kmd);
        }
        if (part->uvs) {
            part->uvs = part->uvs + (int)kmd;
        }
        if (part->textures) {
            part->textures = (unsigned short *)((char *)part->textures + (int)kmd);
        }
        if (part->parent >= 0) {
            loader_link_parent(part, &kmd->parts[part->parent]);
        }
        part++;
    }
    return 1;
}

int loader_init_n(void *data, int id)
{
    long *h = data;

    h[1] = (long)h + h[1];
    return 1;
}

// (count + 2) x size halfwords after the 16-byte head, then the data.
int loader_init_o(void *data, int id)
{
    long *h = data;

    h[3] = (long)(h + 4);
    h[0] = (long)h + 16 + (h[1] + 2) * h[2] * 2;
    return 1;
}

int loader_init_i(void *data, int id)
{
    long *h = data;

    h[2] = (long)h + h[2];
    h[3] = (long)h + h[3];
    h[4] = (long)h + h[4];
    return 1;
}

int loader_init_s(void *data, int id)
{
    long *h = data;

    h[1] = (long)h + h[1];
    h[2] = (long)h + h[2];
    h[3] = (long)h + h[3];
    h[4] = (long)h + h[4];
    h[5] = (long)h + h[5];
    return 1;
}

// Light files need nothing.
int DG_LoadInitLit(void *data, int id)
{
    return 1;
}

// PCX RLE: a byte > 0xC0 repeats the next one (byte - 0xC0) times. Runs must end exactly at n (asserted).
unsigned char *loader_unpack(unsigned char *src, unsigned char *dst, int n)
{
    unsigned char c;
    int k;

    do {
        c = *src++;
        if (c <= 0xC0) {
            n--;
            *dst++ = c;
        } else {
            k = c - 0xC0;
            c = *src++;
            n -= k;
            while (--k >= 0) {
                *dst++ = c;
            }
        }
    } while (n > 0);
    if (n != 0) {
        assertion_failed("loader.c", 310);
    }
    return src;
}

// 16 colours: each line's 4 planes joined into 4-bit pixels, two per byte.
unsigned char *loader_planes(unsigned char *src, unsigned char *dst, int bpl, int w, int h)
{
    unsigned char *p0, *p1, *p2, *p3, *q;
    unsigned char v, c;
    int n, k, b0, b1, b2, b3, bit, end;

    while (--h >= 0) {
        n = bpl * 4;
        q = loader_line;
        do {
            v = *src++;
            if (v <= 0xC0) {
                n--;
                *q++ = v;
            } else {
                k = v - 0xC0;
                v = *src++;
                n -= k;
                while (--k >= 0) {
                    *q++ = v;
                }
            }
        } while (n > 0);
        if (n != 0) {
            assertion_failed("loader.c", 347);
        }
        p0 = loader_line;
        p1 = p0 + bpl;
        p2 = p1 + bpl;
        p3 = p2 + bpl;
        for (n = w; n > 0; n -= 4) {
            b0 = *p0++;
            b1 = *p1++;
            b2 = *p2++;
            b3 = *p3++;
            bit = 0x80;
            end = (n < 4) << 3;
            do {
                c = (bit & b0) != 0;
                if (bit & b1) {
                    c |= 2;
                }
                if (bit & b2) {
                    c |= 4;
                }
                if (bit & b3) {
                    c |= 8;
                }
                bit >>= 1;
                if (bit & b0) {
                    c |= 0x10;
                }
                if (bit & b1) {
                    c |= 0x20;
                }
                if (bit & b2) {
                    c |= 0x40;
                }
                if (bit & b3) {
                    c |= 0x80;
                }
                *dst++ = c;
                bit >>= 1;
            } while (bit != end);
        }
    }
    return src;
}

// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
// To 15-bit: black stays 0 (transparent); a colour with any of a component's low 3 bits set gets the
// semi-transparency bit.
void loader_palette(unsigned char *rgb, unsigned short *clut, int n)
{
    unsigned char r, g, b;
    unsigned short c;

    while (--n >= 0) {
        r = rgb[0];
        g = rgb[1];
        b = rgb[2];
        c = (((r | g | b) & 7) != 0) << 5;
        if (r || g || b) {
            g >>= 3;
            r >>= 3;
            c = r | ((c | b >> 3) << 5 | g) << 5;
        }
        *clut++ = c;
        rgb += 3;
    }
}

// Header flag 1: 8-bit, else 16 colours; flags 0x30: blending. Given a code, set as that texture. 0 when out
// of memory.
int DG_LoadInitPcx(void *data, int id)
{
    loader_pcx *pcx;
    loader_image *buf;
    loader_image *img;
    RECT *rect;
    unsigned short *clut;
    int w, h, x, y, size, flags, mode;

    if (((loader_pcx *)data)->magic != 12345) {
        assertion_failed("loader.c", 422);
    }
    pcx = data;
    x = pcx->xmin - 1;
    w = pcx->xmax - x;
    y = pcx->ymin - 1;
    h = pcx->ymax - y;
    flags = pcx->flags;
    mode = flags & 1;
    if (!mode) {
        w /= 2;
    }
    size = w * h;
    if (!mem_alloc_for(gv_buffer, size + 528, (int)&buf)) {
        return 0;
    }
    img = buf;
    img->clut_rect.x = pcx->clut_x;
    img->clut_rect.y = pcx->clut_y;
    img->clut_rect.w = pcx->colors;
    img->clut_rect.h = 1;
    rect = &img->rect;
    img->rect.x = pcx->x;
    img->rect.y = pcx->y;
    img->rect.w = w / 2;
    img->rect.h = h;
    if (mode) {
        pcx = (loader_pcx *)loader_unpack((unsigned char *)(pcx + 1), img->pixels, size);
        if (*(unsigned char *)pcx != 12) {
            assertion_failed("loader.c", 450);
        }
        pcx = (loader_pcx *)((unsigned char *)pcx + 1);
    } else {
        loader_planes((unsigned char *)(pcx + 1), img->pixels, pcx->bpl, w, h);
        pcx = (loader_pcx *)pcx->palette;
    }
    clut = img->clut;
    loader_palette((unsigned char *)pcx, clut, img->clut_rect.w);
    LoadImage(&img->clut_rect, (unsigned long *)clut);
    LoadImage(rect, (unsigned long *)(rect + 1));
    GV_FreeMemory2(gv_buffer, (char **)&buf);
    if (id) {
        text_set(id & 0xFFFF, flags & 1, (flags & 0x30) >> 4, rect, &img->clut_rect, img->clut_rect.w);
    }
    return 1;
}

// Each model also entered in the cache as a k file of its name's code.
int DG_LoadInitKmdar(void *data, int id)
{
    long *ar;
    long *e;
    dg_kmd *kmd;
    dg_model *part;
    char *base;
    int n, k;

    ar = data;
    e = ar + 4;
    base = (char *)e + ar[2];
    for (n = ar[1]; n > 0; n--) {
        kmd = (dg_kmd *)(e + 1);
        k = kmd->n_parts;
        if (kmd->count <= 0 || k >= 256 || k < kmd->count) {
            assertion_failed("loader.c", 499);
        }
        part = kmd->parts;
        while (--k >= 0) {
            part->vertices = (SVECTOR *)((char *)part->vertices + (int)base);
            if (part->faces) {
                part->faces = part->faces + (int)base;
            }
            if (part->normals) {
                part->normals = (SVECTOR *)((char *)part->normals + (int)base);
            }
            if (part->normal_idx) {
                part->normal_idx = (unsigned long *)((char *)part->normal_idx + (int)base);
            }
            if (part->uvs) {
                part->uvs = part->uvs + (int)base;
            }
            if (part->textures) {
                part->textures = (unsigned short *)((char *)part->textures + (int)base);
            }
            if (part->parent >= 0) {
                loader_link_parent(part, &kmd->parts[part->parent]);
            }
            part++;
        }
        cache_add(cache_id(e[0], 'k'), kmd);
        e = (long *)part;
    }
    return 1;
}

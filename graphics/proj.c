// Projection renderer (third): each on-screen part's vertices projected (3 at a time) into the scratchpad, then
// each polygon's packet given its 4 screen points, dropped if facing away or wholly off one side, and tagged
// with size and depth for sorting.
#include "sdk.h"
#include "dg.h"
#include "chanl.h"
#include "gvd.h"
#include "display.h"
#include "gte.h"
#include "proj.h"

typedef struct {
    long sxy[126];                      // screen points: at most 126 vertices per part
    long opz;                           // last polygon's NCLIP
    unsigned short two_sided;           // keep polygons facing away (model flag 0x400)
    unsigned short flags;               // 1 test the screen's sides, 4 shared corners take the parent's colour
    long sz[126];                       // depths; top byte the side code
    char *base;
    SVECTOR *verts;
} proj_work;                            // scratchpad layout; base = the parent's packets

#define PROJ_WORK ((proj_work *)getScratchAddr(0))

// By a vertex's byte offset in the scratchpad: its screen point, depth, side code.
#define PROJ_SXY(o) (*(long *)(o))
#define PROJ_SZ(o) (((long *)(o))[128])
#define PROJ_CODE(o) (((unsigned char *)(o))[0x203])

void proj_unused(void)
{
}

// For polygons with a vertex shared with the parent (index bit 0x80): that corner's point comes from the
// parent's packet at the offset in the vertex's pad (flag 4: its colour too). Corners taken 0, 1, 3, 2 by
// rotating the word. Returns the average depth of its own corners.
int proj_write_shared(unsigned long w, char *pack)
{
    char *base;
    SVECTOR *verts;
    long v;
    int z, n, i, k;

    base = PROJ_WORK->base;
    if (!base) {
        return 0;
    }
    z = 0;
    verts = PROJ_WORK->verts;
    n = 0;
    pack += 8;
    for (k = 8, i = 4; i > 0; i--, k += 8) {
        v = w & 0x7F;
        if (!(w & 0x80)) {
            v = (long)((long *)getScratchAddr(0) + v);
            n++;
            z += PROJ_SZ(v);
            v = PROJ_SXY(v);
        } else {
            v = (long)&verts[v];
            v = ((SVECTOR *)v)->pad;
            if (PROJ_WORK->flags & 4) {
                *(char **)(pack - 4) = base + v - 4;
            }
            v = *(long *)(base + v);
        }
        *(long *)pack = v;
        pack += 12;
        w = (w << (32 - k)) | (w >> k);
    }
    if (n == 2) {
        return z / 2;
    } else if (n == 1) {
        return z;
    } else if (n == 3) {
        return z / 3;
    }
    return 0;
}

// Tag: 0 if dropped (facing away, or with flag 1 wholly off one side); else size (NCLIP) high, average depth of
// two corners low; facing away but two-sided gets 0x10000.
POLY_GT4 *proj_write_packets(unsigned long *faces, POLY_GT4 *pack, int n)
{
    unsigned long o0, o1, o2, o3;
    int z, opz, c, b;

    while (--n >= 0) {
        o0 = *faces;
        z = 0;
        if (o0 & 0x80808080) {
            z = proj_write_shared(o0, (char *)pack);
        } else {

            o1 = o0;
            o3 = o0;
            o2 = o0;
            o0 <<= 2;
            o1 >>= 6;
            o3 >>= 22;
            o2 >>= 14;
            o0 &= 0x1FC;
            o1 &= 0x1FC;
            o3 &= 0x1FC;
            o2 &= 0x1FC;
            o0 += (unsigned long)getScratchAddr(0);
            o1 += (unsigned long)getScratchAddr(0);
            o3 += (unsigned long)getScratchAddr(0);
            o2 += (unsigned long)getScratchAddr(0);
            if (PROJ_WORK->flags & 1) {
                c = 0;
                b = PROJ_CODE(o0);
                if (b) {
                    c = b & PROJ_CODE(o1) & PROJ_CODE(o3) & PROJ_CODE(o2);
                }
                if (c) {
                    goto put;
                }
            }
            gte_ldsxy3(PROJ_SXY(o0), PROJ_SXY(o1), PROJ_SXY(o3));
            gte_nclip();
            *(long *)&pack->x3 = PROJ_SXY(o2);
            gte_stopz(&PROJ_WORK->opz);
            gte_stsxy3_gt4(pack);
            opz = PROJ_WORK->opz;
            if (opz <= 0) {
                if (!PROJ_WORK->two_sided || opz == 0) {
                    goto put;
                }
                z = ((-opz << 8) & 0xFFFE0000) | 0x10000;
            } else {
                z = (opz << 8) & 0xFFFE0000;
            }
            z |= ((PROJ_SZ(o0) + PROJ_SZ(o2)) / 2) & 0xFFFF;
        }
    put:
        *(long *)pack = z;
        pack++;
        faces++;
    }
    return pack;
}

// Side code (1 left, 2 right, 4 above, 8 below) in the top byte of a vertex's depth.
#define PROJ_CLIP(q) \
    { \
        short *pt = (short *)(q); \
        int code = 0; \
        if (pt[0] < -160) { \
            code = 1; \
        } else if (pt[0] > 160) { \
            code = 2; \
        } \
        if (pt[1] < -112) { \
            code |= 4; \
        } else if (pt[1] > 112) { \
            code |= 8; \
        } \
        PROJ_CODE(pt) = code; \
    }

// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
void proj_parts(dg_part *part, int buffer)
{
    POLY_GT4 *pack;
    dg_model *m;
    SVECTOR *verts;

    pack = part->packs[buffer];
    for (; part; part = part->next) {
        m = part->model;
        verts = m->vertices;
        if (PROJ_WORK->flags & 1) {
            SVECTOR *v;
            long *sxy, *sz;
            long w0, w1, w2, w3, w4, w5;
            int n;

            n = m->n_vertices;
            gte_ldv3c(verts);
            v = verts + 3;
            n -= 3;
            gte_rtpt_i();
            w0 = ((long *)v)[0];
            w1 = ((long *)v)[1];
            w2 = ((long *)v)[2];
            w3 = ((long *)v)[3];
            w4 = ((long *)v)[4];
            w5 = ((long *)v)[5];
            gte_stsxy3c(PROJ_WORK->sxy);
            gte_stsz3c(PROJ_WORK->sz);
            sxy = &PROJ_WORK->sxy[3];
            sz = &PROJ_WORK->sz[3];
            while (n > 0) {
                gte_ldv3_reg(w0, w1, w2, w3, w4, w5);
                v += 3;
                n -= 3;
                gte_rtpt_i();
                PROJ_CLIP(sxy - 3);
                PROJ_CLIP(sxy - 2);
                PROJ_CLIP(sxy - 1);
                w0 = ((long *)v)[0];
                w1 = ((long *)v)[1];
                w2 = ((long *)v)[2];
                w3 = ((long *)v)[3];
                w4 = ((long *)v)[4];
                w5 = ((long *)v)[5];
                gte_stsxy3c(sxy);
                gte_stsz3c(sz);
                sxy += 3;
                sz += 3;
            }
            PROJ_CLIP(sxy - 3);
            PROJ_CLIP(sxy - 2);
            PROJ_CLIP(sxy - 1);
        } else {
            SVECTOR *v;
            long *sxy, *sz;
            long w0, w1, w2, w3, w4, w5;
            int n;

            v = verts;
            n = m->n_vertices;
            gte_ldv3c(v);
            v += 3;
            gte_rtpt_i();
            w0 = ((long *)v)[0];
            w1 = ((long *)v)[1];
            w2 = ((long *)v)[2];
            w3 = ((long *)v)[3];
            w4 = ((long *)v)[4];
            w5 = ((long *)v)[5];
            gte_stsxy3c(PROJ_WORK->sxy);
            gte_stsz3c(PROJ_WORK->sz);
            sxy = &PROJ_WORK->sxy[3];
            sz = &PROJ_WORK->sz[3];
            n -= 3;
            while (n > 0) {
                gte_ldv3_reg(w0, w1, w2, w3, w4, w5);
                v += 3;
                n -= 3;
                gte_rtpt_i();
                w0 = ((long *)v)[0];
                w1 = ((long *)v)[1];
                w2 = ((long *)v)[2];
                w3 = ((long *)v)[3];
                w4 = ((long *)v)[4];
                w5 = ((long *)v)[5];
                gte_stsxy3c(sxy);
                gte_stsz3c(sz);
                sxy += 3;
                sz += 3;
            }
        }
        PROJ_WORK->two_sided = m->flags & 0x400;
        pack = proj_write_packets((unsigned long *)m->faces, pack, part->polys);
    }
}

// Side tests only for parts partly on screen, unless the object has flag 0x20; flag 8 (lit) objects point
// shared corners at the parent's colours.
void proj_render(dg_chanl *chanl, int buffer)
{
    dg_obj **q;
    dg_obj *obj;
    dg_part *part;
    int n, i, test;
    short flags;
    dg_model *m;
    MATRIX *mt;
    dg_part *parent;

    display_set_screen(&chanl->area, chanl->screen_dist);
    n = chanl->objs;
    q = (dg_obj **)chanl->queue;
    for (; n > 0; n--) {
        obj = *q++;
        if (!obj->on_screen) {
            continue;
        }
        part = obj->parts;
        test = !(obj->flags & 0x20);
        for (i = obj->n_parts; i > 0; part++, i--) {
            if (!part->on_screen) {
                continue;
            }
            m = part->model;
            parent = &obj->parts[m->parent];
            PROJ_WORK->base = (char *)parent->packs[gv_buffer];
            PROJ_WORK->verts = m->vertices;
            mt = &part->screen;
            gte_SetRotMatrix(mt);
            gte_SetTransMatrix(mt);
            flags = 0;
            if (test) {
                flags = part->on_screen == 1;
            }
            PROJ_WORK->flags = flags;
            if (obj->flags & 8) {
                PROJ_WORK->flags = flags | 4;
            }
            proj_parts(part, buffer);
        }
    }
}

void proj_unused_2(void)
{
}

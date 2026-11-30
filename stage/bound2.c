// Fog stages' renderers: order.c's and bound.c's with the fog's cueing and clipping, bound.c's clut marking, and a copy
// of proj.c's projection, which also keeps each vertex's side code and can write a colour word from the depths.
#include "sdk.h"
#include "dg.h"
#include "chanl.h"
#include "gvd.h"
#include "display.h"
#include "error.h"
#include "gte.h"
#include "bound.h"
#include "opack.h"
#include "actor.h"

typedef struct {
    long sxy[126];
    long opz;
    unsigned short one_sided;
    unsigned short flags;               // 1 test the screen's sides, 2 colour word, 4 shared corners' colour
    unsigned long sz[126];              // top byte the side code
    char *base;
    SVECTOR *verts;
} bound2_work;                          // scratchpad layout, as proj.c's

#define BOUND2_WORK ((bound2_work *)getScratchAddr(0))

#define BOUND2_SXY(o) (*(long *)(o))
#define BOUND2_SZ(o) (((unsigned long *)(o))[128])
#define BOUND2_CODE(o) (((unsigned char *)(o))[0x203])

#define BOUND2_CLIP(q) \
    { \
        int code = 0; \
        int xy; \
        xy = ((short *)(q))[0]; \
        if (xy < -160) { \
            code = 1; \
        } else if (xy > 160) { \
            code = 2; \
        } \
        xy = ((short *)(q))[1]; \
        if (xy < -112) { \
            code |= 4; \
        } else if (xy > 112) { \
            code |= 8; \
        } \
        BOUND2_CODE(q) = code; \
    }

extern int GM_GameStatus;
// In each stage's data:
extern dg_texture bound2_no_texture;    // stands in for a part with no texture (clut 0x3FFF)
extern char bound2_file[];              // "bound2.c"

typedef struct {
    unsigned long *queued;              // chanl_render_ot
    unsigned long *ot;                  // the channel's table for this buffer, from its second entry
    long offset;                        // the primitive's ot_offset
    long start;                         // fog_start, fog_end, fog_length
    long end;
    long length;
    unsigned long *last;                // the packet whose first colour the GTE is cueing
    short *cues;                        // fog_cues
    unsigned long first[2];             // last at first, so the first store lands here
} bound2_order_work;                    // scratchpad layout

#define BOUND2_ORDER ((bound2_order_work *)getScratchAddr(0))

typedef void (*bound2_cue_func)(bound2_order_work *w, unsigned long *p, int cue);

typedef struct {
    long box[6];
    SVECTOR v[3];
    DVECTOR sxy[12];                    // [0-2] unused, as bound.c's
    long sz[12];
    DVECTOR clip1;                      // display_clip_x1, y1
    DVECTOR clip0;                      // display_clip_x0, y0
    long flags;                         // the object's
} bound2_box_work;                      // scratchpad layout, bound.c's and more

#define BOUND2_BOX ((bound2_box_work *)getScratchAddr(0))

extern short display_clip_x0[1];
extern short display_clip_x1[1];
extern int fog_start;                   // fogset.c's: depths (/ 256) from here on are cued
extern int fog_end;                     // and from here on not drawn
extern int fog_length;
extern short *fog_cues;                 // by depth past fog_start: 0 to 4096
// In each stage's data:
extern bound2_cue_func bound2_cues[32]; // by a primitive's kind + 1; entry 0 (none) while paused

void bound2_update_cluts(dg_chanl *chanl, int buffer);

// Each helper but the first stores the colour the GTE made last into the last packet's first colour and starts on this
// packet's first colour (the word at 4); the multi-colour ones cue the others at once.
void bound2_cue_none(bound2_order_work *w, unsigned long *p, int cue)
{
}

// Lines, sprites, tiles and flat polygons.
void bound2_cue_one(bound2_order_work *w, unsigned long *p, int cue)
{
    gte_strgb4(w->last);
    gte_lddp(cue);
    gte_ldrgb_m(p[1]);
    w->last = p;
    gte_nop();
    gte_dpcs_b();
}

// From here on the first colour is read through its own word taken as an address, not from the word at 4.
// LINE_G2: the colour at 12.
void bound2_cue_g2(bound2_order_work *w, unsigned long *p, int cue)
{
    unsigned long *c;

    gte_strgb4(w->last);
    gte_lddp(cue);
    gte_ldrgb_m(p[3]);
    w->last = p;
    gte_nop();
    gte_dpcs();
    c = (unsigned long *)p[1];
    gte_strgb_m(p[3]);
    gte_ldrgb(c);
    gte_dpcs();
}

// LINE_G3, POLY_G3: the colours at 12 and 20.
void bound2_cue_g3(bound2_order_work *w, unsigned long *p, int cue)
{
    unsigned long *c;

    gte_strgb4(w->last);
    gte_lddp(cue);
    gte_ldrgb01_m(p[3], p[5]);
    w->last = p;
    gte_nop();
    gte_dpct();
    c = (unsigned long *)p[1];
    gte_strgb01_m(p[3], p[5]);
    gte_ldrgb(c);
    gte_dpcs();
}

// LINE_G4, POLY_G4: the colours at 12, 20 and 28.
void bound2_cue_g4(bound2_order_work *w, unsigned long *p, int cue)
{
    unsigned long *c;

    gte_strgb4(w->last);
    gte_lddp(cue);
    gte_ldrgb012_m(p[3], p[5], p[7]);
    w->last = p;
    gte_nop();
    gte_dpct();
    c = (unsigned long *)p[1];
    gte_strgb012_m(p[3], p[5], p[7]);
    gte_ldrgb(c);
    gte_dpcs();
}

// POLY_GT3: the colours at 16 and 28.
void bound2_cue_gt3(bound2_order_work *w, unsigned long *p, int cue)
{
    unsigned long *c;

    gte_strgb4(w->last);
    gte_lddp(cue);
    gte_ldrgb01_m(p[4], p[7]);
    w->last = p;
    gte_nop();
    gte_dpct();
    c = (unsigned long *)p[1];
    gte_strgb01_m(p[4], p[7]);
    gte_ldrgb(c);
    gte_dpcs();
}

// POLY_GT4: the colours at 16, 28 and 40.
void bound2_cue_gt4(bound2_order_work *w, unsigned long *p, int cue)
{
    unsigned long *c;

    gte_strgb4(w->last);
    gte_lddp(cue);
    gte_ldrgb012_m(p[4], p[7], p[10]);
    w->last = p;
    gte_nop();
    gte_dpct();
    c = (unsigned long *)p[1];
    gte_strgb012_m(p[4], p[7], p[10]);
    gte_ldrgb(c);
    gte_dpcs();
}

// The packets other renderers left in chanl_render_ot linked into the table at the slots their tags name; the fog's
// values copied to the scratchpad.
void bound2_link_queued(unsigned long *ot)
{
    unsigned long **q;
    unsigned long *p, *slot;
    unsigned long tag;
    int i;

    q = (unsigned long **)BOUND2_ORDER->queued;
    BOUND2_ORDER->start = fog_start;
    BOUND2_ORDER->end = fog_end;
    BOUND2_ORDER->length = fog_length;
    for (i = 256; i > 0; i--) {
        p = *q++;
        while (p) {
            tag = *p;
            slot = &ot[tag >> 24];
            *p = *slot | 0x0C000000;
            *slot = (unsigned long)p;
            p = (unsigned long *)(tag & 0xFFFFFF);
        }
    }
}

// One primitive's packets by depth; from fog_start on each is cued, from fog_end on left out.
char *bound2_sort(char *pack, int n, int size, bound2_cue_func cue)
{
    bound2_order_work *w;
    unsigned long *ot, *slot;
    int offset, z, d;

    ot = BOUND2_ORDER->ot;
    offset = BOUND2_ORDER->offset;
    w = BOUND2_ORDER;
    while (--n >= 0) {
        z = *(unsigned short *)pack;
        if (z > 0) {
            z -= offset;
            if (z < 0) {
                z = 0;
            }
            z >>= 8;
            d = z - w->start;
            if (z < w->end) {
                if (d >= 0) {
                    cue(w, (unsigned long *)pack, w->cues[d]);
                }
                slot = &ot[z];
                *(unsigned long *)pack = (*(unsigned long *)pack & 0xFF000000) | *slot;
                *slot = (unsigned long)pack & 0xFFFFFF;
            }
        }
        pack += size;
    }
    return pack;
}

// order.c's renderer with the fog: the far colour black, each shown primitive's packets sorted and cued by kind.
void bound2_order_render(dg_chanl *chanl, int buffer)
{
    unsigned long *ot;
    dg_prim **pq;
    dg_prim *prim;
    int n, mask, groups, flags;

    BOUND2_ORDER->queued = (unsigned long *)chanl_render_ot;
    ot = BOUND2_ORDER->ot = chanl->ot[buffer] + 1;
    bound2_link_queued(ot);
    mask = (actor_pause_mask == 0) ? 0x1F : 0;
    gte_ldfcdir(0, 0, 0);
    BOUND2_ORDER->last = BOUND2_ORDER->first;
    BOUND2_ORDER->cues = fog_cues;
    groups = dg_shown_groups;
    pq = (dg_prim **)&chanl->queue[chanl->prims];
    n = chanl->size - chanl->prims;
    for (; n > 0; n--) {
        prim = *pq++;
        flags = prim->flags;
        if (flags & 0x100) {
            continue;
        }
        if (prim->groups && !(prim->groups & groups)) {
            continue;
        }
        flags = (flags + 1) & mask;
        BOUND2_ORDER->offset = prim->ot_offset;
        bound2_sort(prim->packs[buffer], prim->n, prim->size, bound2_cues[flags]);
    }
    gte_strgb4(BOUND2_ORDER->last);
}

// bound.c's box test against the display's clip rectangle; with the object's flag 2, 0 when the box lies wholly past
// fog_end and bit 4 added when it reaches past fog_start.
static inline int bound2_test(bound2_box_work *w)
{
    SVECTOR *v;
    DVECTOR *sxy, *p;
    long *sz, *zp, *q;
    int c, i, j, k, m, x, y, x0, x1, y0, y1, r, z, near, far, found;

    v = w->v;
    sxy = w->sxy;
    sz = w->sz;
    c = 9;
    do {
        for (i = 3; i > 0; i--) {
            v->vx = (c & 1) ? w->box[3] : w->box[0];
            v->vy = (c & 2) ? w->box[4] : w->box[1];
            v->vz = (c & 4) ? w->box[5] : w->box[2];
            v++;
            c--;
        }
        v = w->v;
        gte_stsxy3c(sxy);
        gte_stsz3c(sz);
        gte_ldv3c(w->v);
        sxy += 3;
        sz += 3;
        gte_rtpt_b();
    } while (c > 0);
    gte_stsxy3c(sxy);
    gte_stsz3c(sz);
    x0 = x1 = w->sxy[3].vx;
    y0 = y1 = w->sxy[3].vy;
    p = &w->sxy[3];
    for (j = 7; j > 0; j--) {
        p++;
        x = p->vx;
        if (x < x0) {
            x0 = x;
        } else if (x1 < x) {
            x1 = x;
        }
        y = p->vy;
        if (y < y0) {
            y0 = y;
        } else if (y1 < y) {
            y1 = y;
        }
    }
    if (x0 > w->clip1.vx || x1 < w->clip0.vx || y0 > w->clip1.vy || y1 < w->clip0.vy) {
        return 0;
    }
    if (x1 > w->clip1.vx || x0 < w->clip0.vx || y1 > w->clip1.vy || y0 < w->clip0.vy) {
        r = 1;
    } else {
        r = 2;
    }
    if (w->flags & 2) {
        found = 0;
        q = &w->sz[3];
        far = 0;
        near = 0xFFFF;
        for (m = 8; m > 0; m--, q++) {
            z = *q;
            if (z < near) {
                near = z;
            }
            if (far < z) {
                far = z;
            }
            if (z != 0) {
                found = r;
            }
        }
        if (found == 0) {
            return 0;
        }
        if (near / 256 >= fog_end) {
            return 0;
        }
        if (far / 256 < fog_start) {
            return found;
        }
        return found | 4;
    }
    zp = &w->sz[3];
    for (k = 8; k > 0; k--, zp++) {
        if (*zp != 0) {
            return r;
        }
    }
    return 0;
}

static inline int bound2_model(dg_model *m)
{
    BOUND2_BOX->box[0] = m->box[0];
    BOUND2_BOX->box[1] = m->box[1];
    BOUND2_BOX->box[2] = m->box[2];
    BOUND2_BOX->box[3] = m->box[3];
    BOUND2_BOX->box[4] = m->box[4];
    BOUND2_BOX->box[5] = m->box[5];
    return bound2_test(BOUND2_BOX);
}

// bound.c's, but a failed packet build only marks the part off; on screen, a part keeps its bits 0x18.
void bound2_test_parts(dg_obj *obj, int buffer, int flags, int bound)
{
    dg_part *part;
    MATRIX *mt;
    int i, r;

    part = obj->parts;
    for (i = obj->n_parts; i > 0; i--) {
        r = 0;
        if (bound) {
            r = 2;
            if (flags & 0x10) {
                mt = &part->screen;
                gte_SetRotMatrix(mt);
                gte_SetTransMatrix(mt);
                r = bound2_model(part->model);
            }
        }
        part->on_screen = (part->on_screen & 0x18) | r;
        if (r) {
            part->keep = 8;
            if (!part->packs[buffer]) {
                if (DG_MakeObjPacket(part, buffer, flags) < 0) {
                    part->on_screen = 0;
                }
            }
        } else {
            if (part->packs[buffer]) {
                if (--part->keep <= 0) {
                    opack_free(part, buffer);
                }
            }
            part->on_screen = 0;
        }
        part++;
    }
}

// bound.c's renderer, clipped to the display's rectangle; the object's flags kept in the scratchpad for the test.
void bound2_bound_render(dg_chanl *chanl, int buffer)
{
    dg_obj **q;
    dg_obj *obj;
    MATRIX *mt;
    int i, r, flags, groups;

    display_set_screen(&chanl->area, chanl->screen_dist);
    BOUND2_BOX->clip1 = *(DVECTOR *)display_clip_x1;
    BOUND2_BOX->clip0 = *(DVECTOR *)display_clip_x0;
    q = (dg_obj **)chanl->queue;
    i = chanl->objs;
    groups = dg_shown_groups;
    for (; i > 0; i--) {
        obj = *q++;
        flags = obj->flags;
        BOUND2_BOX->flags = flags;
        r = 0;
        if (!(flags & 0x80)) {
            if (obj->groups == 0 || (obj->groups & groups)) {
                r = 2;
                if (flags & 0x20) {
                    mt = &obj->parts[0].screen;
                    gte_SetRotMatrix(mt);
                    gte_SetTransMatrix(mt);
                    r = bound2_model(obj->model);
                }
            }
        }
        obj->on_screen = r;
        bound2_test_parts(obj, buffer, flags, r);
    }
    bound2_update_cluts(chanl, buffer);
}

void bound2_mark_cluts(dg_part *part, int buffer)
{
    POLY_GT4 *poly;
    int n;
    unsigned short clut;

    clut = 0x3FFF;
    poly = part->packs[buffer];
    if (poly == 0 || poly->clut == 0x3FFF) {
        return;
    }
    for (; part; part = part->next) {
        for (n = part->polys; n > 0; n--) {
            poly->clut = clut;
            poly++;
        }
    }
}

void bound2_restore_cluts(dg_part *part, int buffer)
{
    POLY_GT4 *poly;
    dg_texture *tex;
    dg_model *m;
    unsigned short *code;
    unsigned short c, last;
    int n;

    poly = part->packs[buffer];
    if (poly == 0 || poly->clut != 0x3FFF) {
        return;
    }
    tex = &bound2_no_texture;
    last = 0;
    for (; part; part = part->next) {
        m = part->model;
        if (!m) {
            assertion_failed(bound2_file, 406);
        }
        code = m->textures;
        if (!code) {
            assertion_failed(bound2_file, 408);
        }
        for (n = part->polys; n > 0; n--) {
            c = *code++;
            if (c != last) {
                last = c;
                tex = text_get(c);
            }
            poly->clut = tex->clut;
            poly++;
        }
    }
}

void bound2_update_cluts(dg_chanl *chanl, int buffer)
{
    dg_obj **q;
    dg_obj *obj;
    dg_part *part;
    int i, k;

    q = (dg_obj **)chanl->queue;
    if (GM_GameStatus & 8) {
        for (i = chanl->objs; i > 0; i--) {
            obj = *q++;
            if ((obj->flags & 0x200) && obj->on_screen) {
                part = obj->parts;
                for (k = obj->n_parts; k > 0; k--) {
                    if (part->on_screen) {
                        bound2_mark_cluts(part, buffer);
                    }
                    part++;
                }
            }
        }
    } else {
        for (i = chanl->objs; i > 0; i--) {
            obj = *q++;
            if ((obj->flags & 0x200) && obj->on_screen) {
                part = obj->parts;
                for (k = obj->n_parts; k > 0; k--) {
                    bound2_restore_cluts(part, buffer);
                    part++;
                }
            }
        }
    }
}

void bound2_project(SVECTOR *v, int n)
{
    long *sxy;
    unsigned long *sz;
    long w0, w1, w2, w3, w4;
    int i;

    sxy = BOUND2_WORK->sxy;
    sz = BOUND2_WORK->sz;
    w0 = ((long *)v)[0];
    w1 = ((long *)v)[1];
    w2 = ((long *)v)[2];
    w3 = ((long *)v)[3];
    w4 = ((long *)v)[4];
    i = n;
    while (i > 0) {
        gte_ldv3_reg5(w0, w1, w2, w3, w4, v);
        v += 3;
        i -= 3;
        gte_rtpt_b();
        w0 = ((long *)v)[0];
        w1 = ((long *)v)[1];
        w2 = ((long *)v)[2];
        w3 = ((long *)v)[3];
        w4 = ((long *)v)[4];
        gte_stsxy3c(sxy);
        gte_stsz3c(sz);
        sxy += 3;
        sz += 3;
    }
}

int bound2_write_shared(unsigned long w, char *pack)
{
    bound2_work *work;
    char *base;
    SVECTOR *verts;
    long v;
    int z, n, i, k;

    work = BOUND2_WORK;
    base = work->base;
    if (!base) {
        return 0;
    }
    verts = work->verts;
    z = 0;
    n = 0;
    pack += 8;
    for (k = 8, i = 4; i > 0; i--, k += 8) {
        v = w & 0x7F;
        if (!(w & 0x80)) {
            v = (long)&work->sxy[v];
            n++;
            z += ((long *)v)[128];
            v = *(long *)v;
        } else {
            v = (long)&verts[v];
            v = ((SVECTOR *)v)->pad;
            if (work->flags & 4) {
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
    } else if (n != 0) {
        return z / n;
    }
    return 0;
}

POLY_GT4 *bound2_write_packets(unsigned long *faces, POLY_GT4 *pack, int n)
{
    unsigned long o0, o1, o2, o3;
    long sxy0, sxy1, sxy3;
    int z, opz;

    while (--n >= 0) {
        o0 = *faces;
        z = 0;
        if (o0 & 0x80808080) {
            z = bound2_write_shared(o0, (char *)pack);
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
            sxy0 = BOUND2_SXY(o0);
            o0 = BOUND2_SZ(o0);
            sxy1 = BOUND2_SXY(o1);
            sxy3 = BOUND2_SXY(o3);
            if ((BOUND2_WORK->flags & 1) && (o0 >> 24)) {
                *(long *)&pack->x3 = BOUND2_SXY(o2);
                o1 = BOUND2_SZ(o1);
                o3 = BOUND2_SZ(o3);
                o2 = BOUND2_SZ(o2);
                if ((o0 & o1 & o3 & o2) >> 24) {
                    goto put;
                }
                gte_ldsxy3(sxy0, sxy1, sxy3);
                *(long *)&pack->x0 = sxy0;
                *(long *)&pack->x1 = sxy1;
                gte_nclip_b();
                z = ((o0 + o2) >> 1) & 0xFFFF;
                *(long *)&pack->x2 = sxy3;
                gte_getopz_n(opz);
            } else {
                gte_ldsxy3(sxy0, sxy1, sxy3);
                o1 = BOUND2_SZ(o1);
                o3 = BOUND2_SZ(o3);
                gte_nclip_b();
                *(long *)&pack->x3 = BOUND2_SXY(o2);
                o2 = BOUND2_SZ(o2);
                *(long *)&pack->x0 = sxy0;
                *(long *)&pack->x1 = sxy1;
                z = ((o0 + o2) >> 1) & 0xFFFF;
                gte_getopz(opz);
                *(long *)&pack->x2 = sxy3;
            }
            if (opz <= 0) {
                if (BOUND2_WORK->one_sided || opz == 0) {
                    z = 0;
                    goto put;
                }
                z |= 0x10000 | ((-opz << 8) & 0xFFFE0000);
            } else {
                z |= (opz << 8) & 0xFFFE0000;
            }
            if (BOUND2_WORK->flags & 2) {
                *(unsigned long *)&pack->r0 = ((o0 >> 8) & 0xFF) | (o1 & 0xFF00) | ((o3 << 8) & 0xFF0000) |
                                              ((o2 << 16) & 0xFF000000);
            }
        }
    put:
        *(long *)pack = z;
        pack++;
        faces++;
    }
    return pack;
}

void bound2_parts(dg_part *part, int buffer)
{
    POLY_GT4 *pack;
    dg_model *m;
    SVECTOR *verts;

    pack = part->packs[buffer];
    for (; part; part = part->next) {
        m = part->model;
        verts = m->vertices;
        if (BOUND2_WORK->flags & 1) {
            SVECTOR *v;
            long *sxy;
            unsigned long *sz;
            long w0, w1, w2, w3, w4;
            int n, k;

            k = m->n_vertices;
            gte_ldv3c(verts);
            v = verts + 3;
            n = k - 3;
            gte_rtpt_b();
            sxy = &BOUND2_WORK->sxy[3];
            sz = &BOUND2_WORK->sz[3];
            w0 = ((long *)v)[0];
            w1 = ((long *)v)[1];
            w2 = ((long *)v)[2];
            w3 = ((long *)v)[3];
            w4 = ((long *)v)[4];
            gte_stsxy3c(BOUND2_WORK->sxy);
            gte_stsz3c(BOUND2_WORK->sz);
            while (n > 0) {
                gte_ldv3_reg5(w0, w1, w2, w3, w4, v);
                v += 3;
                n -= 3;
                gte_rtpt_b();
                BOUND2_CLIP(sxy - 3);
                BOUND2_CLIP(sxy - 2);
                BOUND2_CLIP(sxy - 1);
                w0 = ((long *)v)[0];
                w1 = ((long *)v)[1];
                w2 = ((long *)v)[2];
                w3 = ((long *)v)[3];
                w4 = ((long *)v)[4];
                gte_stsxy3c(sxy);
                gte_stsz3c(sz);
                sxy += 3;
                sz += 3;
            }
            BOUND2_CLIP(sxy - 3);
            BOUND2_CLIP(sxy - 2);
            BOUND2_CLIP(sxy - 1);
        } else {
            bound2_project(verts, m->n_vertices);
        }
        BOUND2_WORK->one_sided = !(m->flags & 0x400);
        pack = bound2_write_packets((unsigned long *)m->faces, pack, part->polys);
    }
}

void bound2_render(dg_chanl *chanl, int buffer)
{
    dg_obj **q;
    dg_obj *obj;
    dg_part *part;
    int n, i, test;
    unsigned short flags;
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
            BOUND2_WORK->base = (char *)parent->packs[gv_buffer];
            BOUND2_WORK->verts = m->vertices;
            mt = &part->screen;
            gte_SetRotMatrix(mt);
            gte_SetTransMatrix(mt);
            flags = 0;
            if (test) {
                flags = part->on_screen & 1;
            }
            BOUND2_WORK->flags = flags;
            if (part->on_screen & 4) {
                BOUND2_WORK->flags = flags | 2;
            }
            if (obj->flags & 8) {
                BOUND2_WORK->flags |= 4;
            }
            bound2_parts(part, buffer);
        }
    }
}

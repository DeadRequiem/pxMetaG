// Lit renderer (fourth): objects with flag 8 get their parts' normals lit by the GTE (NCT) under the object's
// light/colour matrices, and the colours written into each polygon's packets by its normal indices.
#include "sdk.h"
#include "dg.h"
#include "chanl.h"
#include "light.h"
#include "gte.h"
#include "lit.h"

typedef struct {
    long w[3];
} lit_half;                             // half of three normals, copied as one

void lit_unused(void)
{
}

// Packets still shown (depth != 0) only. Each byte of a polygon's idx word is a normal index; x4 = byte offset
// into the scratchpad colours.
POLY_GT4 *lit_write(unsigned long *idx, POLY_GT4 *pack, int n)
{
    unsigned long o0, o1, o2, o3;
    long c0, c1;

    while (--n >= 0) {
        if (*(unsigned short *)pack != 0) {
            o0 = *idx;
            o1 = o0;
            o3 = o0;
            o2 = o0;
            o0 <<= 2;
            o1 >>= 6;
            o3 >>= 22;
            o2 >>= 14;
            o0 &= 0x3FC;
            o1 &= 0x3FC;
            o3 &= 0x3FC;
            o2 &= 0x3FC;
            o0 += (unsigned long)getScratchAddr(8);
            o1 += (unsigned long)getScratchAddr(8);
            o3 += (unsigned long)getScratchAddr(8);
            o2 += (unsigned long)getScratchAddr(8);
            c0 = *(long *)o0;
            c1 = *(long *)o1;
            *(long *)&pack->r0 = c0;
            *(long *)&pack->r1 = c1;
            c0 = *(long *)o3;
            c1 = *(long *)o2;
            *(long *)&pack->r2 = c0;
            *(long *)&pack->r3 = c1;
        }
        pack++;
        idx++;
    }
    return pack;
}

// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
// As lit_write, but a polygon whose idx word has a byte with 0x80 is done even if not shown, and a corner whose
// face byte has 0x80 takes the colour the word points to.
POLY_GT4 *lit_write_mixed(unsigned long *idx, POLY_GT4 *pack, int n, unsigned long *faces)
{
    unsigned long o0, o1, o2, o3, f;
    long c, c0, c1;

    while (--n >= 0) {
        o0 = *idx;
        if (*(unsigned short *)pack != 0 || (o0 & 0x80808080)) {
            f = *faces;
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
            o0 += (unsigned long)getScratchAddr(8);
            o1 += (unsigned long)getScratchAddr(8);
            o3 += (unsigned long)getScratchAddr(8);
            o2 += (unsigned long)getScratchAddr(8);
            if (f & 0x80808080) {
                if (f & 0x80) {
                    c = **(long **)&pack->r0;
                } else {
                    c = *(long *)o0;
                }
                f >>= 8;
                *(long *)&pack->r0 = c;
                if (f & 0x80) {
                    c = **(long **)&pack->r1;
                } else {
                    c = *(long *)o1;
                }
                f >>= 8;
                *(long *)&pack->r1 = c;
                if (f & 0x80) {
                    c = **(long **)&pack->r3;
                } else {
                    c = *(long *)o2;
                }
                f >>= 8;
                *(long *)&pack->r3 = c;
                if (f & 0x80) {
                    c = **(long **)&pack->r2;
                } else {
                    c = *(long *)o3;
                }
                *(long *)&pack->r2 = c;
            } else {
                c0 = *(long *)o0;
                c1 = *(long *)o1;
                *(long *)&pack->r0 = c0;
                *(long *)&pack->r1 = c1;
                c0 = *(long *)o3;
                c1 = *(long *)o2;
                *(long *)&pack->r2 = c0;
                *(long *)&pack->r3 = c1;
            }
        }
        pack++;
        idx++;
        faces++;
    }
    return pack;
}

// Normals go to the scratchpad three at a time, their colours packed in behind them.
void lit_part(dg_part *part, int buffer)
{
    POLY_GT4 *pack;
    dg_model *m;
    lit_half *nv;
    long *s;
    int n;

    pack = part->packs[buffer];
    for (; part; part = part->next) {
        m = part->model;
        gte_ldrgb((m->flags & 2) ? &light_ambient_code2 : &light_ambient_code);
        nv = (lit_half *)m->normals;
        n = m->n_normals;
        ((lit_half *)getScratchAddr(8))[0] = nv[0];
        ((lit_half *)getScratchAddr(8))[1] = nv[1];
        s = (long *)getScratchAddr(8);
        while (n > 0) {
            gte_ldv3c(s);
            n -= 3;
            nv += 2;
            gte_nct_b();
            s += 3;
            ((lit_half *)s)[0] = nv[0];
            ((lit_half *)s)[1] = nv[1];
            gte_strgb3(s - 3, s - 2, s - 1);
        }
        if (!(m->flags & 0x10000)) {
            pack = lit_write(m->normal_idx, pack, part->polys);
        } else {
            pack = lit_write_mixed(m->normal_idx, pack, part->polys, (unsigned long *)m->faces);
        }
    }
}

// Flag 0x100: the object's own ambient colour (its light matrix's translation).
void lit_render(dg_chanl *chanl, int buffer)
{
    dg_obj **q;
    dg_obj *obj;
    dg_part *part;
    MATRIX *lm;
    int n, i, flags;

    n = chanl->objs;
    q = (dg_obj **)chanl->queue;
    for (; n > 0; n--) {
        obj = *q++;
        if (!obj->on_screen) {
            continue;
        }
        flags = obj->flags;
        if (!(flags & 8)) {
            continue;
        }
        gte_SetRotMatrix(obj->light);
        lm = obj->light;
        gte_SetColorMatrix(lm + 1);
        if (flags & 0x100) {
            gte_SetBackColor(lm->t[0], lm->t[1], lm->t[2]);
        }
        part = obj->parts;
        for (i = obj->n_parts; i > 0; i--) {
            if (part->on_screen) {
                gte_ldclmv(&part->world);
                gte_rtir();
                gte_stclmv(getScratchAddr(0));
                gte_ldclmv((char *)&part->world + 2);
                gte_rtir();
                gte_stclmv((char *)getScratchAddr(0) + 2);
                gte_ldclmv((char *)&part->world + 4);
                gte_rtir();
                gte_stclmv((char *)getScratchAddr(0) + 4);
                gte_SetLightMatrix(getScratchAddr(0));
                lit_part(part, buffer);
            }
            part++;
        }
        if (obj->flags & 0x100) {
            gte_SetBackColor(light_ambient.r, light_ambient.g, light_ambient.b);
        }
    }
}

void lit_unused_2(void)
{
}

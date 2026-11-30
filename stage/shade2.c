// Fog stages' lighting renderer (lit.c's, channel 3): lit objects' light dimmed by the fog's cue at their depth;
// objects with flag 2 get their packets' colours cued corner by corner while in the fog, and put back once out.
#include "sdk.h"
#include "dg.h"
#include "chanl.h"
#include "light.h"
#include "opack.h"
#include "error.h"
#include "gte.h"

extern short *fog_by_depth;             // fogset.c's
// In each stage's data:
extern char shade2_file[];              // "shade2.c"

// The part's packets' four colours cued at their corners' depths (bytes of each packet's first colour word, as
// bound2.c's projection leaves them), one corner's cue started as the last is stored.
void shade2_cue_part(dg_part *part, int buffer)
{
    POLY_GT4 *pack;
    POLY_GT4 *last;
    short *cues;
    unsigned long *c;
    unsigned long d;
    unsigned long o;
    long v;
    int cue;
    int n;

    pack = part->packs[buffer];
    if (!pack) {
        return;
    }
    cues = fog_by_depth;
    last = (POLY_GT4 *)getScratchAddr(0);
    for (; part; part = part->next) {
        if (!part->model) {
            assertion_failed(shade2_file, 156);
        }
        c = part->colors;
        if (c) {
            for (n = part->polys; n > 0; n--) {
                d = *(unsigned long *)&pack->r0;
                cue = *(short *)((char *)cues + ((d << 1) & 0x1FE));
                gte_strgb_m(*(long *)&last->r3);
                gte_lddp(cue);
                gte_ldrgb(c);
                o = (d >> 7) & 0x1FE;
                gte_dpcs_b();
                cue = *(short *)((char *)cues + o);
                v = c[1];
                gte_strgb_m(*(long *)&pack->r0);
                gte_lddp(cue);
                gte_ldrgb_r(v);
                o = (d >> 15) & 0x1FE;
                gte_dpcs_b();
                cue = *(short *)((char *)cues + o);
                v = c[3];
                gte_strgb_m(*(long *)&pack->r1);
                gte_lddp(cue);
                gte_ldrgb_r(v);
                o = (d >> 23) & 0x1FE;
                gte_dpcs_b();
                cue = *(short *)((char *)cues + o);
                v = c[2];
                gte_strgb_m(*(long *)&pack->r2);
                gte_lddp(cue);
                gte_ldrgb_r(v);
                last = pack;
                pack++;
                gte_dpcs_b();
                c += 4;
            }
        }
    }
    gte_strgb_m(*(long *)&last->r3);
}

// The model's normals lit (NCT) three at a time, their colours into the scratchpad from word 8.
void shade2_light(dg_model *m)
{
    long *s;
    long *nv;
    long *code;
    long a, b, x, y, z, w;
    int n;

    code = &light_ambient_code;
    if (m->flags & 2) {
        code++;
    }
    gte_ldrgb(code);
    s = (long *)getScratchAddr(8);
    n = m->n_normals;
    nv = (long *)m->normals;
    if (n < 1 || n > 232) {
        assertion_failed(shade2_file, 252);
    }
    a = nv[0];
    b = nv[1];
    x = nv[2];
    y = nv[3];
    z = nv[4];
    w = nv[5];
    while (n > 0) {
        gte_ldv3_reg(a, b, x, y, z, w);
        nv += 6;
        n -= 3;
        gte_nct_b();
        a = nv[0];
        b = nv[1];
        x = nv[2];
        y = nv[3];
        z = nv[4];
        w = nv[5];
        gte_strgb3c(s);
        s += 3;
    }
}

// lit.c's: shown packets only, each corner's colour by its byte of the idx word from the scratchpad's colours.
POLY_GT4 *shade2_write(unsigned long *idx, POLY_GT4 *pack, int n)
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
            o0 &= 0x1FC;
            o1 &= 0x1FC;
            o3 &= 0x1FC;
            o2 &= 0x1FC;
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

// Not built: kept as assembly until it matches (open-items.md).
// lit.c's: as shade2_write, but a polygon whose idx word has a byte with 0x80 is done even if not shown, and a
// corner whose face byte has 0x80 takes the colour the word points to.
POLY_GT4 *shade2_write_mixed(unsigned long *idx, POLY_GT4 *pack, int n, unsigned long *faces)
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

void shade2_lit_part(dg_part *part, int buffer)
{
    POLY_GT4 *pack;
    dg_model *m;

    pack = part->packs[buffer];
    for (; part; part = part->next) {
        m = part->model;
        shade2_light(m);
        if (!(m->flags & 0x10000)) {
            pack = shade2_write(m->normal_idx, pack, part->polys);
        } else {
            pack = shade2_write_mixed(m->normal_idx, pack, part->polys, (unsigned long *)m->faces);
        }
    }
}

// Not built: kept as assembly until it matches (open-items.md).
// lit.c's renderer, a lit object's light scaled by 4096 less the cue at its depth; with flag 2, a part in the fog
// (on-screen bit 4) has its packets cued, and out of it each buffer's get their colours back once (bits 8, 16).
void shade2_render(dg_chanl *chanl, int buffer)
{
    dg_obj **q;
    dg_obj *obj;
    dg_part *part;
    MATRIX cm;
    VECTOR v;
    int n, i, k, flags, bit, on;

    gte_ldfcdir(0, 0, 0);
    n = chanl->objs;
    q = (dg_obj **)chanl->queue;
    for (; n > 0; n--) {
        obj = *q++;
        if (obj->on_screen) {
            flags = obj->flags;
            if (flags & 8) {
                k = obj->parts[0].screen.t[2] / 256;
                k = 4096 - fog_by_depth[k];
                gte_SetRotMatrix(obj->light);
                v.vx = v.vy = v.vz = k;
                cm = obj->light[1];
                ScaleMatrix(&cm, &v);
                gte_SetColorMatrix(&cm);
                if (obj->flags & 0x100) {
                    gte_SetBackColor(obj->light->t[0] * k / 4096, obj->light->t[1] * k / 4096,
                                     obj->light->t[2] * k / 4096);
                } else {
                    gte_SetBackColor(light_ambient.r * k / 4096, light_ambient.g * k / 4096,
                                     light_ambient.b * k / 4096);
                }
                part = obj->parts;
                for (i = obj->n_parts; i > 0; i--) {
                    if (part->on_screen) {
                        MulRotMatrix0(&part->world, (MATRIX *)getScratchAddr(0));
                        SetLightMatrix((MATRIX *)getScratchAddr(0));
                        shade2_lit_part(part, buffer);
                    }
                    part++;
                }
                gte_SetBackColor(light_ambient.r, light_ambient.g, light_ambient.b);
            } else if (flags & 2) {
                bit = (buffer + 1) << 3;
                part = obj->parts;
                for (i = obj->n_parts; i > 0; i--) {
                    on = part->on_screen;
                    if (on) {
                        if (!(on & 4)) {
                            if (!(on & bit)) {
                                opack_set_colors(part, buffer);
                                part->on_screen |= bit;
                            }
                        } else {
                            scratch_stack_to(0x1F8003FC);
                            shade2_cue_part(part, buffer);
                            scratch_stack_back();
                            part->on_screen &= ~bit;
                        }
                    }
                    part->on_screen &= ~4;
                    part++;
                }
            }
        }
        obj->on_screen &= 3;
    }
}

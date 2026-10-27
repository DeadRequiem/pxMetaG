// Point sprites (0x8007BC2C-0x8007BE1C; the file and its names are ours): a primitive of n squares (POLY_FT4),
// one on each of its points, as big as the point's pad over its depth. The Nikita's trail is one.

#include "sdk.h"
#include "dg.h"
#include "chanl.h"
#include "control.h"
#include "prim.h"
#include "ptsprite.h"

// Screen coordinates kept within -1024 to 1023.
static __inline__ int ptsprite_clamp(int v)
{
    if (v > 1023) {
        return 1023;
    }
    if (v < -1024) {
        return -1024;
    }
    return v;
}

// The prim's own drawing (flag 0x2000), after its points are projected into the scratchpad: each packet's
// first halfword its point's depth (0 for none), and its square, reaching the point's pad times channel 1's
// projection distance over the depth either side of the projected place.
char *ptsprite_draw(dg_prim *prim, char *pack, int n)
{
    SVECTOR *v;
    prim_point *s;
    POLY_FT4 *p;
    int d, w, x, y;

    v = prim->verts;
    d = chanl_channels[1].screen_dist;
    s = (prim_point *)getScratchAddr(0);
    while (--n >= 0) {
        p = (POLY_FT4 *)pack;
        if (s->sz) {
            w = v->pad * d / s->sz;
            *(short *)pack = s->sz;
            x = s->sxy.vx;
            y = s->sxy.vy;
            // -w + x: written x - w, the argument takes a copy the original has not.
            p->x2 = p->x0 = ptsprite_clamp(-w + x);
            p->x3 = p->x1 = ptsprite_clamp(x + w);
            p->y1 = p->y0 = ptsprite_clamp(-w + y);
            p->y3 = p->y2 = ptsprite_clamp(y + w);
        } else {
            *(short *)pack = 0;
        }
        s++;
        pack += sizeof(POLY_FT4);
        v++;
    }
    return pack;
}

// POLY_FT4s drawn by ptsprite_draw, in channel 1. The drawing and the count are set even when prim_make fails,
// through the null pointer (docs/open-items.md).
dg_prim *ptsprite_new(int n, SVECTOR *verts)
{
    dg_prim *prim;

    prim = prim_make(0x2012, n, 0, verts, 0);
    if (prim) {
        chanl_queue_prim(prim);
        prim->groups = GM_CurrentMap;
    }
    prim->draw = (void (*)(dg_prim *, char *, int))ptsprite_draw;
    prim->n_verts = n;
    return prim;
}

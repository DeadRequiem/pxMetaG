// Primitive renderer: packets of Sony's kinds (lines, sprites, tiles, polygons) that other files fill, drawn at
// points of the world. Each frame their points are projected in batches in the scratchpad and written into the
// packets.
#include "sdk.h"
#include "dg.h"
#include "chanl.h"
#include "gvd.h"
#include "mem.h"
#include "display.h"
#include "bound.h"
#include "gte.h"
#include "prim.h"

typedef struct {
    DVECTOR sxy;
    long sz;
} prim_point;

// prim_write_rects' GTE translation: the scratchpad word just past 126 projected points.
#define PRIM_TRANS ((VECTOR *)getScratchAddr(252))

typedef struct {
    unsigned char size;                 // bytes per packet
    unsigned char points;               // screen points per packet
    unsigned char xy;                   // offset of the first
    unsigned char step;                 // bytes from one to the next
} prim_kind;

// By prim flags bits 0-4.
prim_kind prim_kinds[24] = {
    {16, 2, 8, 4},                      // 0: LINE_F2
    {24, 3, 8, 4},                      // 1: LINE_F3
    {28, 4, 8, 4},                      // 2: LINE_F4
    {20, 2, 8, 8},                      // 3: LINE_G2
    {32, 3, 8, 8},                      // 4: LINE_G3
    {40, 4, 8, 8},                      // 5: LINE_G4
    {20, 1, 8, 0},                      // 6: SPRT
    {16, 1, 8, 0},                      // 7: SPRT_16
    {16, 1, 8, 0},                      // 8: SPRT_8
    {16, 1, 8, 0},                      // 9: TILE
    {12, 1, 8, 0},                      // 10: TILE_16
    {12, 1, 8, 0},                      // 11: TILE_8
    {12, 1, 8, 0},                      // 12: TILE_1
    {20, 3, 8, 4},                      // 13: POLY_F3
    {24, 4, 8, 4},                      // 14: POLY_F4
    {28, 3, 8, 8},                      // 15: POLY_G3
    {36, 4, 8, 8},                      // 16: POLY_G4
    {32, 3, 8, 8},                      // 17: POLY_FT3
    {40, 4, 8, 8},                      // 18: POLY_FT4
    {40, 3, 8, 12},                     // 19: POLY_GT3
    {52, 4, 8, 12},                     // 20: POLY_GT4
    {40, 2, 8, 8},                      // 21: POLY_FT4 from two points
    {52, 2, 8, 12},                     // 22: POLY_GT4 from two points
    {12, 1, 8, 0},                      // 23: set by prim_set_kind
};

MATRIX prim_identity = {{{4096, 0, 0}, {0, 4096, 0}, {0, 0, 4096}}, {0, 0, 0}};

void prim_unused(void)
{
}

// The other two corners of a thin quad along a-b: 2 px across if steep, else 1 px down.
void prim_line_corners(DVECTOR *a, DVECTOR *b, DVECTOR *c, DVECTOR *d)
{
    int x0, y0, x1, y1;
    int dx, dy;

    x0 = a->vx;
    x1 = b->vx;
    y0 = a->vy;
    y1 = b->vy;
    dx = x1 - x0;
    dy = y1 - y0;
    if (dx < 0) {
        dx = -dx;
    }
    if (dy < 0) {
        dy = -dy;
    }
    if (dx <= dy) {
        c->vx = x0 + 2;
        c->vy = y0;
        d->vx = x1 + 2;
        d->vy = y1;
    } else {
        c->vx = x0;
        c->vy = y0 + 1;
        d->vx = x1;
        d->vy = y1 + 1;
    }
}

void prim_widen_lines(dg_prim *prim, int kind)
{
    POLY_FT4 *ft;
    POLY_GT4 *gt;
    int n;

    if (kind == 21) {
        ft = (POLY_FT4 *)prim->packs[gv_buffer];
        for (n = prim->n; n > 0; n--) {
            prim_line_corners((DVECTOR *)&ft->x0, (DVECTOR *)&ft->x1, (DVECTOR *)&ft->x2, (DVECTOR *)&ft->x3);
            ft++;
        }
    } else {
        gt = (POLY_GT4 *)prim->packs[gv_buffer];
        for (n = prim->n; n > 0; n--) {
            prim_line_corners((DVECTOR *)&gt->x0, (DVECTOR *)&gt->x1, (DVECTOR *)&gt->x2, (DVECTOR *)&gt->x3);
            gt++;
        }
    }
}

SVECTOR *prim_project(SVECTOR *v, int n)
{
    prim_point *s;

    s = (prim_point *)getScratchAddr(0);
    while (--n >= 0) {
        gte_ldv3c(v);
        gte_rtpt();
        gte_stsxy3(&s[0].sxy, &s[1].sxy, &s[2].sxy);
        gte_stsz3(&s[0].sz, &s[1].sz, &s[2].sz);
        v += 3;
        s += 3;
    }
    return v;
}

// Each packet's first halfword gets its first point's depth (its ordering-table key).
char *prim_write_points(dg_prim *prim, char *pack, int n)
{
    prim_point *s;
    char *p;
    int size, points, xy, step;

    s = (prim_point *)getScratchAddr(0);
    size = prim->size;
    points = prim->points;
    xy = prim->xy;
    step = prim->step;
    while (--n >= 0) {
        *(short *)pack = *(unsigned short *)&s->sz;
        p = pack + xy;
        switch (points) {
        case 4:
            *(long *)p = *(long *)&s->sxy;
            s++;
            p += step;
        case 3:
            *(long *)p = *(long *)&s->sxy;
            s++;
            p += step;
        case 2:
            *(long *)p = *(long *)&s->sxy;
            s++;
            p += step;
        case 1:
            *(long *)p = *(long *)&s->sxy;
            s++;
        }
        pack += size;
    }
    return pack;
}

// 126 points a batch: what the scratchpad holds.
void prim_draw(dg_prim *prim)
{
    SVECTOR *v;
    char *pack;
    int points, threes, per, n;

    points = prim->points;
    if (points == 4) {
        threes = 40;
        per = 30;
    } else {
        threes = 42;
        per = 126 / points;
    }
    v = prim->verts;
    pack = prim->packs[gv_buffer];
    n = prim->n;
    while (n > per) {
        v = prim_project(v, threes);
        pack = prim_write_points(prim, pack, per);
        n -= per;
    }
    prim_project(v, (n * points + 2) / 3);
    prim_write_points(prim, pack, n);
}

// A packet facing away (by its first three points) gets depth 0 and keeps its old points. The GTE's last
// three screen points are written first, so only four-point kinds come out right.
char *prim_write_facing(dg_prim *prim, char *pack, int n)
{
    prim_point *s;
    char *p;
    int size, points, xy, step;

    s = (prim_point *)getScratchAddr(0);
    size = prim->size;
    points = prim->points;
    xy = prim->xy;
    step = prim->step;
    while (--n >= 0) {
        gte_ldsxy3(*(long *)&s[0].sxy, *(long *)&s[1].sxy, *(long *)&s[2].sxy);
        gte_nclip();
        gte_stopz(getScratchAddr(252));
        p = pack + xy;
        if (*(long *)getScratchAddr(252) <= 0) {
            *(short *)pack = 0;
            s += points;
        } else {
            *(short *)pack = *(unsigned short *)&s->sz;
            switch (points) {
            case 4:
                gte_stsxy0(p);
                p += step;
                s++;
            case 3:
                gte_stsxy1(p);
                p += step;
                s++;
            case 2:
                gte_stsxy2(p);
                p += step;
                s++;
            case 1:
                *(long *)p = *(long *)&s->sxy;
                s++;
            }
        }
        pack += size;
    }
    return pack;
}

void prim_draw_facing(dg_prim *prim)
{
    SVECTOR *v;
    char *pack;
    int points, threes, per, n;

    points = prim->points;
    if (points == 4) {
        threes = 40;
        per = 30;
    } else {
        threes = 42;
        per = 126 / points;
    }
    v = prim->verts;
    pack = prim->packs[gv_buffer];
    n = prim->n;
    while (n > per) {
        v = prim_project(v, threes);
        pack = prim_write_facing(prim, pack, per);
        n -= per;
    }
    prim_project(v, (n * points + 2) / 3);
    prim_write_facing(prim, pack, n);
}

// Screen point less the offset in prim->extra.
char *prim_write_sprites(dg_prim *prim, char *pack, int n)
{
    prim_point *s;
    DVECTOR *off;
    int size, x, y;

    s = (prim_point *)getScratchAddr(0);
    off = prim->extra;
    size = prim->size;
    x = off->vx;
    y = off->vy;
    while (--n >= 0) {
        *(short *)pack = *(unsigned short *)&s->sz;
        ((TILE *)pack)->x0 = s->sxy.vx - x;
        ((TILE *)pack)->y0 = s->sxy.vy - y;
        s++;
        pack += size;
    }
    return pack;
}

void prim_draw_sprites(dg_prim *prim)
{
    SVECTOR *v;
    char *pack;
    int n;

    v = prim->verts;
    pack = prim->packs[gv_buffer];
    n = prim->n;
    while (n > 126) {
        v = prim_project(v, 42);
        pack = prim_write_sprites(prim, pack, 126);
        n -= 126;
    }
    prim_project(v, (n + 2) / 3);
    prim_write_sprites(prim, pack, n);
}

// Each packet the rectangle in prim->extra standing at its point, facing the screen, sized by depth.
char *prim_write_rects(dg_prim *prim, char *pack, int n)
{
    SVECTOR v[2];
    RECT *r;
    prim_point *s;
    DVECTOR *corner;
    char *p;
    int size, xy, step;
    int x, y;

    r = prim->extra;
    x = -r->x;
    v[0].vx = x;
    y = -r->y;
    v[0].vy = y;
    v[0].vz = 0;
    v[1].vx = r->w + x;
    v[1].vy = r->h + y;
    v[1].vz = 0;
    gte_ldv01c(v);
    gte_SetRotMatrix(&prim_identity);
    size = prim->size;
    xy = prim->xy;
    step = prim->step;
    s = (prim_point *)getScratchAddr(0);
    corner = (DVECTOR *)getScratchAddr(246);
    PRIM_TRANS->vy = 0;
    PRIM_TRANS->vx = 0;
    gte_SetGeomOffset(s->sxy.vx, s->sxy.vy);
    PRIM_TRANS->vz = s->sz;
    gte_SetTransVector(PRIM_TRANS);
    gte_rtpt();
    s++;
    gte_stsxy01(&corner[0], &corner[1]);
    while (--n >= 0) {
        gte_SetGeomOffset(s->sxy.vx, s->sxy.vy);
        PRIM_TRANS->vz = s->sz;
        gte_SetTransVector(PRIM_TRANS);
        gte_rtpt();
        *(short *)pack = *(unsigned short *)&s[-1].sz;
        p = pack + xy;
        *(long *)p = *(long *)&corner[0];
        p += step;
        ((short *)p)[0] = corner[1].vx;
        ((short *)p)[1] = corner[0].vy;
        p += step;
        ((short *)p)[0] = corner[0].vx;
        ((short *)p)[1] = corner[1].vy;
        p += step;
        *(long *)p = *(long *)&corner[1];
        s++;
        pack += size;
        gte_stsxy01(&corner[0], &corner[1]);
    }
    gte_SetGeomOffset(0, 0);
    return pack;
}

// 123 points a batch: the next point is projected ahead.
void prim_draw_rects(dg_prim *prim)
{
    SVECTOR *v;
    char *pack;
    int n;

    v = prim->verts;
    pack = prim->packs[gv_buffer];
    n = prim->n;
    while (n > 123) {
        v = prim_project(v, 41);
        pack = prim_write_rects(prim, pack, 123);
        n -= 123;
    }
    prim_project(v, (n + 2) / 3);
    prim_write_rects(prim, pack, n);
}

// Projects only; the packets are left to prim->draw.
void prim_draw_own(dg_prim *prim)
{
    char *pack;
    int n;

    pack = prim->packs[gv_buffer];
    n = prim->n;
    prim_project(prim->verts, prim->n_verts);
    prim->draw(prim, pack, n);
}

// Each shown primitive under its own matrix x the channel's (y squashed as display_squash), or flag 0x200:
// no matrix.
void prim_render(dg_chanl *chanl, int buffer)
{
    dg_prim **q;
    dg_prim *prim;
    MATRIX *view;
    MATRIX m;
    int n, flags, groups;

    n = chanl->size - chanl->prims;
    if (n == 0) {
        return;
    }
    display_set_screen(&chanl->area, chanl->screen_dist);
    view = &chanl->view;
    q = (dg_prim **)&chanl->queue[chanl->prims];
    groups = dg_shown_groups;
    for (; n > 0; n--) {
        prim = *q++;
        flags = prim->flags;
        if (flags & 0x900) {
            continue;
        }
        if (prim->groups && !(prim->groups & groups)) {
            continue;
        }
        if (!(flags & 0x200)) {
            if (prim->follow) {
                prim->world = *prim->follow;
            }
            gte_SetRotMatrix(view);
            gte_ldclmv(&prim->world);
            gte_rtir();
            gte_stclmv(&m);
            gte_ldclmv((char *)&prim->world + 2);
            gte_rtir();
            gte_stclmv((char *)&m + 2);
            gte_ldclmv((char *)&prim->world + 4);
            gte_rtir();
            gte_stclmv((char *)&m + 4);
            gte_SetTransMatrix(view);
            gte_ldlv0(prim->world.t);
            gte_rt();
            gte_stlvl(m.t);
            m.m[1][0] = m.m[1][0] * 58 / 64;
            m.m[1][1] = m.m[1][1] * 58 / 64;
            m.m[1][2] = m.m[1][2] * 58 / 64;
            m.t[1] = m.t[1] * 58 / 64;
            gte_SetRotMatrix(&m);
            gte_SetTransMatrix(&m);
        } else {
            gte_SetRotMatrix(&prim_identity);
            gte_SetTransMatrix(&prim_identity);
        }
        if (!(flags & 0x2000)) {
            if (!(flags & 0x400)) {
                if (flags & 0x1000) {
                    prim_draw_facing(prim);
                } else {
                    prim_draw(prim);
                }
            } else {
                if (prim->points == 1) {
                    prim_draw_sprites(prim);
                } else {
                    prim_draw_rects(prim);
                }
            }
        } else {
            prim_draw_own(prim);
        }
        flags &= 0x1F;
        if (flags == 21 || flags == 22) {
            prim_widen_lines(prim, flags);
        }
    }
}

void prim_unused_2(void)
{
}

// n packets per buffer, from memory area 2. 0 when out of memory.
dg_prim *prim_make(int flags, int n, int chanl, SVECTOR *verts, void *extra)
{
    prim_kind *k;
    dg_prim *prim;
    int size;

    k = &prim_kinds[flags & 0x1F];
    size = k->size * n;
    prim = mem_alloc_area2(size * 2 + sizeof(dg_prim));
    if (!prim) {
        return 0;
    }
    mem_clear((char *)prim, sizeof(dg_prim));
    prim->world = prim_identity;
    prim->flags = flags;
    prim->n = n;
    prim->chanl = chanl;
    prim->verts = verts;
    prim->extra = extra;
    prim->size = k->size;
    prim->points = k->points;
    prim->xy = k->xy;
    prim->step = k->step;
    prim->packs[0] = (char *)(prim + 1);
    prim->packs[1] = (char *)(prim + 1) + size;
    return prim;
}

void prim_free(dg_prim *prim)
{
    if (prim) {
        mem_void_area2((char *)prim);
    }
}

// Kind 23 is defined by the caller, here.
void prim_set_kind(int size, int points, int xy, int step)
{
    prim_kinds[23].size = size;
    prim_kinds[23].points = points;
    prim_kinds[23].xy = xy;
    prim_kinds[23].step = step;
}

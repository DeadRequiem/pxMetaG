// Visibility renderer: projects each object's bounding box (then each part's) to mark it off, partly or wholly
// on screen; builds a part's packets when it comes on screen, frees them after 8 frames off.
#include "sdk.h"
#include "dg.h"
#include "chanl.h"
#include "bound.h"
#include "display.h"
#include "error.h"
#include "gte.h"
#include "opack.h"

extern int GM_GameStatus;

void bound_test_parts(dg_obj *obj, int buffer, int flags, int bound);
void bound_update_cluts(dg_chanl *chanl, int buffer);

// Scratchpad layout of the box test.
typedef struct {
    long box[6];
    SVECTOR v[3];
    DVECTOR sxy[12];                    // [0-2] unused: each store is of the previous triple (pipelined rtpt)
    long sz[12];
} bound_work;

#define BOUND_WORK ((bound_work *)0x1F800000)

// GTE matrix must be set. 0 off screen (or every depth 0), 1 partly on, 2 wholly on; screen 320x224 about its centre.
// Takes the scratchpad as an argument, not BOUND_WORK: inlined with a constant, the reads keep constant addresses;
// a register base would be hoisted out of the corner loop.
static inline int bound_test(bound_work *w)
{
    SVECTOR *v;
    DVECTOR *sxy, *p;
    long *sz, *zp;
    int c, i, j, k, x, y, x0, x1, y0, y1, r;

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
    if (x0 > 160 || x1 < -160 || y0 > 112 || y1 < -112) {
        return 0;
    }
    if (x1 > 160 || x0 < -160 || y1 > 112 || y0 < -112) {
        r = 1;
    } else {
        r = 2;
    }
    zp = &w->sz[3];
    for (k = 8; k > 0; k--, zp++) {
        if (*zp != 0) {
            return r;
        }
    }
    return 0;
}

static inline int bound_model(dg_model *m)
{
    BOUND_WORK->box[0] = m->box[0];
    BOUND_WORK->box[1] = m->box[1];
    BOUND_WORK->box[2] = m->box[2];
    BOUND_WORK->box[3] = m->box[3];
    BOUND_WORK->box[4] = m->box[4];
    BOUND_WORK->box[5] = m->box[5];
    return bound_test(BOUND_WORK);
}

// What texture code 0 resolves to in bound_restore_cluts (it never calls text_get for it).
dg_texture bound_no_texture = {0};

void bound_unused(void)
{
}

void bound_test_parts(dg_obj *obj, int buffer, int flags, int bound)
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
                r = bound_model(part->model);
            }
        }
        part->on_screen = r;
        if (r) {
            part->keep = 8;
            if (!part->packs[buffer]) {
                if (DG_MakeObjPacket(part, buffer, flags) < 0) {
                    part->on_screen = 0;
                    if (flags & 0x20) {
                        obj->on_screen = 0;
                        return;
                    }
                }
            }
        } else if (part->packs[buffer]) {
            if (--part->keep <= 0) {
                opack_free(part, buffer);
            }
        }
        part++;
    }
}

// Object flags read: 0x80 hidden, 0x20 test the box (else counts as wholly on), 0x10 test each part.
// Groups: an object with groups set is skipped unless one of them is in dg_shown_groups.
void bound_render(dg_chanl *chanl, int buffer)
{
    dg_obj **q;
    dg_obj *obj;
    MATRIX *mt;
    int i, r, flags, groups;

    display_set_screen(&chanl->area, chanl->screen_dist);
    q = (dg_obj **)chanl->queue;
    i = chanl->objs;
    groups = dg_shown_groups;
    for (; i > 0; i--) {
        obj = *q++;
        flags = obj->flags;
        r = 0;
        if (!(flags & 0x80)) {
            if (obj->groups == 0 || (obj->groups & groups)) {
                r = 2;
                if (flags & 0x20) {
                    mt = &obj->parts[0].screen;
                    gte_SetRotMatrix(mt);
                    gte_SetTransMatrix(mt);
                    r = bound_model(obj->model);
                }
            }
        }
        obj->on_screen = r;
        bound_test_parts(obj, buffer, flags, r);
    }
    bound_update_cluts(chanl, buffer);
}

void bound_unused_2(void)
{
}

void bound_mark_cluts(dg_part *part, int buffer)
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

void bound_restore_cluts(dg_part *part, int buffer)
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
    tex = &bound_no_texture;
    last = 0;
    for (; part; part = part->next) {
        m = part->model;
        if (!m) {
            assertion_failed("bound.c", 389);
        }
        code = m->textures;
        if (!code) {
            assertion_failed("bound.c", 391);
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

// While GM_GameStatus bit 3: on-screen objects with flag 0x200 drawn with clut 0x3FFF; otherwise put back.
void bound_update_cluts(dg_chanl *chanl, int buffer)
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
                        bound_mark_cluts(part, buffer);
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
                    bound_restore_cluts(part, buffer);
                    part++;
                }
            }
        }
    }
}

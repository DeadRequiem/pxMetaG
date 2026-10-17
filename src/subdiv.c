// Subdivision renderer: polygons big and near enough on screen are cut into quarters, recursively, so their
// textures don't warp. New packets come from the free units of the buffer's memory area.
#include "sdk.h"
#include "dg.h"
#include "chanl.h"
#include "subdiv.h"
#include "mem.h"
#include "display.h"
#include "gte.h"

typedef struct {
    short vx, vy, vz;
    unsigned char u, v;
    unsigned char r, g, b;
    unsigned char clip;                 // 1 left, 2 right, 4 above, 8 below the screen, 0x10 no depth
    short sx, sy;
    unsigned long sz;
} subdiv_vertex;

typedef struct {
    unsigned long *ot;                  // chanl_render_ot
    short unknown_04;
    unsigned short ot_offset;
    long nclip;
    long nudge;
    long nudge_size;
    long min_size;
    long max_z;
    POLY_GT4 *pkt;
    mem_area *area;
    mem_unit *unit;
    long count;                         // packets the free memory still holds
    char *next;
    long left;                          // bytes left in the current unit
    subdiv_vertex *top;                 // grid being cut: top of a stack of grids
    subdiv_vertex grid[4][9];
} subdiv_work;                          // scratchpad layout (0x1F800000)

#define SUBDIV_WORK ((subdiv_work *)0x1F800000)

static inline unsigned long *subdiv_sort(subdiv_work *w, unsigned long *p, int n, int z)
{
    unsigned long *ot, *slot;
    unsigned int d;

    ot = w->ot;
    while (--n >= 0) {
        d = *(unsigned short *)p;
        if (d) {
            d = (unsigned short)(d - z);
            slot = &ot[d & 0xFF];
            *p = ((d & 0xFF00) << 16) | *slot;
            *slot = (unsigned long)p;
        }
        p += 13;
    }
    return p;
}
typedef struct {
    long w[2];
} subdiv_pair;

void subdiv_clip_vertex(subdiv_vertex *p);
void subdiv_split(void);

// Grid is 3x3 (index y * 3 + x): the packet's corners go to 0, 2, 6, 8 (face order 0, 1, 3, 2).
static inline void subdiv_start(subdiv_work *w, POLY_GT4 *p, SVECTOR *vert, unsigned char *face)
{
    long a, b;

    w->top = w->grid[0];
    *(subdiv_pair *)&w->grid[0][0] = *(subdiv_pair *)&vert[face[0]];
    *(subdiv_pair *)&w->grid[0][2] = *(subdiv_pair *)&vert[face[1]];
    *(subdiv_pair *)&w->grid[0][6] = *(subdiv_pair *)&vert[face[3]];
    *(subdiv_pair *)&w->grid[0][8] = *(subdiv_pair *)&vert[face[2]];
    a = *(long *)&p->x0;
    b = *(long *)&p->x1;
    *(long *)&w->grid[0][0].sx = a;
    *(long *)&w->grid[0][2].sx = b;
    a = *(long *)&p->x2;
    b = *(long *)&p->x3;
    *(long *)&w->grid[0][6].sx = a;
    *(long *)&w->grid[0][8].sx = b;
    a = *(unsigned short *)&p->u0;
    b = *(unsigned short *)&p->u1;
    *(unsigned short *)&w->grid[0][0].u = a;
    *(unsigned short *)&w->grid[0][2].u = b;
    a = *(unsigned short *)&p->u2;
    b = *(unsigned short *)&p->u3;
    *(unsigned short *)&w->grid[0][6].u = a;
    *(unsigned short *)&w->grid[0][8].u = b;
    a = *(long *)&p->r0;
    b = *(long *)&p->r1;
    *(long *)&w->grid[0][0].r = a;
    *(long *)&w->grid[0][2].r = b;
    a = *(long *)&p->r2;
    b = *(long *)&p->r3;
    *(long *)&w->grid[0][6].r = a;
    *(long *)&w->grid[0][8].r = b;
    gte_ldv3(&w->grid[0][2], &w->grid[0][6], &w->grid[0][8]);
    gte_rtpt();
    gte_stsz3(&w->grid[0][2].sz, &w->grid[0][6].sz, &w->grid[0][8].sz);
    gte_ldv0(&w->grid[0][0]);
    gte_rtps();
    gte_stsz(&w->grid[0][0].sz);
    subdiv_clip_vertex(&w->grid[0][0]);
    subdiv_clip_vertex(&w->grid[0][2]);
    subdiv_clip_vertex(&w->grid[0][6]);
    subdiv_clip_vertex(&w->grid[0][8]);
    subdiv_split();
}

static inline void subdiv_add(subdiv_work *w, unsigned long *p, int z)
{
    unsigned long *slot;

    slot = &w->ot[z & 0xFF];
    *p = ((z & 0xFF00) << 16) | *slot;
    *slot = (unsigned long)p & 0xFFFFFF;
}
char *subdiv_next_free(mem_area *a, mem_unit **cur, long *left);
int subdiv_quad(subdiv_vertex *q);

mem_area *subdiv_count_free(int area, long *count, int size)
{
    mem_area *a;
    mem_unit *u;
    int n, total;

    total = 0;
    a = &mem_areas[area];
    u = a->unit;
    for (n = a->units; n > 0; n--, u++) {
        if (u->state == 0) {
            total += (u[1].addr - u->addr) / size;
        }
    }
    *count = total;
    return a;
}

char *subdiv_init_memory(int area)
{
    mem_area *a;
    char *p;

    a = subdiv_count_free(area, &SUBDIV_WORK->count, 52);
    SUBDIV_WORK->area = a;
    SUBDIV_WORK->unit = 0;
    p = subdiv_next_free(a, &SUBDIV_WORK->unit, &SUBDIV_WORK->left);
    SUBDIV_WORK->next = p;
    return p;
}

void subdiv_unused(void)
{
}

char *subdiv_next_free(mem_area *a, mem_unit **cur, long *left)
{
    mem_unit *u;
    int n;

    u = *cur;
    if (!u) {
        u = a->unit;
    } else {
        u++;
    }
    for (n = a->units - (u - a->unit); n > 0; n--) {
        if (u->state == 0) {
            *cur = u;
            *left = u[1].addr - u->addr;
            return u->addr;
        }
        u++;
    }
    *left = 0;
    return 0;
}

// 0 when the free memory is used up.
char *subdiv_alloc(void)
{
    char *p;

    for (;;) {
        if ((SUBDIV_WORK->left -= 52) < 0) {
            p = subdiv_next_free(SUBDIV_WORK->area, &SUBDIV_WORK->unit, &SUBDIV_WORK->left);
            SUBDIV_WORK->next = p;
            if (p) {
                continue;
            }
            SUBDIV_WORK->count = 0;
            return 0;
        }
        SUBDIV_WORK->count--;
        p = SUBDIV_WORK->next;
        SUBDIV_WORK->next = p + 52;
        return p;
    }
}

int subdiv_clip_quad(subdiv_vertex *q)
{
    int f;

    f = q[0].clip;
    if (f == 0) {
        return 0;
    }
    return f & q[1].clip & q[3].clip & q[4].clip;
}

void subdiv_clip_vertex(subdiv_vertex *p)
{
    int f;

    f = 0;
    if (p->sx < -160) {
        f = 1;
    } else if (p->sx > 160) {
        f = 2;
    }
    if (p->sy < -112) {
        f |= 4;
    } else if (p->sy > 112) {
        f |= 8;
    }
    if (p->sz == 0) {
        f |= 0x10;
    }
    p->clip = f;
}

void subdiv_midpoint(subdiv_vertex *a, subdiv_vertex *b, subdiv_vertex *m)
{
    m->vx = (a->vx + b->vx) / 2;
    m->vy = (a->vy + b->vy) / 2;
    m->vz = (a->vz + b->vz) / 2;
    m->u = (a->u + b->u) >> 1;
    m->v = (a->v + b->v) >> 1;
    m->r = (a->r + b->r) >> 1;
    m->g = (a->g + b->g) >> 1;
    m->b = (a->b + b->b) >> 1;
}

// Pushes a midpoint's screen point across its edge by the nudge.
void subdiv_nudge(subdiv_vertex *a, subdiv_vertex *b, subdiv_vertex *m)
{
    int dx, dy, d;

    dy = b->sy - a->sy;
    d = SUBDIV_WORK->nudge;
    dx = a->sx - b->sx;
    if (dy >= 0) {
        if (dx >= 0) {
            if (dx / 2 < dy) {
                m->sx += d;
            }
            if (dy / 2 < dx) {
                m->sy += d;
            }
        } else {
            dx = -dx;
            if (dx / 2 < dy) {
                m->sx += d;
            }
            if (dy / 2 < dx) {
                m->sy -= d;
            }
        }
    } else {
        dy = -dy;
        if (dx >= 0) {
            if (dx / 2 < dy) {
                m->sx -= d;
            }
            if (dy / 2 < dx) {
                m->sy += d;
            }
        } else {
            dx = -dx;
            if (dx / 2 < dy) {
                m->sx -= d;
            }
            if (dy / 2 < dx) {
                m->sy -= d;
            }
        }
    }
}

// Corners q[0], q[1], q[3], q[4]. Dropped if wholly off one side; 1 if still big enough to cut again (pushed),
// else drawn.
int subdiv_quad(subdiv_vertex *q)
{
    POLY_GT4 *p, *t;
    subdiv_vertex *g;
    int z, n;
    long a, b;

    if (subdiv_clip_quad(q)) {
        return 0;
    }
    if (!(SUBDIV_WORK->top > (subdiv_vertex *)0x1F800253) && SUBDIV_WORK->count >= 4) {
        gte_ldsxy3(*(long *)&q[0].sx, *(long *)&q[1].sx, *(long *)&q[3].sx);
        gte_nclip();
        gte_stopz(&SUBDIV_WORK->nclip);
        n = SUBDIV_WORK->nclip;
        if (n < 0) {
            n = -n;
        }
        if (SUBDIV_WORK->min_size < n) {
            g = SUBDIV_WORK->top;
            g[0] = q[0];
            g[2] = q[1];
            g[6] = q[3];
            g[8] = q[4];
            return 1;
        }
    }
    p = (POLY_GT4 *)subdiv_alloc();
    if (!p) {
        return 0;
    }
    z = (unsigned short)(((q[0].sz + q[4].sz) >> 1) - SUBDIV_WORK->ot_offset);
    if (z < 0) {
        z = 0;
    }
    a = *(long *)&q[0].sx;
    b = *(long *)&q[1].sx;
    *(long *)&p->x0 = a;
    *(long *)&p->x1 = b;
    a = *(long *)&q[3].sx;
    b = *(long *)&q[4].sx;
    *(long *)&p->x2 = a;
    *(long *)&p->x3 = b;
    a = *(unsigned short *)&q[0].u;
    b = *(unsigned short *)&q[1].u;
    *(unsigned short *)&p->u0 = a;
    *(unsigned short *)&p->u1 = b;
    a = *(unsigned short *)&q[3].u;
    b = *(unsigned short *)&q[4].u;
    *(unsigned short *)&p->u2 = a;
    *(unsigned short *)&p->u3 = b;
    a = *(long *)&q[0].r;
    b = *(long *)&q[1].r;
    *(long *)&p->r0 = a;
    *(long *)&p->r1 = b;
    a = *(long *)&q[3].r;
    b = *(long *)&q[4].r;
    *(long *)&p->r2 = a;
    *(long *)&p->r3 = b;
    t = SUBDIV_WORK->pkt;
    p->code = t->code;
    p->clut = t->clut;
    p->tpage = t->tpage;
    subdiv_add(SUBDIV_WORK, (unsigned long *)p, z);
    return 0;
}

void subdiv_split(void)
{
    subdiv_vertex *g;

    g = SUBDIV_WORK->top;
    subdiv_midpoint(&g[0], &g[2], &g[1]);
    subdiv_midpoint(&g[6], &g[8], &g[7]);
    gte_ldv3(&g[1], &g[1], &g[7]);
    gte_rtpt();
    subdiv_midpoint(&g[0], &g[6], &g[3]);
    subdiv_midpoint(&g[1], &g[7], &g[4]);
    subdiv_midpoint(&g[2], &g[8], &g[5]);
    gte_stsxy3(&g[1].sx, &g[1].sx, &g[7].sx);
    gte_stsz3(&g[1].sz, &g[1].sz, &g[7].sz);
    gte_ldv3(&g[3], &g[4], &g[5]);
    gte_rtpt();
    subdiv_clip_vertex(&g[1]);
    subdiv_clip_vertex(&g[7]);
    subdiv_nudge(&g[0], &g[2], &g[1]);
    subdiv_nudge(&g[8], &g[6], &g[7]);
    gte_stsxy3(&g[3].sx, &g[4].sx, &g[5].sx);
    gte_stsz3(&g[3].sz, &g[4].sz, &g[5].sz);
    subdiv_clip_vertex(&g[3]);
    subdiv_clip_vertex(&g[4]);
    subdiv_clip_vertex(&g[5]);
    subdiv_nudge(&g[2], &g[8], &g[5]);
    subdiv_nudge(&g[6], &g[0], &g[3]);
    SUBDIV_WORK->top += 9;
    if (subdiv_quad(SUBDIV_WORK->top - 9)) {
        subdiv_split();
    }
    if (subdiv_quad(SUBDIV_WORK->top - 8)) {
        subdiv_split();
    }
    if (subdiv_quad(SUBDIV_WORK->top - 6)) {
        subdiv_split();
    }
    if (subdiv_quad(SUBDIV_WORK->top - 5)) {
        subdiv_split();
    }
    SUBDIV_WORK->top -= 9;
}

void subdiv_part(dg_part *part, int buffer)
{
    unsigned long *pkt, *p;
    unsigned char *face;
    SVECTOR *vert;
    unsigned long tag;
    int n, z;

    pkt = (unsigned long *)part->packs[buffer];
    SUBDIV_WORK->ot_offset = part->ot_offset;
    for (; part; part = part->next) {
        n = part->polys;
        face = part->model->faces;
        vert = part->model->vertices;
        p = pkt;
        while (--n >= 0) {
            tag = *p;
            z = tag & 0xFFFF;
            if (SUBDIV_WORK->min_size < (tag >> 8) && z < SUBDIV_WORK->max_z && SUBDIV_WORK->count >= 4) {
                *(unsigned short *)p = 0;
                SUBDIV_WORK->pkt = (POLY_GT4 *)p;
                if ((tag >> 8) & 0x100) {
                    SUBDIV_WORK->nudge = -SUBDIV_WORK->nudge_size;
                } else {
                    SUBDIV_WORK->nudge = SUBDIV_WORK->nudge_size;
                }
                subdiv_start(SUBDIV_WORK, (POLY_GT4 *)p, vert, face);
            } else if (z) {
                z = (unsigned short)(z - SUBDIV_WORK->ot_offset);
                subdiv_add(SUBDIV_WORK, p, z);
            }
            p += 13;
            face += 4;
        }
        pkt = p;
    }
}

void subdiv_sort_part(dg_part *part, int buffer)
{
    unsigned long *pkt;
    int z;

    pkt = (unsigned long *)part->packs[buffer];
    z = part->ot_offset;
    for (; part; part = part->next) {
        pkt = subdiv_sort(SUBDIV_WORK, (unsigned long *)((unsigned long)pkt & 0xFFFFFF), part->polys, z);
    }
}

// Objects with flag 0x20 are only sorted into the table, never cut.
void subdiv_render(dg_chanl *chanl, int buffer)
{
    dg_obj **q;
    dg_obj *obj;
    dg_part *part;
    MATRIX *mt;
    int i, k;

    if (!subdiv_init_memory(buffer)) {
        return;
    }
    display_set_screen(&chanl->area, chanl->screen_dist);
    SUBDIV_WORK->ot = (unsigned long *)chanl_render_ot;
    SUBDIV_WORK->min_size = 2048;
    if (chanl->screen_dist > 1000) {
        SUBDIV_WORK->max_z = 60000;
    } else {
        SUBDIV_WORK->max_z = 8192;
    }
    q = (dg_obj **)chanl->queue;
    for (i = chanl->objs; i > 0; i--) {
        obj = *q++;
        if (!obj->on_screen) {
            continue;
        }
        part = obj->parts;
        if (!(obj->flags & 0x20)) {
            for (k = obj->n_parts; k > 0; k--) {
                if (part->on_screen) {
                    mt = &part->screen;
                    gte_SetRotMatrix(mt);
                    gte_SetTransMatrix(mt);
                    if (part->model->flags & 2) {
                        SUBDIV_WORK->nudge_size = 0;
                    } else {
                        SUBDIV_WORK->nudge_size = 1;
                    }
                    scratch_stack_to(0x1F8003FC);
                    subdiv_part(part, buffer);
                    scratch_stack_back();
                }
                part++;
            }
        } else {
            for (k = obj->n_parts; k > 0; k--) {
                if (part->on_screen) {
                    subdiv_sort_part(part, buffer);
                }
                part++;
            }
        }
    }
}

void subdiv_unused_2(void)
{
}

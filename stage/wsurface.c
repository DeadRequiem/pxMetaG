// A rippling surface (water, by the name): a grid of textured quads, black at the edges, whose texture points each
// drift with one of 16 springs while it is on ("jikkou" and "teishi", Japanese for run and stop).
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "prim.h"
#include "chanl.h"
#include "gcl.h"
#include "mem.h"
#include "util.h"
#include "stageutil.h"

typedef struct {
    short u, v;
} wsurface_uv;

typedef struct {
    short x, y;
} wsurface_pair;

typedef struct {
    actor head;
    int map;
    int name;
    dg_prim *prim;
    dg_texture *tex;
    SVECTOR *verts;                     // the one block: the quads' points, then base, then uvs
    wsurface_uv *base;                  // each grid point's texture point
    wsurface_uv *uvs;                   // the same, moved this frame
    wsurface_pair pos[16];              // the springs (1/32 of a texel)
    wsurface_pair vel[16];
    wsurface_pair acc[16];              // drawn back by one each frame
    short cols;
    short rows;
    short n;                            // quads
    short points;                       // grid points, (cols + 1) by (rows + 1)
    short on;
} wsurface_work;

extern int GM_CurrentMap;
extern int gv_buffer;
// In each stage's data:
extern unsigned char wsurface_jikkou[]; // "jikkou" (run) in kanji (EUC-JP)
extern unsigned char wsurface_teishi[]; // "teishi" (stop) in kanji (EUC-JP)
extern unsigned char wsurface_lsight[]; // "lsight"
extern char wsurface_file[];            // "wsurface.c"


#define WSURFACE_RGB(p, c) (*(unsigned long *)(p) = (*(unsigned long *)(p) & 0xFF000000) | (c))

// Each quad its share of the texture, grey (128), shaded and see-through.
void wsurface_init_packs(POLY_GT4 *pack, dg_texture *tex, wsurface_work *work)
{
    int i;
    int j;
    int u;
    int v;
    int w;
    int h;

    for (j = 0; j < work->rows; j++) {
        for (i = 0; i < work->cols; i++) {
            setlen(pack, 12);
            setcode(pack, 0x3E);
            w = tex->w + 1;
            u = tex->u;
            pack->u0 = pack->u2 = u + w * i / work->cols;
            pack->u1 = pack->u3 = u + w * (i + 1) / work->cols - 1;
            h = tex->h + 1;
            v = tex->v;
            pack->v0 = pack->v1 = v + h * j / work->rows;
            pack->v2 = pack->v3 = v + h * (j + 1) / work->rows - 1;
            pack->tpage = tex->tpage;
            pack->clut = tex->clut;
            WSURFACE_RGB(&pack->r0, 0x808080);
            WSURFACE_RGB(&pack->r1, 0x808080);
            WSURFACE_RGB(&pack->r2, 0x808080);
            WSURFACE_RGB(&pack->r3, 0x808080);
            pack++;
        }
    }
}

// The grid's outer corners set to a grey of shade.
// Not built: kept as assembly until it matches (open-items.md).
void wsurface_edge_shade(POLY_GT4 *pack, int shade, wsurface_work *work)
{
    POLY_GT4 *p;
    int c;
    int i;
    int n;

    c = shade | shade << 8 | shade << 16;
    p = pack;
    n = work->cols;
    for (i = 0; i < n; i++) {
        WSURFACE_RGB(&p->r0, c);
        WSURFACE_RGB(&p->r1, c);
        p++;
    }
    n = work->cols;
    p = pack + n * (work->rows - 1);
    for (i = 0; i < n; i++) {
        WSURFACE_RGB(&p->r2, c);
        WSURFACE_RGB(&p->r3, c);
        p++;
    }
    p = pack;
    n = work->rows;
    for (i = 0; i < n; i++) {
        WSURFACE_RGB(&p->r0, c);
        WSURFACE_RGB(&p->r2, c);
        p += work->cols;
    }
    p = pack + (work->cols - 1);
    n = work->rows;
    for (i = 0; i < n; i++) {
        WSURFACE_RGB(&p->r1, c);
        WSURFACE_RGB(&p->r3, c);
        p += work->cols;
    }
}

void wsurface_set_uvs(POLY_GT4 *pack, wsurface_uv *uvs, wsurface_work *work)
{
    wsurface_uv *a;
    wsurface_uv *b;
    wsurface_uv *c;
    wsurface_uv *d;
    int i;
    int j;

    for (j = 0; j < work->rows; j++) {
        a = &uvs[j * (work->cols + 1)];
        b = a + 1;
        c = a + work->cols + 1;
        d = a + work->cols + 2;
        for (i = 0; i < work->cols; i++) {
            pack->u0 = a->u;
            pack->v0 = a->v;
            pack->u1 = b->u;
            pack->v1 = b->v;
            pack->u2 = c->u;
            pack->v2 = c->v;
            pack->u3 = d->u;
            pack->v3 = d->v;
            pack++;
            a++;
            b++;
            c++;
            d++;
        }
    }
}

// 22 to 42 into the texture on each axis in a pattern of eight (0, 5, 10, 15, 20, 15, 10, 5 more), give or take 8.
void wsurface_base_uvs(wsurface_uv *uv, dg_texture *tex, wsurface_work *work)
{
    int i;
    int j;
    int a;
    int b;

    for (j = 0; j <= work->rows; j++) {
        a = j & 7;
        if (a >= 5) {
            a = 8 - a;
        }
        for (i = 0; i <= work->cols; i++) {
            b = i & 7;
            if (b >= 5) {
                b = 8 - b;
            }
            uv->u = tex->u + (b * 5 + 22 + rand_around(8));
            uv->v = tex->v + (a * 5 + 22 + rand_around(8));
            uv++;
        }
    }
}

// The springs stepped, then each point moved by spring k % 16 (k its place in the grid).
// Not built: kept as assembly until it matches (open-items.md).
void wsurface_wave(wsurface_uv *base, wsurface_uv *out, wsurface_work *work)
{
    wsurface_pair *p;
    int i;
    int j;
    int n;
    wsurface_pair *pp;
    wsurface_pair *vp;
    wsurface_pair *ap;

    pp = work->pos;
    vp = work->vel;
    ap = work->acc;
    for (i = 0; i < 16; i++) {
        pp->x += vp->x;
        pp->y += vp->y;
        vp->x += ap->x;
        vp->y += ap->y;
        if (vp->x > 0) {
            ap->x--;
        } else if (vp->x < 0) {
            ap->x++;
        }
        if (vp->y > 0) {
            ap->y--;
        } else if (vp->y < 0) {
            ap->y++;
        }
        pp++;
        vp++;
        ap++;
    }
    n = work->points & 0xFFF0;
    for (j = 0; j < n; j += 16) {
        p = work->pos;
        for (i = 0; i < 16; i++) {
            out->u = base->u + (p->x >> 5);
            out->v = base->v + (p->y >> 5);
            out++;
            base++;
            p++;
        }
    }
    p = work->pos;
    n = work->points & 0xF;
    for (i = 0; i < n; i++) {
        out->u = base->u + (p->x >> 5);
        out->v = base->v + (p->y >> 5);
        out++;
        base++;
        p++;
    }
}

// The quads' points: a level grid of dx by dz steps about center.
void wsurface_set_verts(wsurface_work *work, SVECTOR *center, int dx, int dz)
{
    SVECTOR start;
    SVECTOR d;                          // set, never read
    SVECTOR p;
    SVECTOR *v;
    int i;
    int j;

    start.vx = center->vx - (dx * work->cols >> 1);
    start.vz = center->vz - (dz * work->rows >> 1);
    start.vy = center->vy;
    d.vx = dx;
    d.vz = dz;
    d.vy = 0;
    v = work->verts;
    for (j = 0; j < work->rows; j++) {
        p = start;
        for (i = 0; i < work->cols; i++) {
            *v = p;
            v++;
            *v = p;
            v->vx += dx;
            v++;
            *v = p;
            v->vz += dz;
            v++;
            *v = p;
            v->vx += dx;
            v->vz += dz;
            v++;
            p.vx += dx;
        }
        start.vz += dz;
    }
}

void wsurface_act(wsurface_work *work)
{
    unsigned short codes[2];

    GM_CurrentMap = work->map;
    codes[0] = name_code(wsurface_jikkou);
    codes[1] = name_code(wsurface_teishi);
    switch (message_which(work->name, 2, codes)) {
    case 0:
        work->on = 1;
        break;
    case 1:
        work->on = 0;
        break;
    }
    if (work->on == 1) {
        wsurface_wave(work->base, work->uvs, work);
        wsurface_set_uvs((POLY_GT4 *)work->prim->packs[gv_buffer], work->uvs, work);
    }
}

void wsurface_die(wsurface_work *work)
{
    dg_prim *prim;

    prim = work->prim;
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
    mem_free_area2((char *)work->verts);
}

static __inline__ dg_prim *wsurface_get_prim(int flags, int n, int chanl, SVECTOR *v, void *extra)
{
    dg_prim *prim;

    prim = prim_make(flags, n, chanl, v, extra);
    if (prim) {
        chanl_queue_prim(prim);
        prim->groups = GM_CurrentMap;
    }
    return prim;
}

// 'p' the centre, 't' the texture ("lsight"), 'n' the quads across and along (20, 20), 's' their size (500, 500);
// 'b' two corners instead, which set the centre and the size.
// Not built: kept as assembly until it matches (open-items.md).
int wsurface_init(wsurface_work *work, int name, int map)
{
    SVECTOR center;
    SVECTOR step;
    SVECTOR size;
    SVECTOR b;
    SVECTOR a;
    dg_texture *tex;
    dg_texture *t;
    dg_prim *prim;
    char *mem;
    int verts_size;
    int uv_size;
    int i;

    GM_CurrentMap = map;
    option_vector0('p', &center);
    tex = text_get(option_short('t', name_code(wsurface_lsight)));
    work->tex = tex;
    option_vector('n', 20, 20, 0, &size);
    option_vector('s', 500, 500, 0, &step);
    t = work->tex;
    if (GCL_GetOption('b')) {
        parse_vector(parse_next(), (short *)&a);
        parse_vector(parse_next(), (short *)&b);
        step.vx = (b.vx - a.vx) / size.vx;
        step.vy = (b.vz - a.vz) / size.vy;
        center.vx = (b.vx + a.vx) / 2;
        center.vy = (b.vy + a.vy) / 2;
        center.vz = (b.vz + a.vz) / 2;
    }
    work->cols = size.vx;
    work->rows = size.vy;
    work->n = work->cols * work->rows;
    work->points = (work->cols + 1) * (work->rows + 1);
    verts_size = work->n * 32;
    uv_size = work->points * 4;
    mem = mem_alloc_area2(verts_size + work->points * 8);
    if (!mem) {
        return -1;
    }
    work->verts = (SVECTOR *)mem;
    work->base = (wsurface_uv *)(mem + verts_size);
    work->uvs = (wsurface_uv *)(mem + verts_size + uv_size);
    work->prim = prim = wsurface_get_prim(20, work->n, 0, work->verts, 0);
    if (!prim || !tex) {
        return -1;
    }
    wsurface_init_packs((POLY_GT4 *)prim->packs[0], t, work);
    wsurface_init_packs((POLY_GT4 *)work->prim->packs[1], t, work);
    wsurface_edge_shade((POLY_GT4 *)work->prim->packs[0], 0, work);
    wsurface_edge_shade((POLY_GT4 *)work->prim->packs[1], 0, work);
    wsurface_set_verts(work, &center, step.vx, step.vy);
    wsurface_base_uvs(work->base, t, work);
    for (i = 0; i < 16; i++) {
        work->pos[i].x = 0;
        work->pos[i].y = 0;
        work->vel[i].x = 0;
        work->vel[i].y = 0;
        work->acc[i].x = rand_around(8);
        work->acc[i].y = rand_around(8);
    }
    return 0;
}

void *wsurface_new(int name, int map)
{
    wsurface_work *work;

    work = actor_new(5, sizeof(wsurface_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)wsurface_act, (actor_routine)wsurface_die, wsurface_file);
        if (wsurface_init(work, name, map) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        work->map = map;
        work->name = name;
        work->on = 1;
    }
    return work;
}

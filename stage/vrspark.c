// Sparks along a model's edges (VR): the 'k' model gives each vertex's neighbours along its quads' edges; sparks
// start now and then and run along them, a trail of six quads facing the eye.
#include "sdk.h"
#include "actor.h"
#include "gvd.h"
#include "gcl.h"
#include "cache.h"
#include "control.h"
#include "dg.h"
#include "prim.h"
#include "chanl.h"
#include "camera.h"
#include "mem.h"

typedef struct {
    short n;
    unsigned char to[6];                // the neighbours' indices
} vrspark_list;

typedef struct {
    int n_vertices;
    SVECTOR *vertices;
    vrspark_list *lists;                // by vertex
} vrspark_edges;

// 0x198 bytes. The trail is a ring of six quads: the head grows the newest, the tail shrinks the oldest, each in
// quarters over four frames.
typedef struct {
    int vertex;                         // the vertex the head is going to
    int prev;                           // the one before it, -1 at first
    SVECTOR *at;                        // vertex's place
    SVECTOR pos;                        // the tail's point
    SVECTOR quads[6][4];                // corners 0 and 1 at the start, 2 and 3 at the end
    int head;
    int head_t;
    int tail;
    int tail_t;
    int state;                          // 0 off, 1 growing, 2 running, 3 ending
    dg_prim *prims[6];
    POLY_FT4 *packs[6][2];              // by buffer
    int part;
    vrspark_edges *edges;               // the part's
    VECTOR offsets[6];                  // half the quad's width, across the edge and the line to the eye
} vrspark_spark;

typedef struct {
    actor head;
    vrspark_edges *edges;               // by part
    vrspark_spark sparks[8];
    int n_parts;
} vrspark_work;

// In each stage's data:
extern char vrspark_no_model[];         // "Set name of kmd file ! \n "
extern char vrspark_file[];             // "vrspark.c"

extern int GM_CurrentMap;

void vrspark_next_edge(vrspark_spark *s);

// Starts the first spark that is off, at a random vertex of a random part.
// Not built: kept as assembly until it matches (open-items.md).
void vrspark_start(vrspark_work *work)
{
    dg_texture *tex;
    dg_texture t;
    vrspark_spark *s;
    dg_prim *prim;
    int n;
    int i;

    tex = text_get(0xB09B);
    s = work->sparks;
    for (n = 8; n != 0; n--, s++) {
        if (s->state == 0) {
            for (i = 0; i < 6; i++) {
                prim = prim_make(274, 1, 0, *(i + s->quads), 0);
                if (prim) {
                    chanl_queue_prim(prim);
                    prim->groups = GM_CurrentMap;
                }
                s->prims[i] = prim;
                prim->world = prim_identity;
                s->prims[i]->ot_offset = 255;
                s->packs[i][0] = (POLY_FT4 *)s->prims[i]->packs[0];
                s->packs[i][1] = (POLY_FT4 *)s->prims[i]->packs[1];
                setPolyFT4(s->packs[i][0]);
                setPolyFT4(s->packs[i][1]);
                setSemiTrans(s->packs[i][0], 1);
                setSemiTrans(s->packs[i][1], 1);
                t = *tex;
                {
                    unsigned char u;
                    unsigned char v;
                    unsigned char w;
                    unsigned char h;

                    u = t.u;
                    w = t.w;
                    v = t.v;
                    h = t.h;
                    s->packs[i][0]->u0 = u + w;
                    s->packs[i][0]->v0 = v + h;
                    s->packs[i][0]->u1 = u;
                    s->packs[i][0]->v1 = v + h;
                    s->packs[i][0]->u2 = u + w;
                    s->packs[i][0]->v2 = v;
                    s->packs[i][0]->u3 = u;
                    s->packs[i][0]->v3 = v;
                    s->packs[i][0]->tpage = t.tpage;
                    s->packs[i][0]->clut = t.clut;
                }
                {
                    unsigned char u;
                    unsigned char v;
                    unsigned char w;
                    unsigned char h;

                    u = t.u;
                    w = t.w;
                    v = t.v;
                    h = t.h;
                    s->packs[i][1]->u0 = u + w;
                    s->packs[i][1]->v0 = v + h;
                    s->packs[i][1]->u1 = u;
                    s->packs[i][1]->v1 = v + h;
                    s->packs[i][1]->u2 = u + w;
                    s->packs[i][1]->v2 = v;
                    s->packs[i][1]->u3 = u;
                    s->packs[i][1]->v3 = v;
                    s->packs[i][1]->tpage = t.tpage;
                    s->packs[i][1]->clut = t.clut;
                }
            }
            s->head = s->tail = 5;
            s->tail_t = 0;
            s->part = rand() % work->n_parts;
            s->edges = &work->edges[s->part];
            s->vertex = rand() % s->edges->n_vertices;
            s->at = &s->edges->vertices[s->vertex];
            s->pos.vx = s->at->vx;
            s->pos.vy = s->at->vy;
            s->pos.vz = s->at->vz;
            vrspark_next_edge(s);
            s->state = 1;
            s->prev = -1;
            return;
        }
    }
}

// Ends a spark: frees its prims.
void vrspark_end(vrspark_spark *s)
{
    dg_prim *prim;
    int i;

    for (i = 0; i < 6; i++) {
        prim = s->prims[i];
        if (prim) {
            chanl_dequeue_prim(prim);
            prim_free(prim);
        }
    }
    s->state = 0;
}

// t quarters of the way from a to b.
void vrspark_lerp(SVECTOR *out, SVECTOR *a, SVECTOR *b, int t)
{
    out->vx = (b->vx * t + a->vx * (4 - t)) / 4;
    out->vy = (b->vy * t + a->vy * (4 - t)) / 4;
    out->vz = (b->vz * t + a->vz * (4 - t)) / 4;
}

// The head quad's far corners, head_t quarters of the way to the next vertex.
void vrspark_head_step(vrspark_spark *s)
{
    SVECTOR v;

    v.vx = s->at->vx + (*(s->head + s->offsets)).vx;
    v.vy = s->at->vy + (*(s->head + s->offsets)).vy;
    v.vz = s->at->vz + (*(s->head + s->offsets)).vz;
    vrspark_lerp(&(*(s->head + s->quads))[2], &(*(s->head + s->quads))[0], &v, s->head_t);
    v.vx = s->at->vx - (*(s->head + s->offsets)).vx;
    v.vy = s->at->vy - (*(s->head + s->offsets)).vy;
    v.vz = s->at->vz - (*(s->head + s->offsets)).vz;
    vrspark_lerp(&(*(s->head + s->quads))[3], &(*(s->head + s->quads))[1], &v, s->head_t);
}

// The tail quad's near corners, tail_t quarters of the way to its far ones.
void vrspark_tail_step(vrspark_spark *s)
{
    SVECTOR v;

    v.vx = s->pos.vx + (*(s->tail + s->offsets)).vx;
    v.vy = s->pos.vy + (*(s->tail + s->offsets)).vy;
    v.vz = s->pos.vz + (*(s->tail + s->offsets)).vz;
    vrspark_lerp(&(*(s->tail + s->quads))[0], &v, &(*(s->tail + s->quads))[2], s->tail_t);
    v.vx = s->pos.vx - (*(s->tail + s->offsets)).vx;
    v.vy = s->pos.vy - (*(s->tail + s->offsets)).vy;
    v.vz = s->pos.vz - (*(s->tail + s->offsets)).vz;
    vrspark_lerp(&(*(s->tail + s->quads))[1], &v, &(*(s->tail + s->quads))[3], s->tail_t);
}

// The head turns onto a random edge from its vertex (not back the way it came), with a new quad across it facing
// the eye; the six quads' colours fade from the head back.
void vrspark_next_edge(vrspark_spark *s)
{
    VECTOR d;
    VECTOR e;
    VECTOR n;
    vrspark_list *list;
    unsigned short r;
    int i;
    int k;

    s->head = (s->head + 1) % 6;
    s->head_t = 1;
    list = &s->edges->lists[s->vertex];
    r = rand() % list->n;
    if (list->to[r] == s->prev) {
        s->prev = s->vertex;
        if (r != 0) {
            s->vertex = list->to[r - 1];
        } else {
            s->vertex = list->to[1];
        }
    } else {
        int v;

        v = s->vertex;
        s->vertex = list->to[r];
        s->prev = v;
    }
    d.vx = s->at->vx - s->edges->vertices[s->vertex].vx;
    d.vy = s->at->vy - s->edges->vertices[s->vertex].vy;
    d.vz = s->at->vz - s->edges->vertices[s->vertex].vz;
    e.vx = s->at->vx - camera_final.v.eye.vx;
    e.vy = s->at->vy - camera_final.v.eye.vy;
    e.vz = s->at->vz - camera_final.v.eye.vz;
    OuterProduct12(&d, &e, &n);
    VectorNormal(&n, &d);
    (*(s->head + s->offsets)).vx = d.vx * 40 / 4096;
    (*(s->head + s->offsets)).vy = d.vy * 40 / 4096;
    (*(s->head + s->offsets)).vz = d.vz * 40 / 4096;
    (*(s->head + s->quads))[0].vx = s->at->vx + (*(s->head + s->offsets)).vx;
    (*(s->head + s->quads))[0].vy = s->at->vy + (*(s->head + s->offsets)).vy;
    (*(s->head + s->quads))[0].vz = s->at->vz + (*(s->head + s->offsets)).vz;
    (*(s->head + s->quads))[1].vx = s->at->vx - (*(s->head + s->offsets)).vx;
    (*(s->head + s->quads))[1].vy = s->at->vy - (*(s->head + s->offsets)).vy;
    (*(s->head + s->quads))[1].vz = s->at->vz - (*(s->head + s->offsets)).vz;
    (*(s->head + s->quads))[2].vx = s->at->vx + (*(s->head + s->offsets)).vx;
    (*(s->head + s->quads))[2].vy = s->at->vy + (*(s->head + s->offsets)).vy;
    (*(s->head + s->quads))[2].vz = s->at->vz + (*(s->head + s->offsets)).vz;
    (*(s->head + s->quads))[3].vx = s->at->vx - (*(s->head + s->offsets)).vx;
    (*(s->head + s->quads))[3].vy = s->at->vy - (*(s->head + s->offsets)).vy;
    (*(s->head + s->quads))[3].vz = s->at->vz - (*(s->head + s->offsets)).vz;
    s->at = &s->edges->vertices[s->vertex];
    s->prims[s->head]->flags &= ~0x100;
    i = 0;
    k = s->head;
    do {
        s->packs[k][0]->r0 = (5 - i) * 64 / 5;
        s->packs[k][0]->g0 = ((5 - i) * 64 + i * 32) / 5;
        s->packs[k][0]->b0 = 32;
        s->packs[k][1]->r0 = (5 - i) * 48 / 5;
        s->packs[k][1]->g0 = ((5 - i) * 48 + i * 32) / 5;
        s->packs[k][1]->b0 = i * 32 / 5;
        i++;
        if (--k < 0) {
            k = 5;
        }
    } while (k != s->head);
}

// The tail moves on to the next quad, its point that quad's start.
void vrspark_tail_next(vrspark_spark *s)
{
    s->tail = (s->tail + 1) % 6;
    s->pos.vx = (*(s->tail + s->quads))[0].vx - (*(s->tail + s->offsets)).vx;
    s->pos.vy = (*(s->tail + s->quads))[0].vy - (*(s->tail + s->offsets)).vy;
    s->pos.vz = (*(s->tail + s->quads))[0].vz - (*(s->tail + s->offsets)).vz;
    s->tail_t = 1;
}

// Whether a packet's first corner is off the screen.
int vrspark_off_screen(POLY_FT4 *p)
{
    int off;

    off = 0;
    if ((unsigned short)(p->x0 + 160) > (unsigned short)(p->x0 - 160) ||
        (unsigned short)(p->y0 + 112) > (unsigned short)(p->y0 - 112)) {
        off = 1;
    }
    return off;
}

// Each spark grows to its full length, runs until 1 in 20 at a vertex or off the screen, then shrinks away.
void vrspark_move(vrspark_work *work)
{
    vrspark_spark *s;
    int i;

    s = work->sparks;
    for (i = 8; i != 0; i--, s++) {
        switch (s->state) {
        case 0:
            break;
        case 1:
            vrspark_head_step(s);
            if (++s->head_t == 5) {
                vrspark_next_edge(s);
                if ((s->head + 2) % 6 == s->tail) {
                    s->state = 2;
                    s->tail_t = 1;
                }
                if (vrspark_off_screen(s->packs[(s->head + 5) % 6][(gv_buffer + 1) & 1])) {
                    s->state = 2;
                    s->tail_t = 1;
                }
            }
            break;
        case 2:
            vrspark_tail_step(s);
            if (++s->tail_t == 5) {
                vrspark_tail_next(s);
            }
            vrspark_head_step(s);
            if (++s->head_t == 5) {
                vrspark_next_edge(s);
                if (rand() % 100 < 5) {
                    s->state = 3;
                    s->tail_t = 1;
                }
                if (vrspark_off_screen(s->packs[(s->head + 5) % 6][(gv_buffer + 1) & 1])) {
                    s->state = 3;
                    s->tail_t = 1;
                }
            }
            break;
        case 3:
            vrspark_tail_step(s);
            if (++s->tail_t == 5) {
                vrspark_tail_next(s);
                if (s->tail == s->head) {
                    vrspark_end(s);
                }
            }
            break;
        }
    }
}

void vrspark_act(vrspark_work *work)
{
    if (rand() % 100 < 30) {
        vrspark_start(work);
    }
    vrspark_move(work);
}

void vrspark_die(vrspark_work *work)
{
    vrspark_edges *e;
    int i;

    for (i = 0; i < 8; i++) {
        if (work->sparks[i].state) {
            vrspark_end(&work->sparks[i]);
        }
    }
    e = work->edges;
    for (i = 0; i < work->n_parts; i++, e++) {
        mem_free_area2((char *)e->lists);
    }
    mem_free_area2((char *)work->edges);
}

void vrspark_add_edge(vrspark_edges *e, unsigned char *from, unsigned char *to)
{
    vrspark_list *list;
    int i;

    list = &e->lists[*from];
    for (i = 0; i < list->n; i++) {
        if (list->to[i] == *to) {
            return;
        }
    }
    list->n++;
    list->to[i] = *to;
}

void vrspark_build(vrspark_work *work, dg_kmd *kmd)
{
    vrspark_edges *e;
    dg_model *part;
    unsigned char *face;
    int i;
    unsigned int j;

    e = work->edges;
    for (i = 0; i < work->n_parts; i++, e++) {
        part = &kmd->parts[i];
        face = part->faces;
        e->vertices = part->vertices;
        for (j = 0; j < part->n_vertices; j++) {
            e->lists[j].n = 0;
        }
        for (j = part->n_polys; j != 0; j--, face += 4) {
            vrspark_add_edge(e, face, face + 1);
            vrspark_add_edge(e, face + 1, face + 2);
            vrspark_add_edge(e, face + 2, face + 3);
            vrspark_add_edge(e, face + 3, face);
            vrspark_add_edge(e, face + 1, face);
            vrspark_add_edge(e, face + 2, face + 1);
            vrspark_add_edge(e, face + 3, face + 2);
            vrspark_add_edge(e, face, face + 3);
        }
    }
}

int vrspark_init(vrspark_work *work, int map)
{
    dg_kmd *kmd;
    vrspark_edges *e;
    unsigned char *opt;
    int i;

    GM_CurrentMap = map;
    opt = GCL_GetOption('k');
    if (!opt) {
        printf(vrspark_no_model);
        return -1;
    }
    kmd = GV_GetCache(cache_name_id(parse_string(opt), 'k'));
    work->n_parts = kmd->n_parts;
    work->edges = mem_alloc_area2(work->n_parts * sizeof(vrspark_edges));
    if (!work->edges) {
        return -1;
    }
    e = work->edges;
    for (i = 0; i < work->n_parts; i++, e++) {
        e->n_vertices = kmd->parts[i].n_vertices;
        e->lists = mem_alloc_area2(e->n_vertices * sizeof(vrspark_list));
        if (!e->lists) {
            return -1;
        }
    }
    vrspark_build(work, kmd);
    return 0;
}

void *vrspark_new(int name, int map)
{
    vrspark_work *work;

    work = actor_new(5, sizeof(vrspark_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)vrspark_act, (actor_routine)vrspark_die, vrspark_file);
        if (vrspark_init(work, map) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}

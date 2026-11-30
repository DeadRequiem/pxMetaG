// Sparks round the player (VR): 32 "rcm_l" squares closing in on where the player stood, strips doing the same
// (sn_in_ef.c) three times, a lens flare (lens_fl2.c), and the screen fading to white, back in 15 frames at the end.
#include "sdk.h"
#include "actor.h"
#include "control.h"
#include "object.h"
#include "dg.h"
#include "prim.h"
#include "chanl.h"
#include "geom.h"
#include "gcl.h"
#include "util.h"
#include "fadeio.h"
#include "sn_in_ef.h"
#include "lens_fl2.h"

typedef struct {
    actor head;
    int map;
    MATRIX world;                       // the player's, at the start
    SVECTOR flare_pos;
    SVECTOR flare_vel;
    int unknown_54;
    dg_prim *prim;
    SVECTOR verts[32];                  // pad: the square's size before its depth
    SVECTOR pos;
    SVECTOR colour;                     // 'c', else white
    SVECTOR unknown_16C;                // a second 'c' vector lands here; not read
    dg_texture *tex;
    int unknown_178;
    int size;                           // the sparks' start distance, less 100
    int done;                           // set at the end: the strips end
    int time;                           // frames left ('t', 30 by default)
    int total;
    void *fade;
    SVECTOR rots[32];                   // pad: 0 waiting, 1 coming in, 2 to start again
    SVECTOR moves[32];                  // vz the distance out; pad the frames to wait, then the step
} snake_e1_work;

extern int GM_CurrentMap;
extern int gv_buffer;
extern gm_object *player_object;
// In each stage's data:
extern unsigned char snake_e1_texture[]; // "rcm_l"
extern char snake_e1_file[];            // "snake_e1.c"

// The script's next vectors into out, while there are any; how many.
int snake_e1_parse_vectors(unsigned char *opt, SVECTOR *out)
{
    unsigned char *p;
    int n;

    n = 0;
    while ((p = parse_next())) {
        parse_vector(p, (short *)out);
        out++;
        n++;
    }
    return n;
}

// The prim's own drawing: each packet's first halfword its point's depth, its square the point's pad times the
// projection distance over the depth either side (a point of no depth keeps the size of the one before).
char *snake_e1_draw(dg_prim *prim, char *pack, int n)
{
    SVECTOR *v;
    prim_point *s;
    POLY_FT4 *p;
    int d;
    int w;
    int x;
    int y;

    w = 0;
    v = prim->verts;
    d = chanl_channels[1].screen_dist;
    s = (prim_point *)getScratchAddr(0);
    while (--n >= 0) {
        p = (POLY_FT4 *)pack;
        if (s->sz) {
            w = v->pad * d / s->sz;
        }
        *(short *)pack = s->sz;
        x = s->sxy.vx;
        y = s->sxy.vy;
        p->x0 = x - w;
        p->y0 = y - w;
        p->x1 = x + w;
        p->y1 = y - w;
        p->x2 = x - w;
        p->y2 = y + w;
        p->x3 = x + w;
        p->y3 = y + w;
        s++;
        pack += sizeof(POLY_FT4);
        v++;
    }
    return pack;
}

void snake_e1_act(snake_e1_work *work)
{
    POLY_FT4 *p;
    SVECTOR c;
    SVECTOR *v;
    SVECTOR *r;
    SVECTOR *m;
    int i;

    GM_CurrentMap = work->map;
    p = (POLY_FT4 *)work->prim->packs[gv_buffer];
    v = work->verts;
    r = work->rots;
    m = work->moves;
    for (i = 0; i < 32; i++, v++, r++, m++, p++) {
        switch (r->pad) {
        case 0:
            if (m->pad > 0) {
                m->pad--;
            } else {
                p->r0 = work->colour.vx;
                p->g0 = work->colour.vy;
                p->b0 = work->colour.vz;
                m->pad = rand_around(64);
                r->pad++;
            }
            break;
        case 1:
            r->vx += m->pad;
            r->vy += m->pad;
            r->vz += m->pad;
            m->vz = m->vz * 7 / 8 - 5;
            geom_place(&work->pos, r);
            geom_transform(m, v, 1);
            if (m->vz < 0) {
                r->pad++;
            }
            c.vx = work->colour.vx * m->vz / work->size;
            c.vy = work->colour.vy * m->vz / work->size;
            c.vz = work->colour.vz * m->vz / work->size;
            p->r0 = c.vx;
            p->g0 = c.vy;
            p->b0 = c.vz;
            break;
        case 2:
            m->vx = 0;
            m->vy = 0;
            m->vz = work->size + 100;
            m->pad = 0;
            r->vx = -rand_below(1024);
            r->vy = rand_below(4096);
            r->vz = 0;
            r->pad = 0;
            geom_place(&work->pos, r);
            geom_transform(m, v, 1);
            r->pad = 0;
            break;
        }
    }
    if (work->time == work->total) {
        sn_in_ef_new(&work->world, work->size, &work->done, work->map, &work->colour);
        work->fade = fadeio_new(2, work->total * 4);
    }
    if (work->time == work->total * 2 / 3) {
        sn_in_ef_new(&work->world, work->size * 2 / 3, &work->done, work->map, &work->colour);
    }
    if (work->time == work->total / 2) {
        sn_in_ef_new(&work->world, work->size / 2, &work->done, work->map, &work->colour);
    }
    if (work->time < 0) {
        work->done = 1;
        if (work->fade) {
            actor_destroy_listed(work->fade);
        }
        fadeio_new(3, 15);
        GV_DestroyActor(&work->head);
    }
    work->time--;
}

void snake_e1_set_packs(POLY_FT4 *pack, int n, dg_texture *tex)
{
    int u;
    int v;
    int w;
    int h;

    while (--n >= 0) {
        setPolyFT4(pack);
        setSemiTrans(pack, 1);
        setRGB0(pack, 0, 0, 0);
        u = tex->u;
        w = tex->w;
        v = tex->v;
        h = tex->h;
        pack->u0 = u;
        pack->v0 = v;
        pack->u1 = u + w;
        pack->v1 = v;
        pack->u2 = u;
        pack->v2 = v + h;
        pack->u3 = u + w;
        pack->v3 = v + h;
        pack->tpage = tex->tpage;
        pack->clut = tex->clut;
        pack->tpage |= 0x20;
        pack++;
    }
}

static __inline__ dg_prim *snake_e1_get_prim(int flags, int n, int chanl, SVECTOR *v, void *extra)
{
    dg_prim *prim;

    prim = prim_make(flags, n, chanl, v, extra);
    if (prim) {
        chanl_queue_prim(prim);
        prim->groups = GM_CurrentMap;
    }
    return prim;
}

// 't': the frames; 'c': the colour.
int snake_e1_init(snake_e1_work *work, int name, int map)
{
    unsigned char *opt;
    dg_prim *prim;
    dg_texture *tex;
    SVECTOR *v;
    SVECTOR *r;
    SVECTOR *m;
    int i;

    work->map = map;
    work->size = 5000;
    work->world = player_object->objs->parts[0].world;
    work->pos.vx = work->world.t[0];
    work->pos.vy = work->world.t[1];
    work->pos.vz = work->world.t[2];
    if ((opt = GCL_GetOption('t'))) {
        work->time = parse_int(opt);
    } else {
        work->time = 30;
    }
    work->total = work->time;
    if ((opt = GCL_GetOption('c'))) {
        snake_e1_parse_vectors(opt, &work->colour);
    } else {
        work->colour.vx = 255;
        work->colour.vy = 255;
        work->colour.vz = 255;
    }
    work->prim = prim = snake_e1_get_prim(0x2012, 32, 0, work->verts, 0);
    if (!prim) {
        return -1;
    }
    prim->draw = (void (*)(dg_prim *, char *, int))snake_e1_draw;
    prim->n_verts = 32;
    prim->unknown_4C = work->rots;
    prim->ot_offset = 0;
    for (i = 0; i < 32; i++) {
        work->verts[i].pad = 80;
    }
    work->tex = tex = text_get(name_code(snake_e1_texture));
    if (!tex) {
        return -1;
    }
    snake_e1_set_packs((POLY_FT4 *)prim->packs[0], 32, tex);
    snake_e1_set_packs((POLY_FT4 *)prim->packs[1], 32, tex);
    v = work->verts;
    r = work->rots;
    m = work->moves;
    for (i = 0; i < 32; i++, v++, r++, m++) {
        m->vx = 0;
        m->vy = 0;
        m->vz = work->size + 100;
        m->pad = rand_below(32);
        r->vx = -rand_below(1024);
        r->vy = rand_below(4096);
        r->vz = 0;
        r->pad = 0;
        geom_place(&work->pos, r);
        geom_transform(m, v, 1);
    }
    work->flare_pos.vx = work->world.t[0];
    work->flare_pos.vy = work->world.t[1];
    work->flare_pos.vz = work->world.t[2];
    work->unknown_178 = 0;
    work->done = 0;
    work->flare_vel.vx = rand_around(512);
    work->flare_vel.vy = 0;
    work->flare_vel.vz = rand_around(512);
    lens_fl2_new(&work->flare_pos, &work->flare_vel, work->time);
    return 0;
}

void snake_e1_die(snake_e1_work *work)
{
    dg_prim *prim;

    prim = work->prim;
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
}

void *snake_e1_new(int name, int map)
{
    snake_e1_work *work;

    work = actor_new(5, sizeof(snake_e1_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)snake_e1_act, (actor_routine)snake_e1_die, snake_e1_file);
        if (snake_e1_init(work, name, map) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}

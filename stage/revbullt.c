// Revolver bullets: claymore.c's shots set out from a matrix, 750 a frame along the line traced. At a wall or floor a
// spark and, while ricochets are left, a new bullet turned off it.
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "prim.h"
#include "chanl.h"
#include "target.h"
#include "map.h"
#include "geom.h"
#include "line.h"
#include "wall.h"
#include "matrix.h"
#include "spark.h"
#include "anime.h"
#include "sound.h"
#include "gcl.h"
#include "util.h"

typedef struct {
    SVECTOR v[4];
} revbullt_quad;

typedef struct {
    actor head;
    int map;
    SVECTOR pos;
    SVECTOR step;
    SVECTOR start;
    MATRIX m;
    target target;
    dg_prim *prim;
    SVECTOR verts[8];
    revbullt_quad trail[2];             // the cross section now and a frame before
    int has_trail;
    int range;                          // the line's length
    SVECTOR end;
    SVECTOR normal;                     // of the wall or floor met at the end
    int done;
    int after;                          // frames since done
    int unknown_148;
    int hit;                            // 1 a wall or floor at the end, 2 a target
    int ricochets;
} revbullt_work;

extern int GM_CurrentMap;
extern int gamed_over_state;
extern SVECTOR zero_vector;
// In each stage's data: the trail's cross section (15 each way along x and z), the line ((0, -100, 0) to
// (5, -10740, 32)), the target's size (100 each way) and the step (750 along -y). revolver.c clears ended.
extern SVECTOR revbullt_cross[4];
extern SVECTOR revbullt_line[2];
extern int revbullt_ended;
extern SVECTOR revbullt_size;
extern SVECTOR revbullt_dir;
extern unsigned char revbullt_texture[];        // "bullet"
extern char revbullt_file[];                    // "revbullt.c"

void *revbullt_new(MATRIX *m, int ricochets);

void revbullt_points(SVECTOR *out)
{
    geom_transform(revbullt_cross, out, 4);
}

void revbullt_fill_trail(revbullt_work *work)
{
    revbullt_quad *q;
    int i;

    q = work->trail;
    revbullt_points(q->v);
    for (i = 1; i > 0; i--) {
        q[1] = q[0];
        q++;
    }
}

void revbullt_step_trail(revbullt_work *work)
{
    revbullt_quad *q;
    int i;

    q = &work->trail[1];
    for (i = 1; i > 0; i--) {
        q[0] = q[-1];
        q--;
    }
    revbullt_points(q->v);
}

void revbullt_trail_verts(revbullt_work *work)
{
    revbullt_quad *q;
    SVECTOR *v;
    int i;

    q = work->trail;
    v = work->verts;
    for (i = 1; i > 0; i--) {
        v[0] = q[0].v[0];
        v[1] = q[0].v[1];
        v[2] = q[1].v[0];
        v[3] = q[1].v[1];
        v[4] = q[0].v[2];
        v[5] = q[0].v[3];
        v[6] = q[1].v[2];
        v[7] = q[1].v[3];
        v += 8;
        q++;
    }
}

// Two packets of a buffer, adding (0x60), each a random grey from 127 to 254.
void revbullt_init_polys(POLY_FT4 *p, dg_texture *tex)
{
    int i, j;
    int c, u, w, v, h;

    for (j = 0; j < 1; j++) {
        for (i = 2; i > 0; i--) {
            setlen(p, 9);
            setcode(p, 0x2E);
            c = rand_around(64) + 191;
            p->r0 = c;
            p->g0 = c;
            p->b0 = c;
            u = tex->u;
            w = tex->w;
            p->u0 = p->u2 = u;
            p->u1 = p->u3 = w + u;
            h = tex->h + 1;
            v = tex->v;
            p->v0 = p->v1 = v + h * j;
            p->v2 = p->v3 = v + h * (j + 1) - 1;
            p->tpage = tex->tpage;
            p->clut = tex->clut;
            p->tpage |= 0x60;
            p++;
        }
    }
}

// A floor's record comes back with its top bit clear (as in claymore_trace). Returns the line's length.
int revbullt_trace(revbullt_work *work, MATRIX *m)
{
    SVECTOR pts[2];
    hzd_rec *rec;
    int hit;
    int len;

    geom_set_matrix(m);
    geom_transform(revbullt_line, pts, 2);
    hit = 0;
    if (line_test(map_from_bits(work->map)->hzd, &pts[0], &pts[1], 15, 2)) {
        line_hit_point(&pts[1]);
        rec = line_hit_rec();
        if ((int)rec < 0) {
            wall_normal((short *)rec, &work->normal);
        } else {
            work->normal.vx = ((hzd_floor *)rec)->v[0].n * 16;
            work->normal.vz = ((hzd_floor *)rec)->v[1].n * 16;
            work->normal.vy = ((hzd_floor *)rec)->v[2].n * 16;
        }
        hit = 1;
    }
    work->end = pts[1];
    vec_sub(&pts[1], &pts[0], &pts[0]);
    len = vec_length(&pts[0]);
    work->hit = hit;
    return len;
}

// A target met on the way and hurt (not while the game is ending) stops it there. At a wall or floor, a spark; with
// ricochets left a new bullet (sound 176), else one more ended (sound 40). Hidden, and ended three frames later.
void revbullt_act(revbullt_work *work)
{
    MATRIX m;
    SVECTOR next;
    int n;

    if (!work->done) {
        GM_CurrentMap = work->map;
        vec_add(&work->pos, &work->step, &next);
        if (target_line_nearest(&work->pos, &next, work->map, &work->pos, 2) && !gamed_over_state) {
            GM_MoveTarget(&work->target, &work->pos);
            if (target_damage(&work->target)) {
                work->range = 0;
                work->hit = 2;
                goto placed;
            }
        }
        work->pos = next;
    placed:
        work->m.t[0] = work->pos.vx;
        work->m.t[1] = work->pos.vy;
        work->m.t[2] = work->pos.vz;
        SetRotMatrix(&work->m);
        SetTransMatrix(&work->m);
        if (work->has_trail) {
            revbullt_step_trail(work);
            revbullt_trail_verts(work);
        }
        if (vec_distance(&work->pos, &work->start) >= work->range) {
            if (work->hit == 1) {
                ReadRotMatrix(&m);
                m.t[0] = work->end.vx;
                m.t[1] = work->end.vy;
                m.t[2] = work->end.vz;
                matrix_reflect(&work->normal, &m, &m);
                spark_new(&m, 0);
                if (work->ricochets > 0) {
                    revbullt_new(&m, work->ricochets - 1);
                    anime_small_explosion(&work->end);
                    sound_play_kind(&work->pos, 176, 1);
                } else {
                    revbullt_ended++;
                    sound_play_kind(&work->pos, 40, 1);
                }
            }
            work->done = 1;
            work->after = 0;
            work->step = zero_vector;
        }
    } else {
        n = work->after;
        if (n == 0 && work->has_trail) {
            work->prim->flags |= 0x100;
        }
        if (n >= 3) {
            GV_DestroyActor(&work->head);
        } else {
            work->after = n + 1;
        }
    }
}

void revbullt_die(revbullt_work *work)
{
    dg_prim *prim;

    prim = work->prim;
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
}

// A weapon target (class 4), mode 1, kind 1, damage 48 and 6 more a difficulty level (var_link[1]), pushing by its
// step / 32.
void revbullt_init_target(revbullt_work *work, int side)
{
    SVECTOR push;

    target_set(&work->target, 4, side, &revbullt_size);
    push.vx = work->step.vx / 32;
    push.vy = work->step.vy / 32;
    push.vz = work->step.vz / 32;
    target_set_weapon(&work->target, 1, 1, var_link[1] * 6 + 48, 0, &push);
}

static __inline__ dg_prim *revbullt_get_prim(int flags, int n, int chanl, SVECTOR *v, void *extra)
{
    dg_prim *prim;

    prim = prim_make(flags, n, chanl, v, extra);
    if (prim) {
        chanl_queue_prim(prim);
        prim->groups = GM_CurrentMap;
    }
    return prim;
}

// at_once (0 from revbullt_new): the step the whole line, or 750 with nothing met.
int revbullt_init(revbullt_work *work, MATRIX *m, int trail, int at_once)
{
    SVECTOR dir;
    dg_prim *prim;
    dg_texture *tex;
    int range;

    dir = revbullt_dir;
    work->map = GM_CurrentMap;
    work->m = *m;
    work->pos.vx = m->t[0];
    work->pos.vy = m->t[1];
    work->pos.vz = m->t[2];
    geom_set_matrix(m);
    work->range = range = revbullt_trace(work, m);
    if (at_once) {
        if (!work->hit) {
            range = 750;
        }
        dir.vy = -range;
    }
    geom_rotate(&dir, &work->step, 1);
    work->start.vx = work->pos.vx;
    work->start.vy = work->pos.vy;
    work->start.vz = work->pos.vz;
    if (trail) {
        work->prim = prim = revbullt_get_prim(18, 2, 0, work->verts, 0);
        if (!prim) {
            return -1;
        }
        prim->ot_offset = 1000;
        tex = text_get(name_code(revbullt_texture));
        if (!tex) {
            return -1;
        }
        revbullt_init_polys((POLY_FT4 *)prim->packs[0], tex);
        revbullt_init_polys((POLY_FT4 *)prim->packs[1], tex);
        revbullt_fill_trail(work);
    }
    return 0;
}

void *revbullt_new(MATRIX *m, int ricochets)
{
    revbullt_work *work;
    int trail;

    work = actor_new(5, sizeof(revbullt_work));
    trail = 1;
    if (work) {
        actor_set_routines(&work->head, (actor_routine)revbullt_act, (actor_routine)revbullt_die, revbullt_file);
        if (revbullt_init(work, m, trail, 0) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        revbullt_init_target(work, 2);
        work->has_trail = trail;
        work->done = 0;
        work->ricochets = ricochets;
        work->unknown_148 = 0;
    }
    return work;
}

// The Claymore's shots (0x800758AC-0x800764C4): each an actor flying 1,500 a frame along a line traced when it is
// made (to 10,000 ahead, or the wall or floor it meets), with a trail of two crossed quads and a weapon target; at a
// wall or floor, 11 in 32 go on as a spark.

#include "sdk.h"
#include "actor.h"
#include "anime.h"
#include "chanl.h"
#include "control.h"
#include "dg.h"
#include "gamed.h"
#include "geom.h"
#include "line.h"
#include "map.h"
#include "matrix.h"
#include "prim.h"
#include "sound.h"
#include "target.h"
#include "util.h"
#include "wall.h"
#include "claymore.h"
#include "spark.h"

typedef struct {
    SVECTOR v[4];
} claymore_quad;

typedef struct {
    actor head;
    int map;
    SVECTOR pos;
    SVECTOR rot;
    SVECTOR step;                       // this frame's move
    target target;
    dg_prim *prim;
    SVECTOR verts[8];
    claymore_quad trail[2];             // the cross section now and a frame before
    int range;                          // the line's length
    int travelled;
    SVECTOR end;                        // where the line ends
    SVECTOR normal;                     // of the wall or floor met there
    int done;
    int after;                          // frames since done
    int hit;                            // 1 a wall or floor at the end, 2 a target
} claymore_work;

// The trail's cross section: 20 to each side and up and down.
SVECTOR claymore_cross[4] = {{20, 0, 0}, {-20, 0, 0}, {0, 20, 0}, {0, -20, 0}};
SVECTOR claymore_line[2] = {{0, 0, 200}, {0, 0, 10000}};
SVECTOR claymore_size = {100, 100, 100};

extern map_record *claymore_map;        // where the shots' lines are tested: the maps' current when made
extern int gamed_over_state;
extern SVECTOR zero_vector;
extern SVECTOR noise_pos;
extern int gamed_blast_map;

// The cross section at the GTE's matrix.
void claymore_points(SVECTOR *out)
{
    geom_transform(claymore_cross, out, 4);
}

// Both of the trail's entries the cross section now.
void claymore_fill_trail(claymore_work *work)
{
    claymore_quad *q;
    int i;

    q = work->trail;
    claymore_points(q->v);
    for (i = 1; i > 0; i--) {
        q[1] = q[0];
        q++;
    }
}

// The trail moved on one, the cross section now first.
void claymore_step_trail(claymore_work *work)
{
    claymore_quad *q;
    int i;

    q = &work->trail[1];
    for (i = 1; i > 0; i--) {
        q[0] = q[-1];
        q--;
    }
    claymore_points(q->v);
}

// The two quads from the cross section a frame before to now: the side pair, then the up and down pair.
void claymore_trail_verts(claymore_work *work)
{
    claymore_quad *q;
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

// Two packets of a buffer, adding (0x60), each a random grey from 127 to 254; the texture as one row.
void claymore_init_polys(POLY_FT4 *p, dg_texture *tex)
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

// The line from pos along rot, against claymore_map's walls and floors; where it meets one, the normal there (a
// wall's, or a floor's from its record, whose pointer comes back with its top bit clear). Returns the
// line's length.
int claymore_trace(claymore_work *work, SVECTOR *pos, SVECTOR *rot)
{
    SVECTOR v[2];
    hzd_rec *rec;
    int hit;
    int len;

    geom_place(pos, rot);
    geom_transform(claymore_line, v, 2);
    hit = 0;
    if (line_test(claymore_map->hzd, &v[0], &v[1], 15, 4)) {
        line_hit_point(&v[1]);
        rec = line_hit_rec();
        if ((int)rec < 0) {
            wall_normal((short *)rec, &work->normal);
        } else {
            work->normal.vx = ((hzd_floor *)rec)->v[0].n;
            work->normal.vz = ((hzd_floor *)rec)->v[1].n;
            work->normal.vy = ((hzd_floor *)rec)->v[2].n;
        }
        hit = 1;
    }
    work->end = v[1];
    vec_sub(&v[1], &v[0], &v[0]);
    len = vec_length(&v[0]);
    work->hit = hit;
    return len;
}

// 1,500 a frame, or to the line's end; a target hurt, or the game ending (gamed_over_state), ends the line there. At
// the end, after a wall or floor, 11 in 32 a spark from it, turned off it (sound 40). Then hidden, and
// ended three frames later.
void claymore_act(claymore_work *work)
{
    SVECTOR next;
    MATRIX m;
    int n;

    if (!work->done) {
        GM_CurrentMap = work->map;
        work->travelled += 1500;
        if (work->travelled < work->range) {
            vec_add(&work->pos, &work->step, &next);
        } else {
            next = work->end;
        }
        target_line_nearest(&work->pos, &next, work->map, &next, 255);
        GM_MoveTarget(&work->target, &work->pos);
        if (!gamed_over_state) {
            if (target_damage(&work->target)) {
                work->range = 0;
                work->hit = 2;
            }
        } else {
            work->range = 0;
        }
        work->pos = next;
        geom_place(&work->pos, &work->rot);
        claymore_step_trail(work);
        claymore_trail_verts(work);
        if (work->range <= work->travelled) {
            if (work->hit == 1 && rand_below(32) > 20) {
                ReadRotMatrix(&m);
                m.t[0] = work->end.vx;
                m.t[1] = work->end.vy;
                m.t[2] = work->end.vz;
                matrix_reflect(&work->normal, &m, &m);
                spark_new(&m, 0);
                sound_play_at(&work->pos, 40);
            }
            work->done = 1;
            work->after = 0;
            work->step = zero_vector;
        }
    } else {
        n = work->after;
        if (n == 0) {
            work->prim->flags |= 0x100;
        }
        if (n > 2) {
            GV_DestroyActor(&work->head);
        } else {
            work->after = n + 1;
        }
    }
}

void claymore_die(claymore_work *work)
{
    dg_prim *prim;

    prim = work->prim;
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
}

// A weapon target (class 4), kind 2, damage 256, pushing by its step / 32.
void claymore_init_target(claymore_work *work)
{
    target *t;
    SVECTOR push;

    t = &work->target;
    target_set(t, 4, 0, &claymore_size);
    push.vx = work->step.vx / 32;
    push.vy = work->step.vy / 32;
    push.vz = work->step.vz / 32;
    target_set_weapon(t, 0, 2, 256, 0, &push);
    work->target.f44 = 5;
}

// prim_make, the primitive queued in its channel and shown in the current maps.
static __inline__ dg_prim *claymore_get_prim(int flags, int n, int chanl, SVECTOR *v, void *extra)
{
    dg_prim *prim;

    prim = prim_make(flags, n, chanl, v, extra);
    if (prim) {
        chanl_queue_prim(prim);
        prim->groups = GM_CurrentMap;
    }
    return prim;
}

// From pos along rot turned by up to 512 each way across and up; the line traced; a primitive of kind 18 (two
// packets) on the trail, texture 'bullet'.
int claymore_init(claymore_work *work, SVECTOR *pos, SVECTOR *rot)
{
    SVECTOR step = {0, 0, 1500};
    dg_prim *prim;
    dg_texture *tex;

    work->travelled = 0;
    work->map = GM_CurrentMap;
    work->pos = *pos;
    work->rot = *rot;
    work->rot.vy += rand_around(512);
    work->rot.vx += rand_around(512);
    work->range = claymore_trace(work, &work->pos, &work->rot);
    geom_place(&work->pos, &work->rot);
    geom_rotate(&step, &work->step, 1);
    prim = claymore_get_prim(18, 2, 0, work->verts, 0);
    work->prim = prim;
    if (!prim) {
        return -1;
    }
    prim->ot_offset = 1000;
    tex = text_get(name_code("bullet"));
    if (!tex) {
        return -1;
    }
    claymore_init_polys((POLY_FT4 *)prim->packs[0], tex);
    claymore_init_polys((POLY_FT4 *)prim->packs[1], tex);
    claymore_fill_trail(work);
    return 0;
}

// A noise unless a louder or longer one is on.
static __inline__ void claymore_noise(int level, int frames, SVECTOR *pos)
{
    if (level < gamed_noise_level) {
        return;
    }
    if (level == gamed_noise_level && frames < gamed_noise_frames) {
        return;
    }
    gamed_noise_level = level;
    gamed_noise_frames = frames;
    noise_pos = *pos;
}

// Level 6. n shots from 200 out (on each axis, turned by rot) of pos moved by up to 256 across and 128 up; with
// shot 8 (the first) also sound 41, a noise (255, 32 frames) and the flash (anime_claymore_flash). Returns the
// last made, or 0. The shape of the loop is the original's registers' (a variable that holds 0).
void *claymore_new(SVECTOR *pos, SVECTOR *rot, int n, int shot)
{
    SVECTOR at = {200, 200, 200};
    SVECTOR p;
    claymore_work *work;
    void *none;
    int i;

    work = 0;
    p = *pos;
    p.vx += rand_around(256);
    p.vy += rand_around(128);
    geom_place(&p, rot);
    geom_transform(&at, &at, 1);
    none = 0;
    if (shot == 8) {
        sound_play_at(pos, 41);
        claymore_noise(255, 32, pos);
        anime_claymore_flash(&at, rot);
    }
    claymore_map = map_from_bits(GM_CurrentMap);
    for (i = 0; i < n; i++) {
        work = actor_new(6, sizeof(claymore_work));
        if (work) {
            actor_set_routines(&work->head, (actor_routine)claymore_act, (actor_routine)claymore_die, "claymore.c");
            gamed_blast_map = GM_CurrentMap;
            if (claymore_init(work, &at, rot) < 0) {
                GV_DestroyActor(&work->head);
                return 0;
            }
            claymore_init_target(work);
            work->done = 0;
        } else {
            return none;
        }
    }
    return work;
}

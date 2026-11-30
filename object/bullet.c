// The guns' shots (0x80077AF4-0x8007924C): each an actor flying along a line traced when it is made (from the
// muzzle, against the map's walls and floors, up to the gun's range), with a trail of two crossed quads and a
// weapon target; at a wall or floor a spark or a small explosion, the surface's sound, maybe a noise. The player's
// guns make them through bullet_new, the guards' (stage code) through bullet_new_full.

#include "sdk.h"
#include "actor.h"
#include "anime.h"
#include "chanl.h"
#include "control.h"
#include "dg.h"
#include "gamed.h"
#include "gcl.h"
#include "geom.h"
#include "line.h"
#include "map.h"
#include "matrix.h"
#include "prim.h"
#include "sound.h"
#include "spark.h"
#include "stagesnd.h"
#include "target.h"
#include "util.h"
#include "wall.h"
#include "bullet.h"

typedef struct {
    SVECTOR v[4];
} bullet_quad;

typedef struct {
    actor head;
    int map;
    MATRIX m;                           // the muzzle's; its place follows the shot for the trail
    target target;
    dg_prim *prim;
    SVECTOR verts[8];
    bullet_quad trail[2];               // the cross section now and a frame before
    SVECTOR pos;
    SVECTOR end;                        // where the line ends
    SVECTOR step;                       // this frame's move
    SVECTOR normal;                     // of the wall or floor met
    hzd_rec *rec;                       // what was met (a floor's with its address's top bit clear)
    int trail_kind;                     // 0 none, 1 grey, 2 red; 2 keeps the trail's tail at the muzzle
    int range;                          // the line's length (scaled as the muzzle's matrix)
    int travelled;
    int hit;                            // 1 the line meets a wall or floor
    int noise;                          // 2 a noise where it hits
    int side;
    int flags;                          // 0x100 a spark, 0x200 a long one, 0x400 a small explosion, 0x800 kind 2,
                                        // 0x1000 no line test; makers' 1-0x20 a flash at the muzzle
    int width;
    int damage;
    int max;                            // the line's length at most
    int speed;
    int scale;                          // the muzzle matrix's first column's length (4096 for none)
    int hit_kind;                       // 1 a wall, 2 a floor
    int test;                           // 1 the line is tested against the map
    int code;                           // line_hit_code's
} bullet_work;

int bullet_count = 0;                   // shots made by bullet_new_full; every other one makes no explosion
SVECTOR bullet_cross[4] = {{0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}};
SVECTOR bullet_from = {0, 400, 0};
VECTOR bullet_dir = {0, 0, 0};
SVECTOR bullet_far = {0, -10000, 0};
SVECTOR bullet_size = {100, 100, 100};
SVECTOR bullet_move = {0, 0, 0};
SVECTOR bullet_start = {0, 400, 0};

extern int GM_GameStatus;               // gamed.c's
extern SVECTOR noise_pos;
extern SVECTOR zero_vector;

// The cross section, w to each side and up and down, at the GTE's matrix.
void bullet_points(SVECTOR *out, int w)
{
    bullet_cross[0].vx = w;
    bullet_cross[1].vx = -w;
    bullet_cross[2].vz = w;
    bullet_cross[3].vz = -w;
    geom_transform(bullet_cross, out, 4);
}

// Both of the trail's entries the cross section now.
void bullet_fill_trail(bullet_work *work)
{
    bullet_quad *q;
    int i;

    q = work->trail;
    bullet_points(q->v, work->width);
    for (i = 1; i > 0; i--) {
        q[1] = q[0];
        q++;
    }
}

// The trail moved on one (not for kind 2), the cross section now first.
void bullet_step_trail(bullet_work *work)
{
    bullet_quad *q;
    int i;

    q = &work->trail[1];
    for (i = 1; i > 0; i--) {
        if (work->trail_kind != 2) {
            q[0] = q[-1];
        }
        q--;
    }
    bullet_points(q->v, work->width);
}

// The two quads from the cross section a frame before to now.
void bullet_trail_verts(bullet_work *work)
{
    bullet_quad *q;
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

// Two packets of a buffer, adding (0x60): kind 2 (255, 85, 85); else red -32 to 95 at random, green and blue
// two thirds of it, each kept as a byte (so the negative ones come out near white).
void bullet_init_polys(POLY_FT4 *p, dg_texture *tex, int kind)
{
    int i, j;
    int r, g, u, w, v, h;

    for (j = 0; j < 1; j++) {
        for (i = 2; i > 0; i--) {
            setlen(p, 9);
            setcode(p, 0x2E);
            if (kind == 2) {
                r = 255;
                g = 85;
            } else {
                r = rand_below(128) - 32;
                g = r / 3 * 2;
            }
            p->r0 = r;
            p->g0 = g;
            p->b0 = g;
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

// The shot's line from 400 out of the muzzle, max long: its end clipped to 16 bits (the others scaled with it,
// in steps of 2 to the shift), then tested against the map in pieces of 10,000 at most. Returns the
// distance to what it meets, or max. The clipping keeps the limit in the flag's variable and jumps
// as the original does.
int bullet_trace(bullet_work *work, MATRIX *m, int range)
{
    SVECTOR start;
    SVECTOR b;
    SVECTOR a;
    VECTOR d;
    VECTOR v;
    SVECTOR s;
    map_record *map;
    hzd_rec *rec;
    int shift, t, k, n, clipped, dist, step, kind;

    geom_transform(&bullet_from, &a, 1);
    start = a;
    bullet_dir.vy = -work->max;
    ApplyRotMatrixLV(&bullet_dir, &d);
    d.vx += a.vx;
    d.vy += a.vy;
    d.vz += a.vz;
    clipped = 0;
    if (work->max > 32767) {
        t = work->max >> 15;
        for (shift = 3; !(t & 4); shift--) {
            t <<= 1;
        }
    } else {
        shift = 0;
    }
    n = d.vx;
    if (n < -32768) {
        clipped = -32768;
        d.vx = clipped;
    } else if (n > 32767) {
        clipped = 32767;
        d.vx = clipped;
    } else {
        goto skip_x;
    }
    k = (clipped - a.vx) >> shift;
    n = (n - a.vx) >> shift;
    d.vy = (d.vy - a.vy) * k / n + a.vy;
    d.vz = (d.vz - a.vz) * k / n + a.vz;
    clipped = 1;
skip_x:
    n = d.vy;
    if (n < -32768) {
        clipped = -32768;
        d.vy = clipped;
    } else if (n > 32767) {
        clipped = 32767;
        d.vy = clipped;
    } else {
        goto skip_y;
    }
    k = (clipped - a.vy) >> shift;
    n = (n - a.vy) >> shift;
    d.vx = (d.vx - a.vx) * k / n + a.vx;
    d.vz = (d.vz - a.vz) * k / n + a.vz;
    clipped = 1;
skip_y:
    n = d.vz;
    if (n < -32768) {
        clipped = -32768;
        d.vz = clipped;
    } else if (n > 32767) {
        clipped = 32767;
        d.vz = clipped;
    } else {
        goto skip_z;
    }
    k = (clipped - a.vz) >> shift;
    n = (n - a.vz) >> shift;
    d.vy = (d.vy - a.vy) * k / n + a.vy;
    d.vx = (d.vx - a.vx) * k / n + a.vx;
    clipped = 1;
skip_z:
    if (clipped) {
        v.vx = (d.vx - a.vx) >> shift;
        v.vy = (d.vy - a.vy) >> shift;
        v.vz = (d.vz - a.vz) >> shift;
        Square0(&v, &v);
        work->max = SquareRoot0(v.vx + v.vy + v.vz) << shift;
    }
    if (work->max > 10000) {
        ApplyRotMatrix(&bullet_far, &v);
        s.vx = v.vx;
        s.vy = v.vy;
        s.vz = v.vz;
        vec_add(&a, &s, &b);
        step = 10000;
    } else {
        b.vx = d.vx;
        b.vy = d.vy;
        b.vz = d.vz;
        step = work->max;
    }
    work->end = b;
    map = map_from_bits(work->map);
    dist = 0;
    while (1) {
        kind = work->test;
        if (kind == 1 && line_test(map->hzd, &start, &b, 15, 4)) {
            line_hit_point(&work->end);
            work->rec = line_hit_rec();
            work->code = line_hit_code();
            if ((int)work->rec < 0) {
                work->hit_kind = kind;
                wall_normal((short *)work->rec, &work->normal);
            } else {
                work->hit_kind = 2;
                rec = work->rec;
                work->normal.vx = ((hzd_floor *)rec)->v[0].n * 16;
                work->normal.vz = ((hzd_floor *)rec)->v[1].n * 16;
                work->normal.vy = ((hzd_floor *)rec)->v[2].n * 16;
            }
            work->hit = 1;
            v.vx = (work->end.vx - a.vx) >> 1;
            v.vy = (work->end.vy - a.vy) >> 1;
            v.vz = (work->end.vz - a.vz) >> 1;
            Square0(&v, &v);
            return SquareRoot0(v.vx + v.vy + v.vz) << 1;
        }
        dist += step;
        if (dist >= work->max) {
            return work->max;
        }
        start = b;
        if (dist + step >= work->max) {
            b.vx = d.vx;
            b.vy = d.vy;
            b.vz = d.vz;
        } else {
            b.vx += s.vx;
            b.vy += s.vy;
            b.vz += s.vz;
        }
    }
}

// A noise unless a louder or longer one is on.
static __inline__ void bullet_noise(int level, int frames, SVECTOR *pos)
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

// speed a frame, or to the line's end, stopped at the nearest target box (hurt); at the line's end, after a wall
// or floor (not a wall with code bit 0x20), a spark off it or (while GM_GameStatus 0x100, on a floor) a small
// explosion, the surface's sound (the PSG1's as the player's own), maybe a noise; then ended.
void bullet_act(bullet_work *work)
{
    MATRIX m;
    SVECTOR next;
    map_record *map;
    int n, snd;

    GM_CurrentMap = work->map;
    map = map_from_bits(work->map);
    snd = 0;
    n = work->travelled + work->speed;
    work->travelled = n;
    if (work->range < n) {
        next = work->end;
    } else {
        vec_add(&work->pos, &work->step, &next);
    }
    if (target_line_nearest(&work->pos, &next, map->bits, &next, work->side)) {
        GM_MoveTarget(&work->target, &next);
        target_damage(&work->target);
        GV_DestroyActor(&work->head);
        return;
    }
    work->pos = next;
    if (work->trail_kind) {
        work->m.t[0] = work->pos.vx;
        work->m.t[1] = work->pos.vy;
        work->m.t[2] = work->pos.vz;
        geom_set_matrix(&work->m);
        bullet_step_trail(work);
        bullet_trail_verts(work);
    }
    if (work->travelled > work->range) {
        if (work->hit == 1 && (work->hit_kind != 1 || !(work->code & 0x20))) {
            if ((GM_GameStatus & 0x100) && work->hit_kind == 2) {
                anime_small_explosion(&work->end);
            } else {
                work->m.t[0] = work->end.vx;
                work->m.t[1] = work->end.vy;
                work->m.t[2] = work->end.vz;
                m = work->m;
                matrix_reflect(&work->normal, &m, &m);
                if (work->flags & 0x200) {
                    spark_new(&m, 1);
                } else if (work->flags & 0x100) {
                    spark_new(&m, 0);
                }
            }
            if ((work->flags & 0x400) && !(bullet_count & 1)) {
                anime_small_explosion(&work->end);
            }
            switch (work->hit_kind) {
            case 1:
                snd = stagesnd_surface_se(work->code, 1);
                break;
            case 2:
                snd = stagesnd_surface_se((signed char)(work->rec->h0 >> 8), 2);
                break;
            }
            if (snd) {
                if (D_800B7534.weapon == 9) {
                    sound_play_with(0, 63, snd);
                } else {
                    sound_play_at(&work->end, snd);
                }
            }
            if (work->noise == 2) {
                bullet_noise(100, 2, &work->end);
            }
        }
        GV_DestroyActor(&work->head);
    }
}

void bullet_die(bullet_work *work)
{
    dg_prim *prim;

    prim = work->prim;
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
}

// A weapon target (class 4) the size of bullet_size, kind 1 (2 with flag 0x800), pushing by its step / 8.
int bullet_init_target(bullet_work *work, int side)
{
    target *t;
    SVECTOR push;

    t = &work->target;
    target_set(t, 4, side, &bullet_size);
    push.vx = work->step.vx >> 3;
    push.vy = work->step.vy >> 3;
    push.vz = work->step.vz >> 3;
    if (work->flags & 0x800) {
        target_set_weapon(t, 0, 2, work->damage, 0, &push);
    } else {
        target_set_weapon(t, 0, 1, work->damage, 0, &push);
    }
    return 0;
}

// prim_make, the primitive queued in its channel and shown in the current maps.
static __inline__ dg_prim *bullet_get_prim(int flags, int n, int chanl, SVECTOR *v, void *extra)
{
    dg_prim *prim;

    prim = prim_make(flags, n, chanl, v, extra);
    if (prim) {
        chanl_queue_prim(prim);
        prim->groups = GM_CurrentMap;
    }
    return prim;
}

// From 400 out of the muzzle, speed along it; the line traced; for kinds 1 and 2 a trail, texture 'bullet'.
int bullet_init(bullet_work *work, MATRIX *m, int kind, int range, int side)
{
    dg_prim *prim;
    dg_texture *tex;

    work->hit_kind = 0;
    work->map = GM_CurrentMap;
    work->m = *m;
    geom_set_matrix(m);
    geom_transform(&bullet_start, &work->pos, 1);
    bullet_move.vy = -work->speed;
    geom_rotate(&bullet_move, &work->step, 1);
    work->range = bullet_trace(work, m, range);
    work->travelled = 0;
    if (work->scale) {
        work->range = work->range * work->scale >> 12;
    }
    if (kind) {
        if (kind >= 0) {
            if (kind < 3) {
                prim = bullet_get_prim(18, 2, 0, work->verts, 0);
                work->prim = prim;
                if (!prim) {
                    return -1;
                }
                tex = text_get(name_code("bullet"));
                if (!tex) {
                    return -1;
                }
                bullet_init_polys((POLY_FT4 *)prim->packs[0], tex, kind);
                bullet_init_polys((POLY_FT4 *)prim->packs[1], tex, kind);
                bullet_fill_trail(work);
            }
        }
    }
    return 0;
}

// Level 5. As bullet_new with damage 64 and the line test given.
void *bullet_new_test(MATRIX *m, int side, int kind, int range, int test)
{
    bullet_work *work;
    SVECTOR v;

    work = actor_new(5, sizeof(bullet_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)bullet_act, (actor_routine)bullet_die, "bullet.c");
        v.vx = m->m[0][0];
        v.vy = m->m[1][0];
        v.vz = m->m[2][0];
        work->scale = vec_length(&v);
        work->width = 10;
        work->damage = 64;
        if (range == 2) {
            work->max = 100000;
            work->speed = 5000;
        } else if (range == 1) {
            work->max = 10000;
            work->speed = 5000;
        } else {
            work->max = 10000;
            work->speed = 750;
        }
        work->test = test;
        if (bullet_init(work, m, kind, range, side) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        if (bullet_init_target(work, side) < 0) {
            GV_DestroyActor(&work->head);
        }
        work->flags = 256;
        work->noise = range;
        work->trail_kind = kind;
        work->side = side;
    }
    return work;
}

// Level 5. Damage 64 (256 for the player's PSG1); range 2: 100,000 at 5,000 a frame, 1: 10,000 at 5,000,
// else 10,000 at 750.
void *bullet_new(MATRIX *m, int side, int kind, int range)
{
    bullet_work *work;
    SVECTOR v;

    work = actor_new(5, sizeof(bullet_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)bullet_act, (actor_routine)bullet_die, "bullet.c");
        v.vx = m->m[0][0];
        v.vy = m->m[1][0];
        v.vz = m->m[2][0];
        work->scale = vec_length(&v);
        work->width = 10;
        if (side == 1 && D_800B7534.weapon == 9) {
            work->damage = 256;
        } else {
            work->damage = 64;
        }
        if (range == 2) {
            work->max = 100000;
            work->speed = 5000;
        } else if (range == 1) {
            work->max = 10000;
            work->speed = 5000;
        } else {
            work->max = 10000;
            work->speed = 750;
        }
        work->test = 1;
        if (bullet_init(work, m, kind, range, side) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        if (bullet_init_target(work, side) < 0) {
            GV_DestroyActor(&work->head);
        }
        work->flags = 256;
        work->noise = range;
        work->trail_kind = kind;
        work->side = side;
    }
    return work;
}

// Level 5. Every value given; the muzzle's matrix turned by -1024 first; flags 1-0x20 pick a flash at the muzzle
// (anime.c's presets).
void *bullet_new_full(int flags, MATRIX *m, int side, int kind, int range, int width, int damage, int max, int speed)
{
    bullet_work *work;
    SVECTOR rot;
    MATRIX mm;

    work = actor_new(5, sizeof(bullet_work));
    if (!work) {
        return 0;
    }
    actor_set_routines(&work->head, (actor_routine)bullet_act, (actor_routine)bullet_die, "bullet.c");
    work->flags = flags;
    work->width = width / 2;
    work->damage = damage;
    work->max = max;
    work->speed = speed;
    geom_set_matrix(m);
    rot.vx = -1024;
    rot.vy = 0;
    rot.vz = 0;
    geom_turn(&rot);
    ReadRotMatrix(&mm);
    if (work->flags & 0x1000) {
        work->test = 0;
    } else {
        work->test = 1;
    }
    if (bullet_init(work, &mm, kind, range, side) < 0) {
        GV_DestroyActor(&work->head);
        return 0;
    }
    if (bullet_init_target(work, side) < 0) {
        GV_DestroyActor(&work->head);
    }
    work->noise = range;
    work->trail_kind = kind;
    work->side = side;
    if (work->flags & 1) {
        anime_muzzle_flash(m);
    } else if (work->flags & 2) {
        anime_muzzle_smoke(m, 0);
    } else if (work->flags & 4) {
        anime_muzzle_smoke(m, 1);
    } else if (work->flags & 8) {
        anime_socom_flash(m, m, 0);
    } else if (work->flags & 0x10) {
        anime_socom_flash(m, m, 1);
    } else if (work->flags & 0x20) {
        anime_long_flash(m);
    }
    bullet_count++;
    return work;
}

// bullet_new_full with flag 0x100 and the matrix turned by 1024 (which it turns back).
void *bullet_new_turned(MATRIX *m, int side, int kind, int range, int width, int damage, int max, int speed)
{
    SVECTOR rot;
    MATRIX mm;

    geom_set_matrix(m);
    rot.vx = 1024;
    rot.vy = 0;
    rot.vz = 0;
    geom_turn(&rot);
    ReadRotMatrix(&mm);
    return bullet_new_full(256, &mm, side, kind, range, width, damage, max, speed);
}

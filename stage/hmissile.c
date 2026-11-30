// REX's homing missiles (s17a, s17ar): model "rex_mis" with a smoke trail, steering towards a goal (the
// player's place, kept while chaff is out) until a wall or a target stops it, then a blast.
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "chanl.h"
#include "prim.h"
#include "object.h"
#include "target.h"
#include "control.h"
#include "map.h"
#include "light.h"
#include "geom.h"
#include "line.h"
#include "sound.h"
#include "approach.h"
#include "gvd.h"
#include "util.h"
#include "ptsprite.h"
#include "blast.h"
#include "stagegeom.h"

typedef struct {
    actor head;
    int map;
    gm_object obj;
    MATRIX light[2];
    MATRIX world;
    int speed;
    SVECTOR goal;                       // a quarter of the place it heads for
    SVECTOR turn;
    SVECTOR pos;
    SVECTOR step;
    int turn_rate;
    int phase;
    int frames;
    int dying;                          // -1 flying, else frames left
    int sound_timer;
    int side;
    target target;
    dg_prim *trail;
    dg_texture *trail_tex;
    int next;
    SVECTOR trail_pos[32];              // pad: the puff's size
    SVECTOR trail_vel[32];
    short puffs[32][2];                 // frames left, frame
} hmissile_work;

extern int GM_CurrentMap;
extern int GM_GameStatus;
extern SVECTOR gamed_player_pos;
extern SVECTOR hmissile_high;           // {15000, 32000, 24000}
extern SVECTOR hmissile_low;            // {-15000, 4000, -24000}: inside these, no wall or target tests
extern SVECTOR hmissile_forward;
extern SVECTOR hmissile_size;           // {1000, 1500, 1000}
extern int mg_laser_near;               // 45 while a missile is near the player; REX's code reads it
extern unsigned char hmissile_model[];  // "rex_mis"
extern char hmissile_file[];            // "hmissile.c"

void *windcrcl_new(MATRIX *world, int size);
void hmissile_trail_make(hmissile_work *work);
void hmissile_trail_step(hmissile_work *work, int emit);

// Each frame: the trail; a step, stopped by a wall (then a wind circle too) or a target into a blast; else turned
// towards the goal, 10 faster up to 500, its step 20 lower in y, and mg_laser_near set to 45 near the player.
void hmissile_act(hmissile_work *work)
{
    SVECTOR from;
    SVECTOR to;
    MATRIX m;
    map_record *map;
    MATRIX *sm;
    VECTOR *loc;
    VECTOR *sq;
    int hit;
    int len;
    int ay;
    int ax;
    int n;
    int dx;
    int dz;

    GM_CurrentMap = work->map;
    map = map_from_bits(work->map);
    hit = 0;
    if (work->dying == -1) {
        hmissile_trail_step(work, 1);
        from = work->pos;
        vec_add(&from, &work->step, &to);
        if (work->pos.vx < hmissile_high.vx && work->pos.vy < hmissile_high.vy && work->pos.vz < hmissile_high.vz &&
            hmissile_low.vx < work->pos.vx && hmissile_low.vy < work->pos.vy && hmissile_low.vz < work->pos.vz) {
            work->pos = to;
        } else if (line_test(map->hzd, &from, &to, 15, 8)) {
            line_hit_point(&work->pos);
            hit = 1;
        } else if (target_line_nearest(&from, &to, map->bits, &work->pos, work->side)) {
            hit = 2;
        } else {
            work->pos = to;
        }
        work->world.t[0] = work->pos.vx;
        work->world.t[1] = work->pos.vy;
        work->world.t[2] = work->pos.vz;
        geom_set_matrix(&work->world);
        object_act(&work->obj);
        if (hit) {
            blast_new(&work->world, blast_settings[3]);
            work->target.center = work->pos;
            GM_PushTarget(&work->target);
            work->obj.objs->flags |= 0x80;
            work->dying = 32;
            if (hit == 1) {
                m = prim_identity;
                m.t[0] = work->world.t[0];
                m.t[1] = work->world.t[1];
                m.t[2] = work->world.t[2];
                windcrcl_new(&m, 4000);
            }
        } else {
            DG_GetLightMatrix2(&work->pos, work->light);
            hmissile_forward.vz = work->speed + rsin(work->phase) * 50 / 4096;
            geom_rotate(&hmissile_forward, &work->step, 1);
            work->step.vy -= 20;
            work->speed = approach_step(work->speed, 500, 10);
            if (!(GM_GameStatus & 1)) {
                work->goal.vx = gamed_player_pos.vx >> 2;
                work->goal.vy = gamed_player_pos.vy >> 2;
                work->goal.vz = gamed_player_pos.vz >> 2;
            }
            sm = (MATRIX *)0x1F800020;
            loc = (VECTOR *)0x1F800000;
            sq = (VECTOR *)0x1F800010;
            *sm = work->world;
            sm->t[0] >>= 2;
            sm->t[1] >>= 2;
            sm->t[2] >>= 2;
            stagegeom_to_local(sm, &work->goal, loc);
            Square0(loc, sq);
            len = SquareRoot0(sq->vx + sq->vz);
            ay = ratan2(loc->vx, loc->vz) & 0xFFF;
            if (ay >= 2048) {
                ay -= 4096;
            }
            ax = ratan2(-loc->vy, len) & 0xFFF;
            if (ax >= 2048) {
                ax -= 4096;
            }
            work->turn.vy = approach_step(work->turn.vy, ay, work->turn_rate);
            work->turn.vx = approach_step(work->turn.vx, ax, work->turn_rate);
            RotMatrixYXZ_gte(&work->turn, sm);
            MulMatrix(&work->world, sm);
            work->turn.vx = 0;
            work->turn.vy = 0;
            n = work->frames++;
            if (n >= 10) {
                if (n < 40) {
                    work->turn_rate = approach_step(work->turn_rate, 25, 4);
                } else {
                    work->turn_rate = approach_step(work->turn_rate, 0, 1);
                }
            }
            if (++work->sound_timer > 0) {
                work->sound_timer = -90000;
            }
            if (work->sound_timer == 0) {
                sound_play_kind(&work->pos, 187, 1);
            }
            work->phase += 50;
            dx = gamed_player_pos.vx - work->pos.vx;
            dz = gamed_player_pos.vz - work->pos.vz;
            if (abs(dx) < 12000 && abs(dz) < 12000) {
                mg_laser_near = 45;
            }
        }
    } else {
        hmissile_trail_step(work, 0);
        if (work->dying == 0) {
            GV_DestroyActor(&work->head);
        } else {
            work->dying--;
        }
    }
}

void hmissile_die(hmissile_work *work)
{
    dg_prim *prim;

    GM_FreeObject(&work->obj);
    prim = work->trail;
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
}

// From m (turned a little at random) towards goal; targets of side are not hit.
int hmissile_init(hmissile_work *work, MATRIX *m, SVECTOR *goal, int side)
{
    SVECTOR rot;
    MATRIX turn;

    object_init(&work->obj, name_code(hmissile_model), 877, 0);
    GM_ConfigObjectLight(&work->obj, work->light);
    work->obj.objs->parts[0].ot_offset = -500;
    rot.vx = rand_around(64);
    rot.vy = rand_around(64);
    rot.vz = rand_around(64);
    RotMatrix_gte(&rot, &turn);
    MulMatrix0(m, &turn, &work->world);
    work->pos.vx = work->world.t[0] = m->t[0];
    work->pos.vy = work->world.t[1] = m->t[1];
    work->pos.vz = work->world.t[2] = m->t[2];
    work->goal.vx = goal->vx >> 2;
    work->goal.vy = goal->vy >> 2;
    work->goal.vz = goal->vz >> 2;
    target_set(&work->target, 8, 1, &hmissile_size);
    work->map = GM_CurrentMap;
    work->speed = rand_below(64) + 40;
    work->turn.vz = 180;
    work->turn_rate = 10;
    work->phase = rand_below(1024);
    work->sound_timer = -15;
    work->side = side;
    sound_play_kind(&work->pos, 186, 1);
    hmissile_trail_make(work);
    work->dying = -1;
    return 0;
}

// A homing missile from m towards goal (REX's).
void *hmissile_new(MATRIX *m, SVECTOR *goal, int side)
{
    hmissile_work *work;

    work = actor_new(5, sizeof(hmissile_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)hmissile_act, (actor_routine)hmissile_die, hmissile_file);
        if (hmissile_init(work, m, goal, side) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}

// n see-through (adding a quarter) packets of the texture's first frame of 4 by 4, black.
void hmissile_set_packs(POLY_FT4 *p, dg_texture *tex, int n)
{
    int u, v, w, h;

    while (n--) {
        setPolyFT4(p);
        setSemiTrans(p, 1);
        w = tex->w;
        u = tex->u;
        p->u0 = p->u2 = u;
        p->u1 = p->u3 = u + (w + 1) / 4 - 1;
        h = tex->h;
        v = tex->v;
        p->v0 = p->v1 = v;
        p->v2 = p->v3 = v + (h + 1) / 4 - 1;
        p->tpage = tex->tpage;
        p->clut = tex->clut;
        p->tpage = (p->tpage & ~0x60) | 0x60;
        setRGB0(p, 0, 0, 0);
        p++;
    }
}

void hmissile_trail_make(hmissile_work *work)
{
    dg_texture *tex;
    dg_prim *prim;

    tex = text_get(0x512D);
    work->trail_tex = tex;
    prim = ptsprite_new(32, work->trail_pos);
    work->trail = prim;
    hmissile_set_packs((POLY_FT4 *)prim->packs[0], tex, 32);
    hmissile_set_packs((POLY_FT4 *)prim->packs[1], tex, 32);
    prim->world = prim_identity;
}

// The puffs (frames of 8 by 4, 30 in turn, as bright as 8 x their frames left) grow by 25 a frame and drift;
// while emit is set, a new one each frame at the missile, size 200, drifting at random.
void hmissile_trail_step(hmissile_work *work, int emit)
{
    POLY_FT4 *p;
    SVECTOR *pos;
    SVECTOR *vel;
    short *f;
    int col;
    int row;
    int w;
    int h;
    int u;
    int v;
    int c;
    int i;

    f = work->puffs[0];
    pos = work->trail_pos;
    vel = work->trail_vel;
    p = (POLY_FT4 *)work->trail->packs[gv_buffer];
    for (i = 32; i > 0; i--) {
        if (f[0] != 0) {
            pos->pad += 25;
            pos->vx += vel->vx;
            pos->vy += vel->vy;
            pos->vz += vel->vz;
            col = f[1] & 7;
            row = f[1] / 8;
            w = work->trail_tex->w + 1;
            u = work->trail_tex->u;
            p->u0 = p->u2 = u + w * col / 8;
            p->u1 = p->u3 = u + w * (col + 1) / 8 - 1;
            h = work->trail_tex->h + 1;
            v = work->trail_tex->v;
            p->v0 = p->v1 = v + h * row / 4;
            p->v2 = p->v3 = v + h * (row + 1) / 4 - 1;
            if (++f[1] >= 30) {
                f[1] = 0;
            }
            c = f[0] * 8;
            setRGB0(p, c, c, c);
            f[0]--;
        } else {
            pos->pad = 0;
            setRGB0(p, 0, 0, 0);
        }
        pos++;
        vel++;
        f += 2;
        p++;
    }
    if (emit) {
        work->puffs[work->next][0] = 31;
        work->puffs[work->next][1] = rand_below(16);
        work->trail_pos[work->next] = work->pos;
        work->trail_pos[work->next].pad = 200;
        work->trail_vel[work->next].vx = rand_around(16);
        work->trail_vel[work->next].vy = rand_around(16);
        work->trail_vel[work->next].vz = rand_around(16);
        work->next = (work->next + 1) & 31;
    }
}

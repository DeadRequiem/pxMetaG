// Revolver Ocelot (s04b, s04br, s04c; "OCELOT" on his bar, model rev_gun, motion revolver): he walks a ring round
// the room's middle by its corners, keeping from the player, and shoots six-round loads, straight or off the walls.
#include "sdk.h"
#include "actor.h"
#include "pad.h"
#include "dg.h"
#include "control.h"
#include "object.h"
#include "motion.h"
#include "target.h"
#include "homing.h"
#include "geom.h"
#include "line.h"
#include "light.h"
#include "camera.h"
#include "gamed.h"
#include "blood.h"
#include "anime.h"
#include "sound.h"
#include "strctrl.h"
#include "gcl.h"
#include "menuman.h"
#include "approach.h"
#include "util.h"
#include "stageutil.h"
#include "voicesys.h"
#include "mark.h"

typedef struct {
    int state;                          // 0 watch, 1 move, 2 fire, 3 reload, 4 dead, 5 talk, 6 wait
    int step;
    int said;                           // the first wall shot's voice played
    int aim;                            // frames the player has been in view; -60 after a wall shot
    int f10;
    int f14;
    int moving;                         // fired while walking
    int f1C;
} revolver_think;

typedef struct {
    SVECTOR wp;                         // the corner walked to (vx, vz)
    int at;                             // its octant
    int to;                             // the octant aimed for
    int walked;                         // frames walking without a reload
} revolver_route_state;

typedef struct {
    unsigned char action;
    unsigned char frame;
    unsigned char se;
    unsigned char pad;
} revolver_step;

typedef struct revolver_work {
    actor head;
    pad_state *pad;
    control ctrl;
    gm_object_full body;
    motion_ctrl m;
    motion_joint a_joints[18];
    motion_joint b_joints[18];
    SVECTOR rots[17];
    SVECTOR adjust[17];
    SVECTOR mouth;                      // talk_mouth's
    MATRIX light[2];
    target *target;
    homing_target *homing;
    menu_bar look;
    int shown;                          // the bar's drawn value, moving to now
    int now;                            // life x 1024 / life_max
    int bar_wait;                       // frames before shown moves
    dg_texture *tex[3];                 // the rounds: empty, loading, loaded
    SVECTOR last_pos;                   // where he steps back to after a shot
    int fire_time;
    int rounds;
    int loaded;                         // rounds in so far in a reload
    int smoke;                          // frames of muzzle smoke
    int reloading;
    int last_frame;
    int walking;
    int walk_done;
    int turn;                           // to turn half round before walking
    int hit;
    int chase;
    int stunned;                        // frames
    int here;                           // the octant he walked to last
    int aim_oct;
    int f8A8;
    int blink;                          // frames, after a hit
    MATRIX gun;                         // part 5's
    int adjust_y;                       // the head's turns to aim at
    int adjust_x;
    void *shadow;
    int f8DC;
    int proc;                           // 'e': run at his death
    int f8E4;
    int f8E8;
    int talked_out;
    int reloads;
    int f8F4;
    int stream_on;
    revolver_think think;
    SVECTOR image;                      // the player mirrored in the walls listed
    int walls[4];
    SVECTOR to_image;
    int n_walls;
    revolver_route_state route;
    void (*calls[3])(struct revolver_work *work); // all revolver_nothing
    int life_max;                       // 'h' (1024)
    int near;                           // closer than this he moves off (4000)
    int far;                            // closer than this he moves off while reloading (3000)
    int f96C;
    int f970;
    int f974;
} revolver_work;

extern SVECTOR zero_vector;
extern SVECTOR gamed_player_pos;        // gamed.c's
extern int gamed_over_state;            // gamed.c's
extern int GM_GameStatus;
extern int revbullt_ended;              // revbullt.c's
int GM_ConfigMotionControl(gm_object *obj, motion_ctrl *m, int name, motion_joint *a_joints, motion_joint *b_joints,
                           control *ctrl, SVECTOR *rots);
int GM_ConfigMotionAdjust(gm_object *obj, SVECTOR *adjust);
void talk_mouth(int name, SVECTOR *rot);
void *shadow_new(control *ctrl, gm_object *body, SVECTOR parts);
void *revbullt_new(MATRIX *m, int ricochets);
// In each stage's data:
extern char revolver_bar_name[];                // "OCELOT"
extern short revolver_corners[8][2];            // x, z of a place in each octant
extern SVECTOR revolver_muzzle;                 // 20, 0, 60
extern SVECTOR revolver_gun_line[2];            // 0, 0, 60 to 0, -15000, 60
extern MATRIX revolver_gun_matrix;              // the gun's frame in the body's
extern SVECTOR revolver_blood_offset;           // 0, 0, 100
extern SVECTOR revolver_blood_turn;             // -1024, 0, 0
extern short revolver_walls[8][2];              // by octant, the two walls a shot off two walls may use
extern short revolver_wall[8];                  // by octant, its wall: 3, 1, 1, 2, 2, 0, 0, 3
extern short revolver_across[8];                // by octant, the one across a wall: 5, 4, 7, 6, 1, 0, 3, 2
// Three pairs of route tables: by the player's octant, the octant to go to (the second for the player's side).
extern short revolver_route_0a[8];
extern short revolver_route_0b[8];
extern short revolver_route_1a[8];
extern short revolver_route_1b[8];
extern short revolver_route_2a[8];
extern short revolver_route_2b[8];
extern short revolver_views[8];                 // by octant, the octants in view (bits)
extern revolver_step revolver_steps_2[4];       // footsteps on floor kind 2
extern revolver_step revolver_steps_other[4];   // and on the rest
extern SVECTOR revolver_size;                   // 400, 900, 400
extern unsigned char revolver_model[];          // "rev_gun"
extern unsigned char revolver_motion[];         // "revolver"
extern char revolver_file[];                    // "revolver.c"
extern short *revolver_route;                   // the route table last chosen
extern revolver_work *revolver_self;
extern SVECTOR revolver_player;                 // the player's place, each frame

void revolver_rounds(revolver_work *work);

// A voice (sound se) unless the stream's status is 2.
void revolver_say(int se)
{
    if (strctrl_status() != 2) {
        sound_play_with(0, 63, se);
    }
}

void revolver_nothing(revolver_work *work)
{
}

// Turned half round at once, with override action 14 on all parts.
void revolver_turn_round(revolver_work *work)
{
    if (work->body.head.override != 14) {
        work->walking = 1;
        work->body.head.m_ctrl->b.joints[1].rot.vy += 2048;
        work->ctrl.rot.vy += 2048;
        GM_ConfigObjectOverride(&work->body.head, 14, 0, 4, -1);
        work->body.head.m_ctrl->b.action = 3;
        work->m.a.repeat = 0;
    }
}

void revolver_walk_start(revolver_work *work)
{
    int mask;

    if (work->turn) {
        work->turn = 0;
        revolver_turn_round(work);
    } else if (!work->walking) {
        mask = -1;
        work->walking = 1;
        if (work->reloading) {
            mask = 0x1F801;
        }
        GM_ConfigObjectOverride(&work->body.head, 3, 0, 4, mask);
    }
}

void revolver_walk_stop(revolver_work *work)
{
    work->walking = 0;
    GM_ConfigObjectOverride(&work->body.head, 3, 0, 4, 0);
    work->m.b.repeat = 0;
    if (!work->reloading) {
        GM_ConfigObjectAction(&work->body.head, 0, 0, 4);
    }
}

void revolver_hit_pose(revolver_work *work)
{
    if (work->body.head.override != 9) {
        GM_ConfigObjectOverride(&work->body.head, 9, 0, 4, -1);
    }
    work->m.a.repeat = 0;
}

void revolver_hit_end(revolver_work *work)
{
    if (work->walking) {
        GM_ConfigObjectOverride(&work->body.head, 3, 0, 4, 0x1F801);
    } else {
        GM_ConfigObjectOverride(&work->body.head, 3, 0, 4, 0);
    }
    if (work->reloading) {
        work->m.a.repeat = 1;
    } else {
        GM_ConfigObjectAction(&work->body.head, 0, 0, 4);
    }
}

void revolver_stun_pose(revolver_work *work)
{
    if (work->body.head.override != 13) {
        GM_ConfigObjectOverride(&work->body.head, 13, 0, 4, -1);
    }
    work->m.a.repeat = 0;
}

void revolver_stun_end(revolver_work *work)
{
    if (work->walking) {
        GM_ConfigObjectOverride(&work->body.head, 3, 0, 4, 0x1F801);
    } else {
        GM_ConfigObjectOverride(&work->body.head, 3, 0, 4, 0);
    }
    if (work->reloading) {
        work->m.a.repeat = 1;
    } else {
        GM_ConfigObjectAction(&work->body.head, 0, 0, 4);
    }
}

void revolver_stand(revolver_work *work)
{
    GM_ConfigObjectAction(&work->body.head, 0, 0, 4);
}

void revolver_reload_start(revolver_work *work)
{
    work->reloading = 1;
    work->last_frame = 0;
    GM_ConfigObjectAction(&work->body.head, 8, 0, 4);
    if (work->walking) {
        work->m.a.mask = 0x1F801;
        work->m.b.mask = ~0x1F801;
    }
}

void revolver_reload_end(revolver_work *work)
{
    work->reloading = 0;
    GM_ConfigObjectAction(&work->body.head, 0, 0, 4);
    if (work->walking) {
        work->m.a.mask = -1;
        work->m.b.mask = 0;
    }
}

// The mouth moved with the voice; the head turned towards adjust_y and adjust_x.
void revolver_look(revolver_work *work)
{
    int x;

    talk_mouth(work->ctrl.name, &work->mouth);
    work->adjust[1].vy = approach_angle_quarter(work->adjust[1].vy, work->adjust_y);
    x = approach_angle_quarter(work->adjust[2].vx, work->adjust_x);
    work->adjust[2].vx = x;
    work->adjust[8].vx = x;
    work->adjust[7].vx = work->mouth.vx + x;
    GM_ConfigMotionAdjust(&work->body.head, work->adjust);
}

void revolver_blood(revolver_work *work, int part, int mode)
{
    MATRIX m;

    geom_set_matrix(&work->body.head.objs->parts[part].world);
    geom_move(&revolver_blood_offset);
    geom_turn(&revolver_blood_turn);
    ReadRotMatrix(&m);
    blood_new(&m, mode);
}

void revolver_hit(revolver_work *work)
{
    target *t;
    int life;

    t = work->target;
    if (t->damaged & 4) {
        t->damaged &= ~4;
        work->hit = 1;
        voicesys_stop_playing();
        switch (t->hit_kind) {
        case 3:
            t->life -= 1;
            sound_play_at(&work->ctrl.pos, 52);
            break;
        case 4:
            t->life -= 3;
            sound_play_at(&work->ctrl.pos, 53);
            break;
        case 2:
            if (t->f44 == 6) {
                life = work->now * work->life_max / 1024;
                life -= (life - t->life) * 2 / 3;
                t->life = life;
            }
        default:
            revolver_blood(work, 2, 0);
            break;
        }
        if (gamed_over_state && work->target->life <= 0) {
            work->target->life = 1;
        }
        life = work->target->life;
        work->now = (life << 10) / work->life_max;
        if (life > 0) {
            revolver_hit_pose(work);
            work->target->class &= ~0x14;
            sound_play_at(0, 137);
        } else {
            work->think.state = 4;
            work->think.step = 0;
            revolver_hit_pose(work);
            work->now = 0;
            sound_play_at(0, 136);
        }
        work->last_pos = work->ctrl.pos;
    }
}

// Whether the gun, turned to dir, has a clear line to the player (no wall nearer).
int revolver_clear_shot(revolver_work *work, int dir)
{
    SVECTOR v[2];
    SVECTOR rot;
    MATRIX m;
    int d;

    rot.vy = dir;
    rot.vz = 0;
    rot.vx = 0;
    geom_place(&work->ctrl.pos, &rot);
    ReadRotMatrix(&m);
    CompMatrix(&m, &revolver_gun_matrix, &m);
    geom_set_matrix(&m);
    geom_transform(revolver_gun_line, v, 2);
    line_test(work->ctrl.map->hzd, &v[0], &v[1], 15, 0);
    line_hit_point(&v[1]);
    vec_sub(&revolver_player, &v[0], &rot);
    d = vec_length(&rot);
    vec_sub(&v[1], &v[0], &v[0]);
    return vec_length(&v[0]) >= d;
}

// The eighth of the room (0 to 7) a place is in, round its centre (-2500, 6000).
int revolver_octant(int x, int z)
{
    int ax, az, c, t;

    x += 2500;
    z -= 6000;
    ax = abs(x);
    az = abs(z);
    t = az < ax;
    c = t ^ 1;
    if (x > 0) {
        if (z > 0) {
            return 1 - c;
        }
        return c | 2;
    }
    if (z > 0) {
        return c | 6;
    }
    return 5 - c;
}

int revolver_player_octant(revolver_work *work)
{
    return revolver_octant(gamed_player_pos.vx, gamed_player_pos.vz);
}

// The walls a shot off the player's image goes by, from the player's octant to the target's.
void revolver_bounces(revolver_work *work, int two)
{
    int to, from, a, b, c;

    to = work->aim_oct;
    from = work->here;
    work->n_walls = 0;
    b = revolver_wall[to];
    a = revolver_across[from];
    if (to == a) {
        work->n_walls = 1;
        work->walls[0] = b;
        return;
    }
    c = revolver_walls[from][0];
    if (b == c) {
        c = revolver_walls[from][1];
    }
    if (!two) {
        work->n_walls = 1;
        work->walls[0] = c;
    } else {
        work->n_walls = 2;
        work->walls[0] = b;
        work->walls[1] = c;
    }
}

// v mirrored in wall k: x = -7500 or 2500, z = 1000 or 11000.
void revolver_mirror(SVECTOR *v, int k)
{
    switch (k) {
    case 0:
        v->vx = -15000 - v->vx;
        break;
    case 1:
        v->vx = 5000 - v->vx;
        break;
    case 2:
        v->vz = 2000 - v->vz;
        break;
    case 3:
        v->vz = 22000 - v->vz;
        break;
    }
}

// The way to the player's image in the walls listed.
int revolver_aim(revolver_work *work)
{
    SVECTOR *image;
    SVECTOR *to;
    int *k;
    int n;

    work->image = revolver_player;
    k = work->walls;
    image = &work->image;
    to = &work->to_image;
    for (n = work->n_walls; n > 0; n--) {
        revolver_mirror(image, *k++);
    }
    vec_sub(image, &work->ctrl.pos, to);
    return ratan2(to->vx, to->vz) & 0xFFF;
}

// The next octant from from towards to, round the side away from the player.
int revolver_next_octant(int from, int to)
{
    int d;

    d = (revolver_octant(gamed_player_pos.vx, gamed_player_pos.vz) - from) & 7;
    if (d < 2 || d > 5) {
        if (d < 4) {
            return (from - 1) & 7;
        }
        return (from + 1) & 7;
    }
    if (((to - from) & 7) < 4) {
        return (from + 1) & 7;
    }
    return (from - 1) & 7;
}

int revolver_go_to(revolver_work *work, int to)
{
    revolver_route_state *r;
    int from;
    int next;
    int dx, dz, d1, d2;
    int a, b, d;

    from = work->here;
    if (from == to) {
        return -1;
    }
    work->route.walked = 0;
    work->route.to = to;
    next = revolver_next_octant(from, to);
    r = &work->route;
    if ((from >> 1) != (next >> 1)) {
        work->route.at = next;
    } else {
        dx = revolver_corners[from][0] - work->ctrl.pos.vx;
        dz = revolver_corners[from][1] - work->ctrl.pos.vz;
        work->ctrl.turn.vy = ratan2(dx, dz) & 0xFFF;
        d1 = SquareRoot0(dx * dx + dz * dz);
        d2 = SquareRoot0((revolver_corners[from][0] - work->ctrl.pos.vx) *
                             (revolver_corners[from][0] - work->ctrl.pos.vx) +
                         (revolver_corners[from][1] - work->ctrl.pos.vz) *
                             (revolver_corners[from][1] - work->ctrl.pos.vz));
        if (d1 < 1000 || d2 < 1800) {
            work->route.at = next;
        } else {
            work->route.at = from;
        }
    }
    r->wp.vx = revolver_corners[r->at][0];
    r->wp.vz = revolver_corners[r->at][1];
    work->ctrl.turn.vy = ratan2(r->wp.vx - work->ctrl.pos.vx, r->wp.vz - work->ctrl.pos.vz) & 0xFFF;
    work->ctrl.interp = 1;
    a = work->ctrl.rot.vy & 0xFFF;
    b = work->ctrl.turn.vy & 0xFFF;
    d = a - b;
    if (d < 0) {
        d = b - a;
    }
    if (d >= 1537 && d < 2560) {
        work->turn = 1;
    }
    return 0;
}

// A step of the walk round the corners: at a corner (within 300), on to the next towards the route table's corner
// for the player's octant, or -1 there (or with walk_done set).
int revolver_walk_step(revolver_work *work)
{
    revolver_route_state *r;
    control *ctrl;
    int dx, dz, t, at, a, b, d;

    if (work->walk_done) {
        return -1;
    }
    dx = work->route.wp.vx - work->ctrl.pos.vx;
    dz = work->route.wp.vz - work->ctrl.pos.vz;
    r = &work->route;
    ctrl = &work->ctrl;
    if (SquareRoot0(dx * dx + dz * dz) < 300) {
        t = revolver_route[revolver_octant(gamed_player_pos.vx, gamed_player_pos.vz)];
        work->route.to = t;
        at = work->route.at;
        if (t == at) {
            work->last_pos.vx = revolver_corners[at][0];
            work->last_pos.vz = revolver_corners[at][1];
            return -1;
        }
        at = revolver_next_octant(at, t);
        work->route.at = at;
        work->route.wp.vx = revolver_corners[at][0];
        work->route.wp.vz = revolver_corners[at][1];
        dx = work->route.wp.vx - work->ctrl.pos.vx;
        dz = work->route.wp.vz - work->ctrl.pos.vz;
    }
    ctrl->turn.vy = ratan2(dx, dz) & 0xFFF;
    if (SquareRoot0(dx * dx + dz * dz) < 1000) {
        ctrl->rot.vy = approach_half(ctrl->rot.vy, ctrl->turn.vy);
    } else {
        a = ctrl->rot.vy & 0xFFF;
        b = ctrl->turn.vy & 0xFFF;
        d = a - b;
        if (d < 0) {
            d = b - a;
        }
        if (d >= 1537 && d < 2560) {
            work->turn = 1;
            revolver_walk_start(work);
        }
    }
    if (!work->reloading) {
        r->walked++;
    } else {
        r->walked = 0;
    }
    return 0;
}

// A route from where he stands by table a (for the player's octant), or by b when a's corner lies on the player's
// side; -1 when he is there already.
int revolver_set_route(revolver_work *work, short *a, short *b)
{
    int here, oct, t;
    int side;
    int ahead;

    here = revolver_octant(work->ctrl.pos.vx, work->ctrl.pos.vz);
    oct = revolver_octant(gamed_player_pos.vx, gamed_player_pos.vz);
    t = a[oct];
    revolver_route = a;
    ahead = ((oct - here) & 7) < 4;
    side = ahead ^ 1;
    if (t == here) {
        work->last_pos.vx = revolver_corners[t][0];
        work->last_pos.vz = revolver_corners[t][1];
        return -1;
    }
    if (((t - here) & 7) < 4) {
        if (side == 0) {
            t = b[oct];
            revolver_route = b;
        }
    } else if (side == 1) {
        t = b[oct];
        revolver_route = b;
    }
    work->here = here;
    return revolver_go_to(work, t);
}

int revolver_route_0(revolver_work *work)
{
    return revolver_set_route(work, revolver_route_0a, revolver_route_0b);
}

int revolver_route_1(revolver_work *work)
{
    return revolver_set_route(work, revolver_route_1a, revolver_route_1b);
}

int revolver_route_2(revolver_work *work)
{
    return revolver_set_route(work, revolver_route_2a, revolver_route_2b);
}

// -1 if the player's octant is in view from his.
int revolver_in_view(revolver_work *work)
{
    int here;

    here = revolver_octant(work->ctrl.pos.vx, work->ctrl.pos.vz);
    return -((revolver_views[here] >> revolver_octant(gamed_player_pos.vx, gamed_player_pos.vz)) & 1);
}

void revolver_think_set(revolver_think *th, int state)
{
    th->state = state;
    th->step = 0;
}

// State 0: with no rounds left, reload (state 3); too near or out of view, move (state 1); in view 5 frames, fire
// (state 2), straight if the way is clear, else off the walls (the first time only his voice: state 5).
void revolver_state_watch(revolver_work *work, revolver_think *th)
{
    SVECTOR d;
    int dir;
    int aim;
    int t;

    vec_sub(&revolver_player, &work->ctrl.pos, &d);
    if (gamed_over_state) {
        work->ctrl.turn.vy = ratan2(d.vx, d.vz);
        revolver_stand(work);
        return;
    }
    if (work->rounds <= 0) {
        revolver_think_set(th, 3);
        revolver_reload_start(work);
        if (work->talked_out == 0 && work->reloads < 3) {
            if (!work->stream_on) {
                voicesys_go();
                work->stream_on = 1;
            }
        } else {
            revolver_say(132);
        }
        return;
    }
    if (vec_length(&d) > work->near) {
        if (revolver_in_view(work)) {
            th->aim++;
            dir = work->ctrl.turn.vy = ratan2(d.vx, d.vz);
            if (revolver_clear_shot(work, dir)) {
                if (th->aim < 0) {
                    th->aim = 0;
                }
                if (th->aim < 5) {
                    return;
                }
                aim = dir;
                th->aim = 0;
                work->n_walls = 0;
                work->to_image = d;
            } else {
                if (th->aim < 5) {
                    return;
                }
                th->aim = -60;
                if (th->said == 0) {
                    work->n_walls = 0;
                    work->to_image = d;
                    th->said++;
                    voicesys_play_run(8, 1);
                    revolver_think_set(th, 5);
                    return;
                }
                work->aim_oct = revolver_player_octant(work);
                revolver_bounces(work, 1);
                aim = revolver_aim(work);
                if (rand_below(32) < 8) {
                    revolver_say(130);
                }
            }
            revolver_think_set(th, 2);
            work->ctrl.interp = 1;
            work->fire_time = 0;
            work->ctrl.turn.vy = dir;
            work->adjust_y = aim - dir;
            GM_ConfigObjectAction(&work->body.head, 6, 0, 4);
            work->adjust_x = -ratan2(work->to_image.vy,
                                     SquareRoot0(work->to_image.vx * work->to_image.vx +
                                                 work->to_image.vz * work->to_image.vz));
            return;
        }
        t = revolver_route_0(work);
    } else {
        t = revolver_route_0(work);
        revolver_say(131);
    }
    revolver_think_set(th, 1);
    if (t == 0) {
        revolver_walk_start(work);
    }
}

// State 1: walking the route; after 90 frames without a reload he stops to shoot when the way is clear (state 2),
// or reloads (state 3); at the route's end, moves off again if the player is within 3000, else stands (state 0).
void revolver_state_move(revolver_work *work, revolver_think *th)
{
    SVECTOR d;
    int dir;
    int len;
    int t;

    vec_sub(&revolver_player, &work->ctrl.pos, &d);
    len = vec_length(&d);
    if (work->route.walked >= 91) {
        work->chase = 1;
        work->last_pos = work->ctrl.pos;
    }
    if (work->chase) {
        dir = ratan2(d.vx, d.vz);
        if (revolver_clear_shot(work, dir) && work->rounds > 0) {
            work->here = work->route.to;
            revolver_walk_stop(work);
            work->walk_done = 0;
            work->n_walls = 0;
            work->to_image = d;
            revolver_think_set(th, 2);
            work->fire_time = 0;
            th->aim = 0;
            work->ctrl.turn.vy = dir;
            work->ctrl.interp = 1;
            work->adjust_y = 0;
            GM_ConfigObjectAction(&work->body.head, 6, 0, 4);
            th->moving = 1;
            work->adjust_x = -ratan2(work->to_image.vy,
                                     SquareRoot0(work->to_image.vx * work->to_image.vx +
                                                 work->to_image.vz * work->to_image.vz));
            return;
        }
        if (work->rounds <= 0) {
            revolver_think_set(th, 3);
            revolver_reload_start(work);
            if (!revolver_route_2(work)) {
                revolver_walk_start(work);
            }
            if (work->talked_out == 0 && work->reloads < 3) {
                if (!work->stream_on) {
                    voicesys_go();
                    work->stream_on = 1;
                }
            } else {
                rand_below(32);
            }
            return;
        }
        if (!revolver_route_0(work)) {
            revolver_walk_start(work);
        }
    }
    t = revolver_walk_step(work);
    work->walk_done |= t;
    if (work->walk_done) {
        if (len < 3000) {
            if (!revolver_route_1(work)) {
                revolver_walk_start(work);
            }
            return;
        }
        revolver_think_set(th, 0);
        work->here = work->route.to;
        revolver_walk_stop(work);
        work->walk_done = 0;
    }
}

// State 2: aimed (action 6); 10 frames on, the gun is raised, then one shot (revbullt.c's, off n_walls walls) with
// a flash and smoke; he steps back to his place and, the action done, stands (state 0) or walks on (state 1).
void revolver_state_fire(revolver_work *work, revolver_think *th)
{
    SVECTOR d;
    MATRIX m;
    int len;
    int dir;
    int step;
    int a;

    vec_sub(&revolver_player, &work->ctrl.pos, &d);
    len = SquareRoot0(d.vx * d.vx + d.vz * d.vz);
    dir = ratan2(d.vx, d.vz);
    if (work->chase) {
        if (len < 4000 || !revolver_clear_shot(work, dir) || work->rounds <= 0) {
            if (revolver_route_2(work) == 0) {
                revolver_walk_start(work);
                revolver_think_set(th, 1);
            } else {
                revolver_think_set(th, 0);
                revolver_stand(work);
                work->adjust_y = 0;
                work->adjust_x = 0;
            }
            return;
        }
        work->n_walls = 0;
        work->to_image = d;
        revolver_think_set(th, 2);
        work->fire_time = 0;
        th->aim = 0;
        work->ctrl.turn.vy = dir;
        work->ctrl.interp = 1;
        work->adjust_y = 0;
        GM_ConfigObjectAction(&work->body.head, 6, 0, 4);
        work->adjust_x = -ratan2(work->to_image.vy, len);
    }
    work->fire_time++;
    step = th->step;
    switch (step) {
    case 0:
        if (th->moving) {
            work->ctrl.turn.vy = ratan2(d.vx, d.vz);
        }
        if (work->fire_time == 10) {
            a = work->adjust_x;
            work->adjust[2].vx = a;
            work->adjust[7].vx = a;
            work->adjust[8].vx = a;
            work->adjust[1].vy = work->adjust_y;
            GM_ConfigObjectAction(&work->body.head, 6, 0, 1);
            th->step = 1;
        }
        break;
    case 1:
        work->rounds--;
        work->gun = work->body.head.objs->parts[5].world;
        geom_set_matrix(&work->gun);
        geom_move(&revolver_muzzle);
        ReadRotMatrix(&m);
        revbullt_new(&m, work->n_walls);
        sound_play_at_vol(&work->ctrl.pos, 178, 63);
        anime_flash_column(&m);
        anime_cigarette_smoke(&work->ctrl.pos);
        work->smoke = 1;
        th->step = 2;
        break;
    case 2:
        work->ctrl.pos.vx = approach_eighth(work->ctrl.pos.vx, work->last_pos.vx);
        work->ctrl.pos.vz = approach_eighth(work->ctrl.pos.vz, work->last_pos.vz);
        if (work->body.head.action_state) {
            if (!th->moving) {
                revolver_think_set(th, 0);
                revolver_stand(work);
                work->adjust_y = 0;
                work->adjust_x = 0;
            } else {
                revolver_think_set(th, 1);
                if (!revolver_route_2(work)) {
                    revolver_walk_start(work);
                }
                th->moving = 0;
            }
        }
        break;
    }
}

// State 3: the reload (action 8), its sounds by the motion's frame: a round in (179) six times, all six in at frame
// 220. He may walk on meanwhile, or move off from a player within 3000.
void revolver_state_reload(revolver_work *work, revolver_think *th)
{
    SVECTOR d;
    int frame;
    int se;
    int t;

    vec_sub(&gamed_player_pos, &work->ctrl.pos, &d);
    if (work->chase) {
        if (work->rounds == 6) {
            revolver_reload_end(work);
            if (work->walking) {
                t = revolver_walk_step(work);
                work->walk_done |= t;
                if (!work->walk_done) {
                    revolver_think_set(th, 1);
                    return;
                }
                work->here = work->route.to;
                revolver_walk_stop(work);
                work->walk_done = 0;
            }
            revolver_think_set(th, 0);
            return;
        }
        if (!revolver_route_2(work)) {
            revolver_walk_start(work);
        }
    }
    if (work->walking) {
        t = revolver_walk_step(work);
        work->walk_done |= t;
        if (work->walk_done) {
            work->here = work->route.to;
            revolver_walk_stop(work);
            work->walk_done = 0;
        }
    } else if (vec_length(&d) < work->far) {
        if (!revolver_route_2(work)) {
            mark_show(&work->body.head.objs->parts[6].world, 0);
            revolver_walk_start(work);
        }
    }
    if (work->body.head.action_state) {
        revolver_reload_end(work);
        if (work->walking) {
            t = revolver_walk_step(work);
            work->walk_done |= t;
            if (!work->walk_done) {
                revolver_think_set(th, 1);
                return;
            }
            work->here = work->route.to;
            revolver_walk_stop(work);
            work->walk_done = 0;
        }
        revolver_think_set(th, 0);
        return;
    }
    frame = work->m.a.frame;
    if (work->last_frame != frame) {
        if (frame == 17 || frame == 30 || frame == 43 || frame == 56 || frame == 69 || frame == 82) {
            se = 181;
        } else if (frame == 32 || frame == 58 || frame == 84) {
            se = 183;
        } else if (frame == 120 || frame == 134 || frame == 148 || frame == 162 || frame == 176 || frame == 190) {
            work->loaded++;
            se = 179;
        } else if (frame == 123 || frame == 165) {
            se = 133;
        } else if (frame == 137 || frame == 179) {
            se = 134;
        } else if (frame == 151 || frame == 193) {
            se = 135;
        } else if (frame == 208) {
            se = 177;
        } else if (frame == 230) {
            se = 180;
        } else {
            se = -1;
        }
    } else {
        se = -1;
    }
    work->last_frame = frame;
    if (se != -1) {
        sound_play_at(&work->ctrl.pos, se);
    }
    if (frame == 220) {
        if (work->talked_out == 0) {
            if (work->stream_on == 1) {
                voicesys_go();
                work->stream_on = 0;
            }
            if (++work->reloads == 3) {
                work->talked_out = 1;
            }
        }
        work->rounds = 6;
        work->loaded = 0;
    }
}

// State 4: dead; once, the 'e' procedure run (unless the game is over) and the game's bit 0x8000 cleared.
void revolver_state_dying(revolver_work *work, revolver_think *th)
{
    switch (th->step) {
    case 0:
        if (work->walking) {
            revolver_walk_stop(work);
        }
        revolver_stand(work);
        if (work->proc && !gamed_over_state) {
            GM_GameStatus &= ~0x8000;
            GCL_ExecProc(work->proc, 0);
            work->proc = 0;
        }
        th->step = 1;
        break;
    case 1:
        break;
    case 2:
        break;
    }
}

// State 5: facing the player while the voice runs, then on as before (state 1 walking, else 0).
void revolver_state_talk(revolver_work *work, revolver_think *th)
{
    SVECTOR d;
    int t;

    vec_sub(&gamed_player_pos, &work->ctrl.pos, &d);
    work->ctrl.turn.vy = ratan2(d.vx, d.vz);
    if (work->chase) {
        if (!revolver_route_2(work)) {
            revolver_walk_start(work);
            revolver_think_set(th, 1);
            return;
        }
        revolver_think_set(th, 0);
        revolver_stand(work);
        work->adjust_y = 0;
        work->adjust_x = 0;
        return;
    }
    if (!work->walking) {
        if (vec_length(&d) < work->near) {
            if (!revolver_route_1(work)) {
                revolver_walk_start(work);
            }
            return;
        }
    } else {
        t = revolver_walk_step(work);
        work->walk_done |= t;
        if (work->walk_done) {
            work->here = work->route.to;
            revolver_walk_stop(work);
            work->walk_done = 0;
        }
    }
    if (voicesys_in_run()) {
        return;
    }
    if (work->walking) {
        revolver_think_set(th, 1);
    } else {
        revolver_think_set(th, 0);
    }
}

// State 6: 50 frames, then the voice stream on and state 0.
void revolver_state_wait(revolver_work *work, revolver_think *th)
{
    if (++th->step >= 51) {
        voicesys_go();
        revolver_think_set(&work->think, 0);
    }
}

// Hits (revolver_hit) and their end, and the stun (game bit 2: 60 frames); -1 while hit or stunned.
int revolver_damage(revolver_work *work)
{
    revolver_hit(work);
    if (work->hit) {
        if (work->body.head.override_state) {
            work->blink = 30;
            work->hit = 0;
            work->chase = 1;
            revolver_hit_end(work);
            work->target->class &= ~0x14;
        }
        if (work->stunned) {
            if (--work->stunned == 0) {
                work->chase = 1;
            }
        }
    } else if (work->stunned) {
        revolver_stun_pose(work);
        if (--work->stunned == 0) {
            revolver_stun_end(work);
            work->chase = 1;
        }
    }
    if (GM_GameStatus & 2) {
        work->stunned = 60;
        revolver_say(138);
        work->last_pos = work->ctrl.pos;
    }
    if (work->stunned != 0 || work->hit != 0) {
        return -1;
    }
    return 0;
}

int revolver_think_step(revolver_work *work)
{
    revolver_think *th;

    th = &work->think;
    if (revolver_damage(work)) {
        return 0;
    }
    switch (th->state) {
    case 0:
        revolver_state_watch(work, th);
        return 0;
    case 1:
        revolver_state_move(work, th);
        return 0;
    case 2:
        revolver_state_fire(work, th);
        return 0;
    case 3:
        revolver_state_reload(work, th);
        return 0;
    case 4:
        revolver_state_dying(work, th);
        return 0;
    case 5:
        revolver_state_talk(work, th);
        return 0;
    case 6:
        revolver_state_wait(work, th);
        return 0;
    }
    return 0;
}

void revolver_think_frame(revolver_work *work)
{
    revolver_think_step(work);
    work->chase = 0;
    if (gamed_over_state < 0) {
        voicesys_stop_now();
        voicesys_close();
    }
}

// After a hit, 30 frames blinking (hidden every fourth), then hittable again (target class 0x1C).
void revolver_blink(revolver_work *work)
{
    if (work->blink >= 2) {
        if (--work->blink & 3) {
            work->body.head.objs->flags &= ~0x80;
        } else {
            work->body.head.objs->flags |= 0x80;
        }
    } else if (work->blink == 1) {
        work->blink = 0;
        work->target->class |= 0x1C;
    }
    if (gamed_over_state) {
        work->target->class &= ~0x14;
    }
}

// For 9 frames after a shot, smoke from the muzzle.
void revolver_gun_smoke(revolver_work *work)
{
    MATRIX m;
    SVECTOR v;

    if (work->smoke) {
        if (work->smoke < 10) {
            work->gun = work->body.head.objs->parts[5].world;
            geom_set_matrix(&work->gun);
            geom_move(&revolver_muzzle);
            ReadRotMatrix(&m);
            v.vx = m.t[0];
            v.vy = m.t[1];
            v.vz = m.t[2];
            anime_cigarette_smoke(&v);
            work->smoke++;
        } else {
            work->smoke = 0;
        }
    }
}

// Footsteps: a sound at the frames the tables give for the overriding action, by the floor's kind (2 or other).
void revolver_steps(revolver_work *work)
{
    motion_ctrl *m;
    int action;
    int frame;
    int i;

    m = work->body.head.m_ctrl;
    action = -1;
    if (m->b.mask != -1) {
        action = work->body.head.override;
    }
    frame = m->b.frame;
    if (work->ctrl.walls[0].pad == 2) {
        for (i = 0; i < 4; i++) {
            if (action == revolver_steps_2[i].action && frame == revolver_steps_2[i].frame) {
                sound_play_kind(&work->ctrl.pos, revolver_steps_2[i].se, 1);
                return;
            }
        }
    } else {
        for (i = 0; i < 4; i++) {
            if (action == revolver_steps_other[i].action && frame == revolver_steps_other[i].frame) {
                sound_play_at(&work->ctrl.pos, revolver_steps_other[i].se);
                return;
            }
        }
    }
}

void revolver_act(revolver_work *work)
{
    int oct;

    revolver_player.vx = gamed_player_pos.vx;
    revolver_player.vz = gamed_player_pos.vz;
    revolver_player.vy = gamed_player_control->pos.vy;
    if (work->body.head.override == 14) {
        if (work->m.b.frame == 0) {
            work->rots[0].vy += 2048;
            work->m.root_rot.vy += 2048;
        }
        if (work->body.head.override_state) {
            if (work->walking) {
                work->body.head.override = 3;
                work->body.head.m_ctrl->blend = 4;
                if (work->reloading) {
                    work->m.a.mask = 0x1F801;
                    work->m.b.mask = ~0x1F801;
                    work->m.a.repeat = 1;
                }
            } else {
                work->body.head.override = 0;
            }
        }
    }
    object_act_motion(&work->body.head);
    work->ctrl.step.vy = -32;
    work->ctrl.height = work->body.head.height;
    if (work->body.head.override == 3 && work->walking) {
        work->ctrl.step.vx = work->ctrl.step.vx * (var_link[1] * 40 + 256) / 256;
        work->ctrl.step.vz = work->ctrl.step.vz * (var_link[1] * 40 + 256) / 256;
    }
    GM_ActControl(&work->ctrl);
    oct = revolver_octant(work->ctrl.pos.vx, work->ctrl.pos.vz);
    if (oct == 0 || oct == 7) {
        if (work->ctrl.pos.vz < 8800) {
            work->ctrl.pos.vz = 8800;
        }
    }
    if (oct == 3 || oct == 4) {
        if (work->ctrl.pos.vz > 3200) {
            work->ctrl.pos.vz = 3200;
        }
    }
    if (oct == 1 || oct == 2) {
        if (work->ctrl.pos.vx < 300) {
            work->ctrl.pos.vx = 300;
        }
    }
    if (oct == 5 || oct == 6) {
        if (work->ctrl.pos.vx > -5300) {
            work->ctrl.pos.vx = -5300;
        }
    }
    object_place(&work->body.head);
    DG_GetLightMatrix2(&work->ctrl.pos, work->light);
    GM_MoveTarget(work->target, &work->ctrl.pos);
    GM_PushTarget(work->target);
    revolver_think_frame(work);
    revolver_look(work);
    revolver_blink(work);
    menu_bar_below(28, work->shown, work->now, 1024, &work->look);
    if (work->now == work->shown) {
        work->bar_wait = 10;
    } else if (--work->bar_wait < 0) {
        work->shown = approach_step(work->shown, work->now, 64);
    }
    revolver_rounds(work);
    if (gamed_player_pos.vx > -6000 && gamed_player_pos.vx < 1000 && gamed_player_pos.vz > 2500 &&
        gamed_player_pos.vz < 9500) {
        if (work->ctrl.pos.vx < -2499) {
            camera_entries[3].rot.vx = work->ctrl.pos.vx + 1000;
        } else {
            camera_entries[3].rot.vx = work->ctrl.pos.vx - 1000;
        }
        if (work->ctrl.pos.vz < 6001) {
            camera_entries[3].rot.vz = work->ctrl.pos.vz + 1000;
        } else {
            camera_entries[3].rot.vz = work->ctrl.pos.vz - 1000;
        }
    }
    revolver_gun_smoke(work);
    revolver_steps(work);
}

void revolver_die(revolver_work *work)
{
    GM_GameStatus &= ~0x8000;
    control_free(&work->ctrl);
    GM_FreeObject(&work->body.head);
    GM_FreeTarget(work->target);
    GV_DestroyActor(work->shadow);
    GM_GameStatus &= ~0x8000;
}

int revolver_target(revolver_work *work)
{
    target *t;

    t = target_alloc();
    work->target = t;
    if (!t) {
        return -1;
    }
    target_set(t, 28, 2, &revolver_size);
    target_set_weapon(t, 1, -1, 0, 0, &zero_vector);
    return 0;
}

int revolver_init(revolver_work *work, int name, int map)
{
    control *ctrl;
    gm_object_full *obj;
    unsigned char *pos;
    unsigned char *rot;
    SVECTOR parts;

    ctrl = &work->ctrl;
    if (InitControl(ctrl, name, map) < 0) {
        return -1;
    }
    pos = GCL_GetOption('p');
    rot = GCL_GetOption('d');
    GM_ConfigControlString(ctrl, pos, rot);
    GM_ConfigControlHazard(ctrl, ctrl->pos.vy, -1, -1);
    GM_ConfigControlAttribute(ctrl, 1);
    GM_ConfigControlInterp(ctrl, 1);
    obj = &work->body;
    GM_InitObject(obj, name_code(revolver_model), 813, name_code(revolver_motion));
    GM_ConfigObjectJoint(&obj->head);
    GM_ConfigMotionControl(&obj->head, &work->m, name_code(revolver_motion), work->a_joints, work->b_joints, ctrl,
                           work->rots);
    GM_ConfigObjectLight(&obj->head, work->light);
    GM_ConfigObjectAction(&obj->head, 1, 0, 0);
    work->calls[0] = revolver_nothing;
    work->calls[1] = revolver_nothing;
    work->calls[2] = revolver_nothing;
    work->homing = GM_SetHomingTarget(&work->body.head.objs->parts[0].world, ctrl);
    work->homing->flag = 1;
    if (revolver_target(work) < 0) {
        return -1;
    }
    parts.vx = 0;
    parts.vy = 7;
    parts.vz = 13;
    parts.pad = 16;
    work->shadow = shadow_new(ctrl, &obj->head, parts);
    if (!work->shadow) {
        return -1;
    }
    if (GCL_GetOption('e')) {
        work->proc = parse_int(parse_next());
    }
    work->pad = pads;
    GM_ConfigObjectAction(&obj->head, 1, 0, 1);
    GM_ConfigObjectOverride(&obj->head, 8, 0, 0, 0);
    work->here = 5;
    ctrl->pos.vx = -5750;
    ctrl->pos.vz = 3750;
    work->last_pos = ctrl->pos;
    work->rounds = 6;
    work->look.name = revolver_bar_name;
    work->look.left[0] = 16;
    work->look.left[1] = 111;
    work->look.left[2] = 159;
    work->look.right[0] = 31;
    work->look.right[1] = 223;
    work->look.right[2] = 127;
    work->reloading = 0;
    work->walk_done = 0;
    work->aim_oct = 0;
    work->f8A8 = 0;
    work->blink = 0;
    work->smoke = 0;
    work->now = 1024;
    work->shown = 1024;
    work->tex[0] = text_get(0xCB50);
    work->tex[1] = text_get(0xCB51);
    work->tex[2] = text_get(0xCB52);
    work->near = 4000;
    work->talked_out = 0;
    work->far = 3000;
    GM_GameStatus |= 0x8000;
    work->life_max = option_int('h', 1024);
    work->f96C = 30;
    work->f970 = 30;
    work->f974 = 180;
    work->target->life = work->life_max;
    revolver_think_set(&work->think, 6);
    revolver_self = work;
    revbullt_ended = 0;
    return 0;
}

void *revolver_new(int name, int map)
{
    revolver_work *work;

    work = actor_new(5, sizeof(revolver_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)revolver_act, (actor_routine)revolver_die, revolver_file);
        if (revolver_init(work, name, map) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}

// The rounds left (or, reloading, those in) as six bullet sprites under the bar, the rest empty.
void revolver_rounds(revolver_work *work)
{
    menu_prims *mp;
    unsigned char *p;
    DR_TPAGE *tp;
    SPRT *s;
    dg_texture *empty;
    dg_texture *tex;
    int n;
    int i;
    int x;
    int y;

    x = 148;
    y = 28;
    empty = work->tex[0];
    if (work->rounds) {
        tex = work->tex[2];
        n = work->rounds;
    } else {
        n = work->loaded;
        tex = work->tex[1];
    }
    mp = menu_get_prims();
    p = mp->next;
    if (mp->end < p + 136) {
        tp = 0;
    } else {
        mp->next = p + 136;
        tp = (DR_TPAGE *)p;
    }
    if (!tp) {
        return;
    }
    s = (SPRT *)(tp + 2);
    setlen(&tp[0], 1);
    tp[0].code[0] = 0xE1000200 | (tex->tpage & 0x9FF);
    setlen(&tp[1], 1);
    tp[1].code[0] = 0xE1000200 | (empty->tpage & 0x9FF);
    for (i = n; i > 0; i--) {
        setlen(s, 4);
        setcode(s, 0x64);
        setRGB0(s, 128, 128, 128);
        s->x0 = x;
        s->y0 = y;
        s->w = 6;
        s->h = 12;
        s->u0 = tex->u;
        s->v0 = tex->v;
        x += 6;
        s->clut = tex->clut;
        addPrim(mp->ot, s);
        s++;
    }
    addPrim(mp->ot, &tp[0]);
    for (i = n; i < 6; i++) {
        setlen(s, 4);
        setcode(s, 0x64);
        setRGB0(s, 128, 128, 128);
        s->x0 = x;
        s->y0 = y;
        s->w = 6;
        s->h = 12;
        s->u0 = empty->u;
        s->v0 = empty->v;
        x += 6;
        s->clut = empty->clut;
        addPrim(mp->ot, s);
        s++;
    }
    addPrim(mp->ot, &tp[1]);
}

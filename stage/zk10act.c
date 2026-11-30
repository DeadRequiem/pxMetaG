// The s10a soldiers' behaviour (wtact.c's, cut down): the states their work runs each frame, what they sense, how
// alert they are, and the tasks they run every frame.
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "control.h"
#include "object.h"
#include "motion.h"
#include "target.h"
#include "homing.h"
#include "hzd.h"
#include "map.h"
#include "gcl.h"
#include "gamed.h"
#include "sound.h"
#include "util.h"
#include "approach.h"
#include "geom.h"
#include "bullet.h"
#include "anime.h"
#include "line.h"
#include "smokefx.h"
#include "mark.h"
#include "zako10.h"
#include "zk10com.h"
#include "zk10act.h"
#include "zk10thnk.h"

extern int GM_GameStatus;
extern int gv_frame_count;
extern int map_shown;
extern gm_object *player_object;
extern SVECTOR gamed_player_pos;
extern SVECTOR noise_pos;
extern SVECTOR zero_vector;
extern int zk10com_range;
// In each stage's data:
extern short zk10act_actions[54];      // the body's actions, by the numbers act.action and act.override hold
extern zako10_task zk10act_tasks[4];   // zk10act_queue_add's kinds: the steps, the breath, the sight line, a shot
extern SVECTOR zk10act_muzzle_at;      // (5, -500, 80), from the hand

int GM_ConfigMotionAdjust(gm_object *obj, SVECTOR *adjust);
int target_line_any(SVECTOR *a, SVECTOR *b, int map, SVECTOR *out);
int asiato_trail_at(hzd_handler *hzd, SVECTOR *pos);
int asiato_nearest(hzd_handler *hzd, SVECTOR *pos, int dir, int angle, int dist);
void *l_sight_new(SVECTOR *from, SVECTOR *to, unsigned long color);

void zk10act_none(zako10_work *work, int time);
void zk10act_idle(zako10_work *work, int time);
void zk10act_walk(zako10_work *work, int time);
void zk10act_watch(zako10_work *work, int time);
void zk10act_kick_box(zako10_work *work, int time);
void zk10act_aim(zako10_work *work, int time);
void zk10act_shoot(zako10_work *work, int time);
void zk10act_none_2(zako10_work *work, int time);
void zk10act_throw(zako10_work *work, int time);
void zk10act_punching(zako10_work *work, int time);
void zk10act_look_left(zako10_work *work, int time);
void zk10act_look_right(zako10_work *work, int time);
void zk10act_pose_near(zako10_work *work, int time);
void zk10act_pose_near_2(zako10_work *work, int time);
void zk10act_pose_blind(zako10_work *work, int time);
void zk10act_pose_blind_2(zako10_work *work, int time);
void zk10act_pose(zako10_work *work, int time);
void zk10act_pose_blind_3(zako10_work *work, int time);
void zk10act_pose_puff(zako10_work *work, int time);
void zk10act_pee(zako10_work *work, int time);
void zk10act_pee_long(zako10_work *work, int time);
int zk10act_queue_remove(zako10_work *work, zako10_task task);

#define ZK10ACT_ABS(x) ((x) < 0 ? -(x) : (x))

// A new state from its first frame; the turn's x and z cleared, and the parts' adjustments off.
static __inline__ void zk10act_state(zako10_work *work, zako10_state fn)
{
    work->state = fn;
    work->time = 0;
    work->ctrl.turn.vz = 0;
    work->ctrl.turn.vx = 0;
    GM_ConfigMotionAdjust(&work->body.head, 0);
}

// The same, the adjustments kept.
static __inline__ void zk10act_state_keep(zako10_work *work, zako10_state fn)
{
    work->state = fn;
    work->time = 0;
    work->ctrl.turn.vz = 0;
    work->ctrl.turn.vx = 0;
}

static __inline__ void zk10act_action(zako10_work *work, int n, int blend)
{
    work->act.action = n;
    GM_ConfigObjectAction(&work->body.head, zk10act_actions[n], 0, blend);
}

static __inline__ void zk10act_override(zako10_work *work, int n, int blend, int mask)
{
    work->act.override = n;
    GM_ConfigObjectOverride(&work->body.head, zk10act_actions[n], 0, blend, mask);
}

// The sub state ends: its action goes.
static __inline__ void zk10act_end_sub(zako10_work *work)
{
    zk10act_override(work, 0, 4, 0);
    work->sub = 0;
    work->sub_time = 0;
    work->act.override = 0;
    work->ctrl.turn.vz = 0;
    work->ctrl.turn.vx = 0;
}

// A sub state, unless one runs already.
static __inline__ void zk10act_sub(zako10_work *work, zako10_state fn)
{
    if (!work->sub) {
        work->sub = fn;
        work->sub_time = 0;
    }
    work->ctrl.turn.vz = 0;
    work->ctrl.turn.vx = 0;
    GM_ConfigMotionAdjust(&work->body.head, 0);
}

// The guards' hit checks: never a hit here.
int zk10act_check_hits(zako10_work *work)
{
    return 0;
}

// 1 if the wall's direction is 0 to 896 past dir, 2 if 1 to 896 short of it, else 0 (and for either below 0).
int zk10act_side(int dir, int wall)
{
    int d;

    if (wall < 0 || dir < 0) {
        return 0;
    }
    d = angle_diff_signed(dir, wall);
    if (d < -896 || d > 896) {
        return 0;
    }
    if (d >= 0) {
        return 1;
    }
    return 2;
}

// Parts 2, 6 and 7 turned up or down towards the player's head.
void zk10act_aim_head(zako10_work *work)
{
    int up;
    int d;

    up = ratan2(work->player_dist,
                player_object->objs->parts[6].world.t[1] - work->body.head.objs->parts[6].world.t[1]) & 0xFFF;
    d = approach_eighth(work->adjust[2].vx, up - 1024);
    work->adjust[2].vx = d;
    work->adjust[6].vx = d;
    if (d < 0) {
        work->adjust[7].vx = d * 3;
    } else {
        work->adjust[7].vx = d * 3 / 2;
    }
}

// The orders' bits: a sub state (0), or a state (1); the first bit set wins.
int zk10act_orders(zako10_work *work)
{
    int orders;

    orders = work->orders;
    if (orders & 1) {
        zk10act_sub(work, zk10act_look_left);
        return 0;
    }
    if (orders & 2) {
        zk10act_sub(work, zk10act_look_right);
        return 0;
    }
    if (orders & 4) {
        zk10act_sub(work, zk10act_pose_near);
        return 0;
    }
    if (orders & 0x2000) {
        zk10act_sub(work, zk10act_pose_near_2);
        return 0;
    }
    if (orders & 0x40) {
        zk10act_sub(work, zk10act_pose_blind);
        return 0;
    }
    if (orders & 0x80) {
        zk10act_sub(work, zk10act_pose_blind_2);
        return 0;
    }
    if (orders & 0x400) {
        zk10act_sub(work, zk10act_pose);
        return 0;
    }
    if (orders & 0x800) {
        zk10act_sub(work, zk10act_pose_blind_3);
        return 0;
    }
    if (orders & 0x200) {
        zk10act_sub(work, zk10act_pose_puff);
        return 0;
    }
    if (orders & 0x800000) {
        zk10act_sub(work, zk10act_pee);
        return 0;
    }
    if (orders & 0x1000000) {
        zk10act_sub(work, zk10act_pee_long);
        return 0;
    }
    if (orders & 0x100) {
        zk10act_state(work, zk10act_none);
        return 1;
    }
    if (orders & 0x20) {
        zk10act_state(work, zk10act_watch);
        return 1;
    }
    if (orders & 0x400000) {
        zk10act_state(work, zk10act_kick_box);
        return 1;
    }
    if (orders & 0x30000) {
        zk10act_state(work, zk10act_aim);
        work->adjust[2].vx = 0;
        return 1;
    }
    return 0;
}

// Standing, turning to goal_dir; it walks once facing it.
void zk10act_idle(zako10_work *work, int time)
{
    work->body_target->class |= 0x9F;
    work->doing |= 1;
    if (!zk10com.phase) {
        work->body_target->class |= 0x40;
    }
    work->view_range = zk10com_range;
    if (time == 0) {
        zk10act_action(work, 0, 4);
    }
    if (zk10act_check_hits(work) || zk10act_orders(work)) {
        zk10act_end_sub(work);
        return;
    }
    if (work->goal_dir >= 0) {
        if (angle_dist(work->ctrl.rot.vy, work->goal_dir) < 256) {
            if (work->run & 1) {
                zk10act_action(work, 2, 4);
            } else {
                zk10act_action(work, 1, 4);
            }
            zk10act_state(work, zk10act_walk);
        } else {
            work->ctrl.turn.vy = work->goal_dir;
        }
    }
    work->view_dir = work->ctrl.rot.vy;
}

// Walking (action 1) or running (2, with run's bit 0) towards goal_dir, along a wall it touches.
void zk10act_walk(zako10_work *work, int time)
{
    control *ctrl;
    SVECTOR *walls;
    int dir;
    int action;
    int wall;
    int wall2;
    int n;

    work->body_target->class |= 0x9F;
    if (!zk10com.phase) {
        work->body_target->class |= 0x40;
    }
    work->view_range = zk10com_range;
    if (zk10act_check_hits(work) || zk10act_orders(work)) {
        zk10act_end_sub(work);
        return;
    }
    wall = -1;
    ctrl = &work->ctrl;
    dir = work->goal_dir;
    action = work->act.action;
    walls = work->ctrl.walls;
    if ((work->run & 1) && action != 2) {
        zk10act_action(work, 2, 4);
    }
    if (dir >= 0) {
        n = ctrl->touch;
        if (n > 0) {
            wall = vec_dir(walls);
            if (n >= 2) {
                wall2 = vec_dir(&ctrl->walls[1]);
                if (angle_dist(dir, wall2) < angle_dist(dir, wall)) {
                    wall = wall2;
                }
            }
        }
    }
    if (dir < 0) {
        zk10act_state(work, zk10act_idle);
        zk10act_end_sub(work);
        return;
    }
    switch (zk10act_side(dir, wall)) {
    case 1:
        dir = (wall - 1024) & 0xFFF;
        break;
    case 2:
        dir = (wall + 1024) & 0xFFF;
        break;
    }
    if (work->body.head.objs->on_screen == 0) {
        ctrl->rot.vy = dir;
        ctrl->turn.vy = dir;
    } else {
        ctrl->turn.vy = dir;
    }
    n = 0;
    if (action == 1) {
        n = 50;
    } else if (action == 2) {
        n = 100;
    }
    ctrl->step.vx = n * rsin(dir) / 4096;
    ctrl->step.vz = n * rcos(dir) / 4096;
    work->view_dir = work->ctrl.rot.vy;
}

// The guards' states from the orders and from aiming that these soldiers do not have: empty.
void zk10act_none(zako10_work *work, int time)
{
}

// Facing the player while the orders have 0x20.
void zk10act_watch(zako10_work *work, int time)
{
    work->body_target->class |= 0x9F;
    work->view_range = zk10com_range;
    if (time == 0) {
        zk10act_action(work, 16, 4);
    }
    if (zk10act_check_hits(work)) {
        return;
    }
    if (work->body.head.action_state || !(work->orders & 0x20)) {
        zk10act_state(work, zk10act_idle);
    } else {
        work->ctrl.step.vx = 0;
        work->ctrl.step.vz = 0;
        work->ctrl.turn.vy = work->player_dir;
        work->view_dir = work->ctrl.rot.vy;
    }
}

void zk10act_kick_box(zako10_work *work, int time)
{
}

// Aiming (sound 178 at first), turned to goal_dir; the orders' 0x40000 shoot, their bits up to 0x200000 lead to
// empty states.
void zk10act_aim(zako10_work *work, int time)
{
    int orders;

    work->body_target->class |= 0x9F;
    orders = work->orders;
    work->view_range = zk10com_range;
    if (time == 0) {
        if (orders & 0x10000) {
            zk10act_action(work, 3, 4);
        } else {
            zk10act_action(work, 5, 4);
        }
        GM_ConfigMotionAdjust(&work->body.head, work->adjust);
        sound_play_kind(&work->ctrl.pos, 178, 1);
    }
    zk10act_aim_head(work);
    if (zk10act_check_hits(work)) {
        return;
    }
    if (!(orders & 0x30000)) {
        zk10act_state(work, zk10act_idle);
        return;
    }
    if (orders & 0x40000) {
        zk10act_state_keep(work, zk10act_shoot);
        return;
    }
    if (orders & 0x80000) {
        zk10act_state(work, zk10act_none_2);
        return;
    }
    if (orders & 0x100000) {
        zk10act_state_keep(work, zk10act_throw);
        return;
    }
    if (orders & 0x200000) {
        zk10act_state_keep(work, zk10act_punching);
        return;
    }
    work->ctrl.turn.vy = work->goal_dir;
    work->view_dir = work->ctrl.rot.vy;
}

// One shot (the task zk10act_fire), then back to aiming.
void zk10act_shoot(zako10_work *work, int time)
{
    work->body_target->class |= 0x9F;
    work->view_range = zk10com_range;
    if (time == 0) {
        zk10act_action(work, 4, 0);
        zk10act_queue_add(work, 3);
        GM_ConfigMotionAdjust(&work->body.head, work->adjust);
    }
    zk10act_aim_head(work);
    if (zk10act_check_hits(work)) {
        return;
    }
    zk10act_state_keep(work, zk10act_aim);
}

void zk10act_none_2(zako10_work *work, int time)
{
}

void zk10act_throw(zako10_work *work, int time)
{
}

void zk10act_punching(zako10_work *work, int time)
{
}

// The control's height by the scale, the state and the sub state each with its frame count (counted here); then
// the control's radius, the homing target, the fall, the mark's time.
void zk10act_run_states(zako10_work *work)
{
    zako10_state state;
    watcher_act_info *act;
    control *ctrl;
    int time;

    work->grenade_bits = 0;
    work->view_range = 0;
    work->body_target->class = 1;
    state = work->state;
    act = &work->act;
    ctrl = &work->ctrl;
    work->state_done = 0;
    work->doing = 0;
    work->fC34 = 0;
    work->ctrl.height = work->body.head.height * work->scale / 4096;
    work->ctrl.fixed_y = work->ctrl.floor + 750;
    time = work->time++;
    if (!state) {
        state = zk10act_idle;
        work->state = state;
    }
    state(work, time);
    if ((state = work->sub)) {
        state(work, work->sub_time++);
    }
    if (!work->act.no_walls) {
        work->ctrl.radius = approach_half(work->ctrl.radius, work->act.radius);
    } else {
        work->ctrl.radius = -1;
    }
    if (work->body_target->class & 4) {
        work->homing->flag = 1;
    } else {
        work->homing->flag = 0;
    }
    if (act->fall < 0 && ctrl->level_hit) {
        act->fall = 0;
    }
    ctrl->step.vy = act->fall -= 16;
    if (work->mark_time > 0) {
        work->mark_time--;
    }
}

// The guards' sub states (looks, poses, the pee), which the orders still start: empty.
void zk10act_look_left(zako10_work *work, int time)
{
}

void zk10act_look_right(zako10_work *work, int time)
{
}

void zk10act_pose_near(zako10_work *work, int time)
{
}

void zk10act_pose_near_2(zako10_work *work, int time)
{
}

void zk10act_pose_blind(zako10_work *work, int time)
{
}

void zk10act_pose_blind_2(zako10_work *work, int time)
{
}

void zk10act_pose(zako10_work *work, int time)
{
}

void zk10act_pose_blind_3(zako10_work *work, int time)
{
}

void zk10act_pose_puff(zako10_work *work, int time)
{
}

void zk10act_pee(zako10_work *work, int time)
{
}

void zk10act_pee_long(zako10_work *work, int time)
{
}

// A mark over its head for 30 frames (kind 0 also plays sound 83).
void zk10act_mark(zako10_work *work, int kind)
{
    MATRIX *head;

    if (work->ctrl.map->bits & map_shown) {
        head = &work->body.head.objs->parts[6].world;
        if (kind == 0) {
            sound_play_at(&work->ctrl.pos, 83);
        }
        if (work->mark_time) {
            GV_DestroyActor(work->mark);
        }
        work->mark = mark_show(head, kind);
        work->mark_time = 30;
    }
}

// Footsteps on two frames of walking and running, sounds 160 to 167 by slot.
void zk10act_steps(zako10_work *work)
{
    int first;
    int second;
    int action;
    int frame;

    action = work->act.action;
    frame = work->m.a.frame;
    first = work->slot % 4 * 2 + 160;
    second = work->slot % 4 * 2 + 161;
    if (action == 1) {
        if (frame == 22) {
            sound_play_at(&work->ctrl.pos, second);
        } else if (frame == 11) {
            sound_play_at(&work->ctrl.pos, first);
        }
    } else if (action == 2) {
        if (frame == 16) {
            sound_play_at(&work->ctrl.pos, second);
        } else if (frame == 8) {
            sound_play_at(&work->ctrl.pos, first);
        }
    }
}

// Breath at its head: on frames of three poses, else every 64 frames, slot by slot.
void zk10act_breath(zako10_work *work)
{
    int f;

    if (zk10com.phase == 1) {
        return;
    }
    if (!(work->ctrl.map->bits & map_shown)) {
        return;
    }
    if (work->act.override == 20) {
        if (work->m.b.frame == 31) {
            smoke_drift(&work->body.head.objs->parts[6].world);
        }
    } else if (work->act.override == 22) {
        f = work->m.b.frame;
        if (f == 15 || f == 35 || f == 50 || f == 60 || f == 70 || f == 74 || f == 78) {
            smoke_drift(&work->body.head.objs->parts[6].world);
        }
    } else if (work->act.override == 19) {
        f = work->m.b.frame;
        if (f == 30 || f == 40 || f == 50 || f == 60 || f == 70 || f == 80 || f == 90 || f == 95 || f == 100 ||
            f == 105) {
            smoke_drift(&work->body.head.objs->parts[6].world);
        }
    } else if (gv_frame_count % 64 == work->slot * 16) {
        smoke_drift(&work->body.head.objs->parts[6].world);
    }
}

void zk10act_sight_line(zako10_work *work)
{
    if (work->sight == 2) {
        l_sight_new(&gamed_player_pos, &work->ctrl.pos, 143);
    }
}

// A shot from the FAMAS (bullet_new_test's last argument 0 on every fourth frame); the task ends itself.
void zk10act_fire(zako10_work *work)
{
    SVECTOR rot;
    MATRIX m;
    MATRIX *hand;

    rot = zero_vector;
    rot.vx = rand_around(16);
    rot.vz = rand_below(128);
    hand = &work->body.head.objs->parts[4].world;
    geom_set_matrix(hand);
    geom_move(&zk10act_muzzle_at);
    geom_turn(&rot);
    ReadRotMatrix(&m);
    if (gv_frame_count & 3) {
        bullet_new_test(&m, 2, 1, 0, 1);
    } else {
        bullet_new_test(&m, 2, 1, 0, 0);
    }
    sound_play_kind(&work->ctrl.pos, 45, 1);
    anime_muzzle_smoke(hand, 0);
    anime_muzzle_flash(&m);
    zk10act_queue_remove(work, zk10act_fire);
}

int zk10act_queue_add(zako10_work *work, int kind)
{
    int i;

    for (i = 0; i < 8; i++) {
        if (!work->tasks[i]) {
            work->tasks[i] = zk10act_tasks[kind];
            return 1;
        }
    }
    return 0;
}

int zk10act_queue_remove(zako10_work *work, zako10_task task)
{
    int i;

    for (i = 0; i < 8; i++) {
        if (work->tasks[i] == task) {
            work->tasks[i] = 0;
            return 1;
        }
    }
    return 0;
}

void zk10act_queue_run(zako10_work *work)
{
    int i;

    for (i = 0; i < 8; i++) {
        if (work->tasks[i]) {
            work->tasks[i](work);
        }
    }
}

// The cone on the radar: its direction, length and width.
void zk10act_radar(zako10_work *work)
{
    work->ctrl.radar[0] = work->view_dir;
    work->ctrl.radar[1] = work->view_range;
    work->ctrl.radar[2] = work->view_width * 2;
    work->ctrl.radar[3] = 0;
}

// Hit (senses bit 2), or the f94C target reached (bits 2 and 3, unless gamed_flags has 0x1000 without 0x10).
void zk10act_sense_hits(zako10_work *work)
{
    if (work->senses_on & 4) {
        if (work->body_target->damaged & 6) {
            work->senses |= 4;
        } else if (work->f94C.damaged & 0x80) {
            if ((gamed_flags & 0x1010) != 0x1000) {
                work->senses |= 0xC;
            }
        }
    }
}

int zk10act_route_cost(hzd_handler *hzd, SVECTOR *a, SVECTOR *b)
{
    int za;
    int zb;

    za = zone_locate(hzd, a, -1);
    zb = zone_locate(hzd, b, -1);
    za &= 0xFF;
    zb &= 0xFF;
    return zone_route_cost(hzd, za, zb);
}

// The noise of the frame heard (senses bit 0), with its map shown and doing none of 0x68: 5 within 500, 200
// within 8000, 255 always, 100 within 8000 and under 300 by the zones (which also ends the noise).
void zk10act_sense_noise(zako10_work *work)
{
    control *ctrl;

    if (!(work->senses_on & 1)) {
        return;
    }
    if (work->doing & 0x68) {
        return;
    }
    ctrl = &work->ctrl;
    if (!(work->ctrl.map->bits & map_shown)) {
        return;
    }
    if (!gamed_noise_level) {
        return;
    }
    switch (gamed_noise_level) {
    case 5:
        if (vec_distance(&noise_pos, &ctrl->pos) < 500) {
            work->senses |= 1;
        }
        break;
    case 200:
        if (vec_distance(&noise_pos, &ctrl->pos) < 8000) {
            work->senses |= 1;
        }
        break;
    case 100:
        if (vec_distance(&noise_pos, &ctrl->pos) < 8000 &&
            zk10act_route_cost(work->ctrl.map->hzd, &ctrl->pos, &noise_pos) < 300) {
            work->senses |= 1;
            gamed_noise_frames = 0;
            gamed_noise_level = 0;
        }
        break;
    case 255:
        work->senses |= 1;
        break;
    }
}

// Seen near with gamed_flags' 0x1000: the player moved or turned keeps where and how it stood (senses bit 1;
// in phase 1 it stops there), else bit 6 within 1500; then bit 7 and the sight dropped.
void zk10act_sense_player(zako10_work *work)
{
    if (!(work->senses_on & 2)) {
        return;
    }
    if (work->sight != 2) {
        return;
    }
    if (!(gamed_flags & 0x1000)) {
        return;
    }
    if (vec_distance(&work->seen_at, &gamed_player_pos) > 50 || work->seen_dir != control_list[0]->rot.vy) {
        if (zk10com.phase == 1) {
            return;
        }
        work->seen_at = gamed_player_pos;
        work->seen_dir = control_list[0]->rot.vy;
        work->senses |= 2;
    } else if (vec_distance(&work->ctrl.pos, &gamed_player_pos) < 1500) {
        work->senses |= 0x40;
    }
    work->senses |= 0x80;
    work->sight = 0;
}

// Footprints ahead of it in its cone, not in plan 5 (senses bit 4).
void zk10act_sense_prints(zako10_work *work)
{
    hzd_handler *hzd;

    if ((work->senses_on & 0x10) && work->plan != 5) {
        hzd = work->ctrl.map->hzd;
        if (asiato_trail_at(hzd, &work->ctrl.pos) &&
            asiato_nearest(hzd, &work->ctrl.pos, work->view_dir, work->view_width, work->view_range) >= 0) {
            work->senses |= 0x10;
        }
    }
}

void zk10act_senses(zako10_work *work)
{
    work->senses = 0;
    zk10act_sense_noise(work);
    if (zk10com.phase != 1) {
        zk10act_sense_hits(work);
        zk10act_sense_player(work);
        zk10act_sense_prints(work);
    }
}

// The alert, 0 to 255: up while seen near, down while seen far, down 4 a frame unless just seen near with
// gamed_flags' 2 and a view range.
void zk10act_alert(zako10_work *work)
{
    switch (work->sight) {
    case 0:
        if (work->last_sight == 2 && (gamed_flags & 2) && work->view_range) {
            work->alert = work->alert;
        } else {
            work->last_sight = 0;
            work->alert -= 4;
        }
        break;
    case 1:
        work->last_sight = 1;
        work->alert--;
        break;
    case 2:
        work->last_sight = 2;
        work->alert++;
        break;
    }
    if (work->alert < 0) {
        work->alert = 0;
    } else if (work->alert > 255) {
        work->alert = 255;
    }
}

// The player seen (sight): on its look frame, within zk10com_range + 2000 and 2000 in height, in the cone or within
// 500, with no wall or target between; 2 within view_range, else 1.
void zk10act_look(zako10_work *work)
{
    SVECTOR d;
    map_record *map;
    int dir;
    int dist;
    int dy;

    vec_sub(&gamed_player_pos, &work->ctrl.pos, &d);
    dir = vec_dir(&d);
    work->player_dir = dir;
    dist = vec_length(&d);
    work->player_dist = dist;
    dy = ZK10ACT_ABS(gamed_player_pos.vy - work->ctrl.pos.vy);
    if (!(work->ctrl.map->bits & map_shown) || (gamed_flags & 2)) {
        work->sight = 0;
        return;
    }
    if (zk10com.tick % zk10com.n_guards == work->slot) {
        if (dist <= zk10com_range + 2000 && dy <= 2000 &&
            (dist < 500 || angle_dist(work->view_dir, dir) < work->view_width)) {
            map = work->ctrl.map;
            if (!line_test(map->hzd, &gamed_player_pos, &work->ctrl.pos, 15, 4) &&
                !target_line_any(&work->ctrl.pos, &gamed_player_pos, map->bits, &d)) {
                if (work->view_range < dist) {
                    work->sight = 1;
                } else {
                    work->sight = 2;
                }
            } else {
                work->sight = 0;
            }
        } else {
            work->sight = 0;
        }
    }
}

// Each frame (zako10.c's act): looking, senses, alert, its thinking and tasks while alive (actions below 49), then
// the states.
void zk10act_think(zako10_work *work)
{
    if (work->act.action < 49) {
        zk10act_radar(work);
        zk10act_look(work);
        zk10act_senses(work);
        zk10act_alert(work);
        zk10thnk_run(work);
        zk10act_queue_run(work);
    }
    zk10act_run_states(work);
}

// Pushed (target class 8): walking or running, it turns to the push's direction or the opposite, odd and even
// slots the other way round, swapping every 256 frames.
void zk10act_take_push(zako10_work *work)
{
    target *t;
    int dir;
    int action;

    t = work->body_target;
    dir = 0;
    if (t->damaged & 8) {
        vec_add(&t->push, &work->ctrl.step, &work->ctrl.step);
        t->damaged &= ~8;
        action = work->act.action;
        if (action == 1 || action == 2) {
            if (t->push.pad) {
                if (gv_frame_count & 0x100) {
                    if (work->slot & 1) {
                        dir = t->push.pad << 10;
                    } else {
                        dir = (t->push.pad + 2) << 10;
                    }
                } else if (work->slot & 1) {
                    dir = (t->push.pad + 2) << 10;
                } else {
                    dir = t->push.pad << 10;
                }
                dir &= 0xFFF;
            }
            work->ctrl.turn.vy = dir;
            work->ctrl.radius = approach_half(work->ctrl.radius, work->act.radius);
        }
    }
}

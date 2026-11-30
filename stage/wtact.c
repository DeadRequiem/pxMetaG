// A guard's behaviour: the states its work runs each frame, the sub states beside them (poses), what it senses,
// how alert it is, and the tasks it runs every frame (steps, breath, sight line, shots).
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
#include "item.h"
#include "bullet.h"
#include "blood.h"
#include "anime.h"
#include "line.h"
#include "smokefx.h"
#include "mark.h"
#include "statefx.h"
#include "watcher.h"
#include "wtact.h"
#include "command.h"
#include "wtthink.h"

extern int GM_GameStatus;
extern int gv_frame_count;
extern int map_shown;
extern int gamed_blast_map;
extern int player_action;
extern gm_object *player_object;
extern SVECTOR gamed_player_pos;
extern SVECTOR noise_pos;
extern SVECTOR zero_vector;
// In each stage's data:
extern short wtact_actions[54];         // the body's actions, by the numbers act.action and act.override hold
extern SVECTOR wtact_held_at;           // (-150, 0, 300): where a held guard is kept, from the player
extern SVECTOR wtact_steam_at;          // (0, -550, 950), from the head
extern SVECTOR wtact_blood_at;          // (0, 0, 100)
extern SVECTOR wtact_blood_turn;        // (-1024, 0, 0)
extern SVECTOR wtact_puff_at;           // (0, 0, 100)
extern SVECTOR wtact_puff_turn;         // (-1024, 0, 0)
extern watcher_task wtact_tasks[4];     // wtact_queue_add's kinds: the steps, the breath, the sight line, a shot
extern SVECTOR wtact_muzzle_at;         // (5, -500, 80), from the hand
extern SVECTOR watcher_body_size;
extern SVECTOR watcher_body_push;
extern SVECTOR watcher_f904_size;
extern SVECTOR watcher_f904_push;
extern SVECTOR watcher_f94C_size;
extern SVECTOR watcher_f94C_push;
extern SVECTOR watcher_no_point;

int GM_ConfigMotionAdjust(gm_object *obj, SVECTOR *adjust);
int target_line_any(SVECTOR *a, SVECTOR *b, int map, SVECTOR *out);
int snake_current_item(void);
int asiato_trail_at(hzd_handler *hzd, SVECTOR *pos);
int asiato_nearest(hzd_handler *hzd, SVECTOR *pos, int dir, int angle, int dist);
void *boxkeri_new(MATRIX *at, SVECTOR *pos);
void *grnad_e_new(control *ctrl, gm_object *body, int part, int *flags, SVECTOR *target, int unused);
void *l_sight_new(SVECTOR *from, SVECTOR *to, unsigned long color);
void *mosaic_new(MATRIX *target, int size, int n, int yoff);

void wtact_thrown(watcher_work *work, int time);
void wtact_held(watcher_work *work, int time);
void wtact_damaged(watcher_work *work, int time);
void wtact_hurt(watcher_work *work, int time);
void wtact_stunned(watcher_work *work, int time);
void wtact_idle(watcher_work *work, int time);
void wtact_walk(watcher_work *work, int time);
void wtact_none(watcher_work *work, int time);
void wtact_watch(watcher_work *work, int time);
void wtact_turn_to(watcher_work *work, int time);
void wtact_kick_box(watcher_work *work, int time);
void wtact_aim(watcher_work *work, int time);
void wtact_shoot(watcher_work *work, int time);
void wtact_none_2(watcher_work *work, int time);
void wtact_throw(watcher_work *work, int time);
void wtact_punching(watcher_work *work, int time);
void wtact_pause(watcher_work *work, int time);
void wtact_down(watcher_work *work, int time);
void wtact_none_3(watcher_work *work, int time);
void wtact_get_up(watcher_work *work, int time);
void wtact_blown(watcher_work *work, int time);
void wtact_die(watcher_work *work, int time);
void wtact_dead(watcher_work *work, int time);
void wtact_look_left(watcher_work *work, int time);
void wtact_look_right(watcher_work *work, int time);
void wtact_pose_near(watcher_work *work, int time);
void wtact_pose_near_2(watcher_work *work, int time);
void wtact_pose_blind(watcher_work *work, int time);
void wtact_pose_blind_2(watcher_work *work, int time);
void wtact_pose(watcher_work *work, int time);
void wtact_pose_blind_3(watcher_work *work, int time);
void wtact_pose_doze(watcher_work *work, int time);
void wtact_pee(watcher_work *work, int time);
void wtact_pee_long(watcher_work *work, int time);
void wtact_blood(watcher_work *work, int part, int mode);
void wtact_puff(watcher_work *work);
void wtact_drop_item(watcher_work *work);
int wtact_queue_remove(watcher_work *work, watcher_task task);

#define WTACT_ABS(x) ((x) < 0 ? -(x) : (x))

// A new state from its first frame; the turn's x and z cleared, and the parts' adjustments off.
static __inline__ void wtact_state(watcher_work *work, watcher_state fn)
{
    work->state = fn;
    work->time = 0;
    work->ctrl.turn.vz = 0;
    work->ctrl.turn.vx = 0;
    GM_ConfigMotionAdjust(&work->body.head, 0);
}

// The same, the adjustments kept.
static __inline__ void wtact_state_keep(watcher_work *work, watcher_state fn)
{
    work->state = fn;
    work->time = 0;
    work->ctrl.turn.vz = 0;
    work->ctrl.turn.vx = 0;
}

static __inline__ void wtact_action(watcher_work *work, int n, int blend)
{
    work->act.action = n;
    GM_ConfigObjectAction(&work->body.head, wtact_actions[n], 0, blend);
}

static __inline__ void wtact_override(watcher_work *work, int n, int blend, int mask)
{
    work->act.override = n;
    GM_ConfigObjectOverride(&work->body.head, wtact_actions[n], 0, blend, mask);
}

// The sub state ends: its action, and the mosaic, go.
static __inline__ void wtact_end_sub(watcher_work *work)
{
    wtact_override(work, 0, 4, 0);
    work->sub = 0;
    work->sub_time = 0;
    work->act.override = 0;
    work->ctrl.turn.vz = 0;
    work->ctrl.turn.vx = 0;
    if (work->mosaic) {
        actor_destroy_listed(work->mosaic);
        work->mosaic = 0;
    }
}

// A sub state, unless one runs already.
static __inline__ void wtact_sub(watcher_work *work, watcher_state fn)
{
    if (!work->sub) {
        work->sub = fn;
        work->sub_time = 0;
    }
    work->ctrl.turn.vz = 0;
    work->ctrl.turn.vx = 0;
    GM_ConfigMotionAdjust(&work->body.head, 0);
}

// As bullet.c's: the loudest noise this frame is the one heard.
static __inline__ void wtact_noise(int level, int frames, SVECTOR *pos)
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

// Grabbed (hit kind 36 throws it).
int wtact_check_attack(watcher_work *work)
{
    target *t;

    t = work->body_target;
    if (t->damaged & 2) {
        if (t->hit_kind == 36) {
            wtact_state(work, wtact_thrown);
        } else {
            wtact_state(work, wtact_held);
        }
        t->damaged = 0;
        return 1;
    }
    return 0;
}

int wtact_damaged_20(watcher_work *work)
{
    if (work->body_target->damaged & 0x20) {
        return 1;
    }
    return 0;
}

int wtact_size(SVECTOR *v)
{
    return abs(v->vx) + abs(v->vy) + abs(v->vz);
}

// Hit by a weapon: the damage reaction by its kind.
int wtact_check_weapon(watcher_work *work)
{
    target *t;

    t = work->body_target;
    if (!(t->damaged & 4)) {
        return 0;
    }
    switch (t->hit_kind) {
    case 3:
        t->hit_push = zero_vector;
        if (t->f2A <= 0) {
            work->act.damage = 1;
            wtact_state(work, wtact_damaged);
        } else {
            wtact_state(work, wtact_hurt);
        }
        break;
    case 4:
        work->act.damage = 0;
        wtact_state(work, wtact_damaged);
        break;
    case 1:
        t->hit_push = zero_vector;
        if (t->life <= 0) {
            work->act.damage = 1;
            wtact_state(work, wtact_damaged);
        } else {
            wtact_state(work, wtact_hurt);
        }
        break;
    case 2:
        if (wtact_size(&t->hit_push) < 100) {
            work->act.damage = 3;
        } else {
            work->act.damage = 2;
        }
        wtact_state(work, wtact_damaged);
        break;
    case 5:
        work->act.damage = 3;
        wtact_state(work, wtact_damaged);
        break;
    case 9:
        wtact_state(work, wtact_stunned);
        break;
    case 6:
    case 7:
    case 8:
        break;
    }
    t->taken = 0;
    t->damaged = 0;
    return 1;
}

// While GM_GameStatus has 2, a guard that weapons can reach is stunned.
int wtact_check_stun(watcher_work *work)
{
    if (work->body_target->class & 4) {
        if (GM_GameStatus & 2) {
            wtact_state(work, wtact_stunned);
            if (!command_alert_phase) {
                work->body_target->f2A = 0;
            } else {
                work->body_target->f2A -= 5;
            }
            return 1;
        }
        return 0;
    }
    return 0;
}

int wtact_check_hits(watcher_work *work)
{
    if (wtact_check_weapon(work) || wtact_check_attack(work) || wtact_check_stun(work)) {
        work->body_target->class = 1;
        return 1;
    }
    return 0;
}

void wtact_init_targets(watcher_work *work)
{
    target *t;
    target *t2;
    int life;
    int f;

    t = work->body_target;
    life = work->life;
    f = work->fB84;
    target_set(t, 159, 2, &watcher_body_size);
    target_set_weapon(t, 1, -1, life, f, &watcher_body_push);
    target_set_attack(t, -1, f, 0, 0);
    GM_SetC4Target(t, (int)&work->body.head.objs->parts[1].world);
    t2 = &work->f904;
    target_set(t2, 4, 1, &watcher_f904_size);
    target_set_weapon(t2, 7, 5, 0, 3, &watcher_f904_push);
    t2 = &work->f94C;
    target_set(t2, 128, 2, &watcher_f94C_size);
    target_set_weapon(t2, 7, 5, 0, 0, &watcher_f94C_push);
}

// Back in play after dying: at the zone the route from its slot's zone reaches.
void wtact_reset(watcher_work *work)
{
    hzd_zone *z;
    map_record *map;
    int zone;

    work->shown = 1;
    GM_ConfigControlAttribute(&work->ctrl, 13);
    wtact_init_targets(work);
    zone = zone_route_reach_hidden(command.map->hzd, (unsigned char)command_slot_zones[work->slot],
                                   command.reset_zones[command.reset_next], 200);
    printf(" play = %x  reset = %d warp = %d \n", (unsigned char)command_slot_zones[work->slot],
           command.reset_zones[command.reset_next], zone);
    z = &work->ctrl.map->hzd->hzm->zones[zone];
    work->ctrl.pos.vx = z->x;
    work->ctrl.pos.vy = z->y + 1000;
    work->ctrl.pos.vz = z->z;
    if ((map = map_find_zone(1 << z->map_z))) {
        work->ctrl.map = map;
    } else {
        printf("!!!!!!Err No Zone ID In Gcl !!!!!!!!\n");
    }
    work->mode = 0;
    work->plan = 0;
    work->plan_step = 0;
    work->search_step = 0;
    work->step_time = 0;
    work->point_at = work->n_points - 1;
    work->goal_zone = work->home_zone;
    work->goal_pos = work->home_pos;
    work->view_width = 512;
    work->alert = 0;
    work->view_dir = 0;
    work->voice = 0;
    work->run = 1;
    work->not_counted = 0;
    work->goal_map = work->home_map;
    work->view_range = command_range;
    work->way_pos = work->home_pos;
    work->way_goal = work->way_zone = work->home_zone;
    work->seen_at = watcher_no_point;
    work->senses_kept = 0;
    GM_SetC4Target(work->body_target, (int)&work->body.head.objs->parts[1].world);
    if (work->resets_left != 255) {
        if (work->resets_left == 0) {
            printf(" Err Err Enemy Reset Num Err CALL KOREKADOOOOOOOOOO!!\n");
        } else {
            work->resets_left--;
        }
    }
}

// 1 if the wall's direction is 0 to 896 past dir, 2 if 1 to 896 short of it, else 0 (and for either below 0).
int wtact_side(int dir, int wall)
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
void wtact_aim_head(watcher_work *work)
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

// A punch: the f994 target out in front.
int wtact_blow(watcher_work *work)
{
    SVECTOR push;
    SVECTOR at = {-200, 100, 600, 0};
    SVECTOR dir = {5, 0, 100, 0};
    SVECTOR size = {400, 1000, 400, 0};
    target *t;

    t = &work->f994;
    target_set(t, 4, 2, &size);
    geom_place(&work->ctrl.pos, &work->ctrl.rot);
    geom_rotate(&dir, &push, 1);
    target_set_weapon(t, 0, 2, 32, 1, &push);
    geom_transform(&at, &t->center, 1);
    return target_damage(t);
}

// Thrown into others: the f904 target where it is.
int wtact_strike(watcher_work *work)
{
    target *t;

    t = &work->f904;
    target_set_weapon(t, 7, 5, 0, 3, &watcher_f904_push);
    GM_MoveTarget(t, &work->ctrl.pos);
    return target_damage(t);
}

// The orders' bits: a sub state (0), or a state (1); the first bit set wins.
int wtact_orders(watcher_work *work)
{
    int orders;

    orders = work->orders;
    if (orders & 1) {
        wtact_sub(work, wtact_look_left);
        return 0;
    }
    if (orders & 2) {
        wtact_sub(work, wtact_look_right);
        return 0;
    }
    if (orders & 4) {
        wtact_sub(work, wtact_pose_near);
        return 0;
    }
    if (orders & 0x2000) {
        wtact_sub(work, wtact_pose_near_2);
        return 0;
    }
    if (orders & 0x40) {
        wtact_sub(work, wtact_pose_blind);
        return 0;
    }
    if (orders & 0x80) {
        wtact_sub(work, wtact_pose_blind_2);
        return 0;
    }
    if (orders & 0x400) {
        wtact_sub(work, wtact_pose);
        return 0;
    }
    if (orders & 0x800) {
        wtact_sub(work, wtact_pose_blind_3);
        return 0;
    }
    if (orders & 0x200) {
        wtact_sub(work, wtact_pose_doze);
        return 0;
    }
    if (orders & 0x800000) {
        wtact_sub(work, wtact_pee);
        return 0;
    }
    if (orders & 0x1000000) {
        wtact_sub(work, wtact_pee_long);
        return 0;
    }
    if (orders & 0x100) {
        wtact_state(work, wtact_none);
        return 1;
    }
    if (orders & 0x20) {
        wtact_state(work, wtact_watch);
        return 1;
    }
    if (orders & 0x2000000) {
        wtact_state(work, wtact_turn_to);
        return 1;
    }
    if (orders & 0x400000) {
        wtact_state(work, wtact_kick_box);
        return 1;
    }
    if (orders & 0x30000) {
        wtact_state(work, wtact_aim);
        work->adjust[2].vx = 0;
        return 1;
    }
    return 0;
}

// Standing, turning to goal_dir; it walks once facing it.
void wtact_idle(watcher_work *work, int time)
{
    work->body_target->class |= 0x9F;
    work->doing |= 1;
    if (!command.phase) {
        work->body_target->class |= 0x40;
    }
    work->view_range = command_range;
    if (time == 0) {
        wtact_action(work, 0, 4);
    }
    if (wtact_check_hits(work) || wtact_orders(work)) {
        wtact_end_sub(work);
        return;
    }
    if (work->goal_dir >= 0) {
        if (angle_dist(work->ctrl.rot.vy, work->goal_dir) < 256) {
            if (work->run & 1) {
                wtact_action(work, 2, 4);
            } else {
                wtact_action(work, 1, 4);
            }
            wtact_state(work, wtact_walk);
        } else {
            work->ctrl.turn.vy = work->goal_dir;
        }
    }
    work->view_dir = approach_angle_quarter(work->view_dir, work->ctrl.rot.vy);
}

// Walking (action 1) or running (2, with run's bit 0) towards goal_dir, along a wall it touches.
void wtact_walk(watcher_work *work, int time)
{
    control *ctrl;
    SVECTOR *walls;
    int dir;
    int action;
    int wall;
    int wall2;
    int n;

    work->body_target->class |= 0x9F;
    if (!command.phase) {
        work->body_target->class |= 0x40;
    }
    work->view_range = command_range;
    work->doing |= 0x100;
    if (wtact_check_hits(work) || wtact_orders(work)) {
        wtact_end_sub(work);
        return;
    }
    wall = -1;
    ctrl = &work->ctrl;
    dir = work->goal_dir;
    action = work->act.action;
    walls = work->ctrl.walls;
    if ((work->run & 1) && action != 2) {
        wtact_action(work, 2, 4);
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
        wtact_state(work, wtact_idle);
        wtact_end_sub(work);
        return;
    }
    if (time != 1) {
        switch (wtact_side(dir, wall)) {
        case 1:
            dir = (wall - 1024) & 0xFFF;
            break;
        case 2:
            dir = (wall + 1024) & 0xFFF;
            break;
        }
    }
    if (work->body.head.objs->on_screen == 0) {
        ctrl->rot.vy = dir;
        ctrl->turn.vy = dir;
        work->view_dir = approach_angle_quarter(work->view_dir, work->ctrl.rot.vy);
    } else {
        ctrl->turn.vy = dir;
        work->view_dir = work->ctrl.rot.vy;
    }
    n = 0;
    if (action == 1) {
        n = 50;
    } else if (action == 2) {
        n = 100;
    }
    ctrl->step.vx = n * rsin(dir) / 4096;
    ctrl->step.vz = n * rcos(dir) / 4096;
    if (time == 0) {
        work->act.no_walls = 0;
    }
}

void wtact_none(watcher_work *work, int time)
{
}

// Facing the player while the orders have 0x20.
void wtact_watch(watcher_work *work, int time)
{
    work->body_target->class |= 0x9F;
    work->view_range = command_range;
    if (time == 0) {
        wtact_action(work, 16, 4);
    }
    if (wtact_check_hits(work)) {
        return;
    }
    if (work->body.head.action_state || !(work->orders & 0x20)) {
        wtact_state(work, wtact_idle);
    } else {
        work->ctrl.step.vx = 0;
        work->ctrl.step.vz = 0;
        work->ctrl.turn.vy = work->player_dir;
        work->view_dir = work->ctrl.rot.vy;
    }
}

// Facing goal_dir while the orders have 0x2000000.
void wtact_turn_to(watcher_work *work, int time)
{
    work->body_target->class |= 0x9F;
    work->view_range = command_range;
    if (time == 0) {
        wtact_action(work, 13, 4);
    }
    if (wtact_check_hits(work)) {
        return;
    }
    if (!(work->orders & 0x2000000)) {
        wtact_state(work, wtact_idle);
    } else {
        work->ctrl.step.vx = 0;
        work->ctrl.step.vz = 0;
        work->ctrl.turn.vy = work->goal_dir;
        work->view_dir = work->ctrl.rot.vy;
    }
}

// The player's box kicked off (boxkeri.c at 78); the player's item gone at 130.
void wtact_kick_box(watcher_work *work, int time)
{
    work->body_target->class |= 0x9F;
    work->view_range = command_range;
    work->act.no_walls = 0;
    if (wtact_check_hits(work)) {
        command_camera_off();
        command_flags &= ~0x2000;
        printf(" ~COM_ST_DANBOWL 0 !! \n ");
        return;
    }
    if (!(work->orders & 0x400000)) {
        if (!wtact_orders(work)) {
            wtact_state(work, wtact_idle);
        }
        command_camera_off();
        command_flags &= ~0x2000;
        printf(" ~COM_ST_DANBOWL 1 !! \n ");
        return;
    }
    if (time == 0) {
        wtact_sub(work, wtact_pose_near);
        wtact_action(work, 0, 4);
        command_camera_on();
    }
    if (time == 60) {
        wtact_end_sub(work);
        wtact_action(work, 17, 4);
    }
    if (time == 78) {
        boxkeri_new(&player_object->objs->world, &work->ctrl.pos);
    }
    if (time == 100) {
        wtact_action(work, 18, 4);
    }
    if (time == 130) {
        D_800B7534.item = -1;
    }
    if (time > 150) {
        command_camera_off();
        work->state_done = 1;
        wtact_state(work, wtact_idle);
        command_flags &= ~0x2000;
        printf(" ~COM_ST_DANBOWL 2 !! \n ");
        return;
    }
    work->ctrl.turn.vy = work->player_dir;
    work->view_dir = work->ctrl.rot.vy;
}

// Aiming at the player; the orders' bits 0x40000 to 0x200000 shoot, throw or punch from here.
void wtact_aim(watcher_work *work, int time)
{
    int orders;

    work->body_target->class |= 0x9F;
    orders = work->orders;
    work->view_range = command_range;
    if (time == 0) {
        if (orders & 0x10000) {
            wtact_action(work, 3, 4);
        } else {
            wtact_action(work, 5, 4);
        }
        GM_ConfigMotionAdjust(&work->body.head, work->adjust);
    }
    wtact_aim_head(work);
    if (wtact_check_hits(work)) {
        return;
    }
    if (!(orders & 0x30000)) {
        wtact_state(work, wtact_idle);
        return;
    }
    if (orders & 0x40000) {
        wtact_state_keep(work, wtact_shoot);
        return;
    }
    if (orders & 0x80000) {
        wtact_state_keep(work, wtact_none_2);
        return;
    }
    if (orders & 0x100000) {
        wtact_state(work, wtact_throw);
        return;
    }
    if (orders & 0x200000) {
        wtact_state_keep(work, wtact_punching);
        return;
    }
    work->ctrl.step.vx = 0;
    work->ctrl.step.vz = 0;
    work->ctrl.turn.vy = work->player_dir;
    work->view_dir = work->ctrl.rot.vy;
}

// One shot (the task wtact_fire), then back to aiming.
void wtact_shoot(watcher_work *work, int time)
{
    work->body_target->class |= 0x9F;
    work->view_range = command_range;
    if (time == 0) {
        wtact_action(work, 4, 0);
        wtact_queue_add(work, 3);
        GM_ConfigMotionAdjust(&work->body.head, work->adjust);
    }
    wtact_aim_head(work);
    work->ctrl.turn.vy = work->player_dir;
    if (wtact_check_hits(work)) {
        return;
    }
    wtact_state_keep(work, wtact_aim);
    work->ctrl.step.vx = 0;
    work->ctrl.step.vz = 0;
}

void wtact_none_2(watcher_work *work, int time)
{
}

// A grenade (grnad_e.c) at the player: let go at 45 (grenade_bits's bits 2 or 4, by the action).
void wtact_throw(watcher_work *work, int time)
{
    int done;
    int last;

    done = 0;
    work->body_target->class |= 0x9F;
    work->view_range = command_range;
    if (time == 0) {
        work->grenade = grnad_e_new(&work->ctrl, &work->body.head, 9, &work->grenade_bits, &gamed_player_pos, 2);
        if (gamed_flags & 2) {
            wtact_action(work, 7, 4);
        } else {
            wtact_action(work, 0, 4);
            wtact_override(work, 7, 4, 1022);
        }
    }
    if (time >= 5) {
        work->grenade_bits |= 1;
    }
    if (time == 17) {
        sound_play_at(&work->ctrl.pos, 44);
    }
    if (time == 45) {
        if (work->act.action == 7) {
            work->grenade_bits |= 4;
        } else {
            work->grenade_bits |= 2;
        }
    }
    if (wtact_check_hits(work)) {
        wtact_override(work, 0, 4, 0);
        actor_destroy_listed(work->grenade);
        return;
    }
    last = (work->act.action == 7) ? work->body.head.action_state : work->body.head.override_state;
    if (last) {
        done = 1;
    }
    if (done) {
        work->state_done = 1;
        wtact_override(work, 0, 4, 0);
        actor_destroy_listed(work->grenade);
        wtact_state(work, wtact_aim);
    }
}

void wtact_punching(watcher_work *work, int time)
{
    work->body_target->class |= 0x9F;
    work->view_range = command_range;
    work->act.no_walls = 0;
    if (time == 0) {
        wtact_action(work, 8, 0);
    }
    if (time == 3 && wtact_blow(work)) {
        sound_play_at(&work->ctrl.pos, 37);
    }
    work->ctrl.turn.vy = work->player_dir;
    if (wtact_check_hits(work)) {
        return;
    }
    if (work->body.head.action_state) {
        wtact_state(work, wtact_aim);
    }
    work->ctrl.step.vx = 0;
    work->ctrl.step.vz = 0;
}

void wtact_pause(watcher_work *work, int time)
{
    work->view_range = 0;
    if (time == 0) {
        wtact_action(work, 21, 4);
    }
    if (wtact_check_hits(work)) {
        return;
    }
    work->body_target->class |= 0x9F;
    if (work->body.head.action_state) {
        work->state_done = 1;
        wtact_state(work, wtact_idle);
    }
}

// Thrown by the player: turned by the throw, a fall of more than 3000 kills it.
void wtact_thrown(watcher_work *work, int time)
{
    control *ctrl;
    target *t;
    int d;

    ctrl = &work->ctrl;
    t = work->body_target;
    work->act.no_walls = 0;
    work->doing |= 8;
    if (time == 0) {
        work->act.damage = 6;
        wtact_action(work, 31, 4);
    }
    if (time >= 8 && time < 20) {
        wtact_strike(work);
    }
    if (work->act.action == 31) {
        if (time == 22) {
            d = work->ctrl.pos.vy - work->ctrl.floor;
            if (d < 2000) {
                sound_play_kind(&ctrl->pos, 142, 1);
                sound_play_kind(&ctrl->pos, 51, 1);
                wtact_blood(work, 6, 0);
                wtact_noise(100, 4, &work->ctrl.pos);
            } else if (d > 3000) {
                work->body_target->life = 0;
                sound_play_kind(&ctrl->pos, 142, 1);
            }
        }
        if (work->body.head.action_state) {
            if (!ctrl->level_hit) {
                wtact_action(work, 40, 4);
            } else {
                wtact_state(work, wtact_down);
            }
        }
    } else if (work->ctrl.level_hit) {
        sound_play_kind(&ctrl->pos, 51, 1);
        wtact_noise(100, 4, &work->ctrl.pos);
        wtact_blood(work, 6, 1);
        if (work->body_target->life <= 0) {
            wtact_state(work, wtact_die);
        } else {
            sound_play_kind(&ctrl->pos, 142, 1);
            wtact_state(work, wtact_down);
        }
    }
    if (time < 24) {
        ctrl->turn = *t->f1C;
    }
    if (time < 22) {
        work->ctrl.fixed_y = -32767;
    }
}

// Kept in front of the player, wtact_held_at from it; not moved once its map is not shown.
void wtact_follow(watcher_work *work)
{
    SVECTOR at;

    work->ctrl.turn = gamed_player_control->rot;
    geom_place(&gamed_player_pos, &gamed_player_control->rot);
    geom_transform(&wtact_held_at, &at, 1);
    vec_sub(&at, &work->ctrl.pos, &work->ctrl.step);
    if (!(work->ctrl.map->bits & map_shown)) {
        printf(" map change \n");
        work->ctrl.step = zero_vector;
    }
}

// Held by the player: its actions 7 and 13 (ours 27, then 48), 38 (28) and 39 (killed); let go by any other.
void wtact_held(watcher_work *work, int time)
{
    target *t;
    int action;
    int d;

    t = work->body_target;
    action = work->act.action;
    work->act.no_walls = 0;
    work->doing |= 0xC;
    if (time == 0) {
        work->fB5A = t->f2A;
        sound_play_at(&work->ctrl.pos, 143);
    }
    if (work->fB5A != t->f2A) {
        sound_play_at(&work->ctrl.pos, 143);
        work->fB5A = t->f2A;
    }
    if (t->damaged & 4) {
        wtact_blood(work, 5, 0);
        sound_play_at(&work->ctrl.pos, 143);
        t->hit_push = zero_vector;
        t->taken = 0;
        t->damaged = 0;
        if (t->life <= 0) {
            if (t->hit_kind == 1) {
                work->not_counted = 1;
            }
            work->act.damage = 5;
            t->side = 2;
            wtact_state(work, wtact_damaged);
            t->attacked = 0;
        }
    }
    switch (player_action) {
    case 7:
    case 13:
        if (action != 27 && action != 48) {
            t->side = 1;
            wtact_action(work, 27, 4);
            work->held_time = 0;
        }
        if (work->held_time == 50 && t->f2A > 0) {
            wtact_action(work, 48, 4);
        }
        if (action == 48 && !(work->held_time & 7)) {
            command_vibrate_time = 4;
        }
        work->ctrl.turn = gamed_player_control->rot;
        wtact_follow(work);
        work->held_time++;
        break;
    case 38:
        if (action != 28) {
            t->side = 1;
            wtact_action(work, 28, 4);
        }
        work->ctrl.turn = gamed_player_control->rot;
        wtact_follow(work);
        break;
    case 39:
        work->act.damage = 4;
        t->side = 2;
        t->life = 0;
        wtact_state(work, wtact_damaged);
        return;
    default:
        work->act.damage = 5;
        t->side = 2;
        wtact_state(work, wtact_damaged);
        return;
    }
    d = WTACT_ABS(gamed_player_pos.vy - work->ctrl.pos.vy);
    if (work->player_dist > 800 || d > 500) {
        t->attacked = 0;
    }
    if (!(work->ctrl.map->bits & map_shown)) {
        t->attacked = 0;
    }
    work->body_target->class |= 0x14;
    work->view_dir = work->ctrl.rot.vy;
}

void wtact_stunned(watcher_work *work, int time)
{
    control *ctrl;
    int start;

    ctrl = &work->ctrl;
    work->act.no_walls = 0;
    work->view_range = 0;
    work->doing |= 8;
    if (time == 0) {
        wtact_action(work, 32, 4);
    }
    if (wtact_check_hits(work)) {
        return;
    }
    start = 10;
    if (time == start) {
        work->act.damage = 1;
        wtact_action(work, 37, 4);
    } else {
        work->body_target->class |= 0x9F;
    }
    if (time == start + 24) {
        sound_play_at(&ctrl->pos, 81);
    }
    if (time == start + 46) {
        sound_play_at(&ctrl->pos, 51);
    }
    if (time >= start + 50 && work->body.head.action_state) {
        wtact_state(work, wtact_down);
    }
}

// Lying down for fB5A frames, set at the first by its x: 90 to 149 with no f2A left (and stars at its head), else 10
// to 39; f2A is given back from 'f' on getting up.
void wtact_down(watcher_work *work, int time)
{
    SVECTOR pos;
    int n;

    work->doing |= 0x20;
    if (time == 0) {
        if (work->act.damage < 3) {
            if (work->act.damage == 1) {
                wtact_action(work, 41, 4);
            } else {
                wtact_action(work, 39, 4);
            }
        } else {
            wtact_action(work, 40, 4);
        }
        if (work->body_target->f2A <= 0) {
            n = work->ctrl.pos.vx % 60;
            work->fB5A = abs(n) + 90;
            pos.vx = work->body.head.objs->parts[6].world.t[0];
            pos.vy = work->body.head.objs->parts[6].world.t[1];
            pos.vz = work->body.head.objs->parts[6].world.t[2];
            statefx_stars(&pos);
        } else {
            n = work->ctrl.pos.vx % 30;
            work->fB5A = abs(n) + 10;
        }
    }
    if (wtact_damaged_20(work)) {
        wtact_state(work, wtact_none_3);
    } else if (work->fB5A < time) {
        if (work->body_target->f2A <= 0) {
            work->body_target->f2A = work->fB84;
        }
        wtact_state(work, wtact_get_up);
    }
}

void wtact_none_3(watcher_work *work, int time)
{
}

void wtact_get_up(watcher_work *work, int time)
{
    work->act.no_walls = 0;
    work->doing |= 8;
    if (time == 0) {
        if (work->act.damage < 3) {
            if (work->fB5A >= 90) {
                wtact_action(work, 44, 4);
            } else {
                wtact_action(work, 42, 4);
            }
        } else if (work->fB5A >= 90) {
            wtact_action(work, 45, 4);
        } else {
            wtact_action(work, 43, 4);
        }
    }
    if (work->body.head.action_state) {
        wtact_state(work, wtact_idle);
    }
}

// Hit with life left: blood, or a puff for hit kind 3.
void wtact_hurt(watcher_work *work, int time)
{
    target *t;

    work->act.no_walls = 0;
    work->body_target->class |= 0x9F;
    work->view_range = command_range;
    work->doing |= 8;
    if (wtact_check_hits(work)) {
        return;
    }
    t = work->body_target;
    if (time == 0) {
        wtact_action(work, 15, 4);
        if (t->hit_kind == 3) {
            sound_play_at(&work->ctrl.pos, 52);
            wtact_puff(work);
        } else {
            wtact_blood(work, 5, 0);
        }
        sound_play_kind(&work->ctrl.pos, 141, 1);
    }
    if (work->body.head.action_state) {
        wtact_state(work, wtact_idle);
    }
    work->ctrl.step.vx = 0;
    work->ctrl.step.vz = 0;
}

// Knocked down by act.damage's kind, pushed by the hit; it lands at fB5A (a fall of more than 3000 kills it).
void wtact_damaged(watcher_work *work, int time)
{
    watcher_act_info *act;
    control *ctrl;
    int d;

    act = &work->act;
    ctrl = &work->ctrl;
    work->act.no_walls = 0;
    work->doing |= 8;
    work->ctrl.step = work->body_target->hit_push;
    if (time == 0) {
        switch (act->damage) {
        case 0:
            sound_play_at(&ctrl->pos, 52);
            wtact_action(work, 34, 4);
            sound_play_kind(&ctrl->pos, 142, 1);
            wtact_blood(work, 5, 0);
            work->fB5A = 17;
            break;
        case 1:
            wtact_action(work, 37, 4);
            if (work->body_target->life <= 0) {
                if (D_800B7534.weapon == 9) {
                    wtact_blood(work, 6, 2);
                } else {
                    wtact_blood(work, 6, 1);
                }
                sound_play_kind(&ctrl->pos, 145, 1);
            } else {
                wtact_blood(work, 5, 0);
                sound_play_kind(&ctrl->pos, 142, 1);
                if (work->body_target->hit_kind == 3) {
                    sound_play_at(&work->ctrl.pos, 52);
                }
            }
            work->fB5A = 46;
            break;
        case 3:
            sound_play_kind(&ctrl->pos, 142, 1);
            wtact_action(work, 35, 4);
            wtact_blood(work, 5, 0);
            work->fB5A = 17;
            break;
        case 2:
            sound_play_kind(&ctrl->pos, 142, 1);
            wtact_action(work, 36, 4);
            wtact_blood(work, 5, 0);
            work->fB5A = 37;
            break;
        case 4:
            sound_play_at(&ctrl->pos, 144);
            wtact_action(work, 29, 4);
            work->fB5A = 67;
            break;
        case 5:
            wtact_action(work, 30, 4);
            work->fB5A = 15;
            break;
        }
    }
    switch (act->damage) {
    case 0:
        if (time < 12) {
            ctrl->turn.vy += 170;
        }
        if (time >= 7 && time < 30) {
            wtact_strike(work);
        }
        if (time < 20) {
            work->ctrl.fixed_y = -32767;
        }
        break;
    case 1:
        if (time == 24) {
            sound_play_at(&ctrl->pos, 81);
        }
        break;
    case 3:
        if (time >= 7 && time < 30) {
            wtact_strike(work);
        }
        if (time < 15) {
            ctrl->fixed_y = -32767;
        }
        break;
    case 2:
        if (time >= 7 && time < 30) {
            wtact_strike(work);
        }
        if (time < 20) {
            ctrl->fixed_y = -32767;
        }
        break;
    case 4:
    case 5:
        work->doing |= 4;
        break;
    }
    if (time >= 17 && ctrl->level_hit) {
        ctrl->step = zero_vector;
    }
    if (time == work->fB5A) {
        d = ctrl->pos.vy - ctrl->floor;
        if (d < 2000) {
            sound_play_kind(&ctrl->pos, 51, 1);
            wtact_noise(100, 4, &ctrl->pos);
            wtact_blood(work, 6, 0);
        } else if (d > 3000) {
            work->body_target->life = 0;
            wtact_state(work, wtact_blown);
            return;
        }
    }
    if (work->body.head.action_state) {
        work->act.no_walls = 1;
        work->body_target->hit_push = zero_vector;
        if (work->body_target->life <= 0) {
            wtact_state(work, wtact_die);
        } else {
            wtact_state(work, wtact_down);
        }
    }
}

// Falling from a height after a hit: it dies where it lands.
void wtact_blown(watcher_work *work, int time)
{
    control *ctrl;

    ctrl = &work->ctrl;
    work->act.no_walls = 0;
    work->doing |= 8;
    work->ctrl.step = work->body_target->hit_push;
    if (time == 0 && work->act.damage != 2) {
        sound_play_kind(&ctrl->pos, 145, 1);
    }
    if (time >= 17 && ctrl->level_hit) {
        ctrl->step = zero_vector;
    }
    if (work->act.action < 39) {
        if (work->body.head.action_state) {
            if (work->act.damage < 3) {
                if (work->act.damage == 1) {
                    wtact_action(work, 41, 4);
                } else {
                    wtact_action(work, 39, 4);
                }
            } else {
                wtact_action(work, 40, 4);
            }
        }
    } else if (ctrl->level_hit) {
        work->act.no_walls = 1;
        work->body_target->hit_push = zero_vector;
        sound_play_kind(&ctrl->pos, 51, 1);
        wtact_blood(work, 6, 1);
        wtact_state(work, wtact_die);
    }
    ctrl->fixed_y = -32767;
}

// Dying: out of reach, it drops an item at 4 and blinks (bit 1 of the frame), dead from 9.
void wtact_die(watcher_work *work, int time)
{
    work->doing |= 0x40;
    if (time == 0) {
        if (work->act.damage < 3) {
            if (work->act.damage == 1) {
                wtact_action(work, 51, 4);
            } else {
                wtact_action(work, 49, 4);
            }
        } else {
            wtact_action(work, 50, 4);
        }
        GM_ConfigControlAttribute(&work->ctrl, 0);
        work->alert = 0;
        work->player_dist = 30000;
        GM_SetC4Target(work->body_target, 0);
    }
    if (time == 4 && !command_alert_phase) {
        wtact_drop_item(work);
    }
    if (time & 2) {
        work->shown = 0;
    } else {
        work->shown = 1;
    }
    if (time >= 9) {
        wtact_state(work, wtact_dead);
    }
}

// Gone: counted (var_link[79]) unless not_counted, its 'e' proc run; back in play once its slot's state is 2.
void wtact_dead(watcher_work *work, int time)
{
    work->doing |= 0x40;
    if (time == 0) {
        work->shown = 0;
        work->ctrl.pos = watcher_no_point;
        command.guards[work->slot].state = 1;
        if (!work->not_counted) {
            var_link[79]++;
        }
        if (work->proc >= 0) {
            GCL_ExecProc(work->proc, 0);
        }
    }
    if (command.guards[work->slot].state == 2) {
        wtact_reset(work);
        printf("enemy reset max=%d num=%d \n", command.reset_max, command.resets);
        wtact_state(work, wtact_idle);
    }
}

// The state and the sub state, each with its frame count; then the control's radius, the fall, the mark's time.
void wtact_run_states(watcher_work *work)
{
    watcher_state state;
    watcher_act_info *act;
    control *ctrl;
    int time;

    work->grenade_bits = 0;
    work->view_range = 0;
    work->body_target->class = 1;
    state = work->state;
    time = work->time;
    act = &work->act;
    work->ctrl.height = work->body.head.height;
    ctrl = &work->ctrl;
    work->state_done = 0;
    work->doing = 0;
    work->fC30 = 0;
    work->ctrl.fixed_y = work->ctrl.floor + 750;
    work->time = time + 1;
    if (!state) {
        state = wtact_idle;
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

void wtact_look_left(watcher_work *work, int time)
{
    if (time == 0) {
        wtact_override(work, 9, 4, 1022);
    }
    if (!(work->orders & 1)) {
        wtact_end_sub(work);
        return;
    }
    if (time < 4) {
        work->view_dir = (work->ctrl.rot.vy - time * 256) & 0xFFF;
    } else {
        work->view_dir = (work->ctrl.rot.vy - 1024) & 0xFFF;
    }
}

void wtact_look_right(watcher_work *work, int time)
{
    if (time == 0) {
        wtact_override(work, 10, 4, 1022);
    }
    if (!(work->orders & 2)) {
        wtact_end_sub(work);
        return;
    }
    if (time < 4) {
        work->view_dir = (work->ctrl.rot.vy + time * 256) & 0xFFF;
    } else {
        work->view_dir = (work->ctrl.rot.vy + 1024) & 0xFFF;
    }
}

// The poses: sub states over the upper body while their bit of the orders is set. "near" ones see 3000 only, "blind"
// ones nothing.
void wtact_pose_near(watcher_work *work, int time)
{
    work->view_range = 3000;
    if (time == 0) {
        wtact_override(work, 11, 4, 1022);
    }
    if (!(work->orders & 4)) {
        wtact_end_sub(work);
    }
}

void wtact_pose_near_2(watcher_work *work, int time)
{
    work->view_range = 3000;
    if (time == 0) {
        wtact_override(work, 14, 4, 1022);
    }
    if (!(work->orders & 0x2000)) {
        wtact_end_sub(work);
    }
}

void wtact_pose_blind(watcher_work *work, int time)
{
    work->view_range = 0;
    if (time == 0) {
        wtact_override(work, 24, 4, 1022);
        sound_play_at(&work->ctrl.pos, 148);
    }
    if (work->body.head.override_state || !(work->orders & 0x40)) {
        work->point_time = 0;
        wtact_end_sub(work);
    }
}

void wtact_pose_blind_2(watcher_work *work, int time)
{
    work->view_range = 0;
    if (time == 0) {
        wtact_override(work, 22, 4, 1022);
    }
    if (time == 60) {
        sound_play_at(&work->ctrl.pos, 146);
    }
    if (work->body.head.override_state || !(work->orders & 0x80)) {
        work->point_time = 0;
        wtact_end_sub(work);
    }
}

void wtact_pose(watcher_work *work, int time)
{
    if (time == 0) {
        wtact_override(work, 23, 4, 1022);
    }
    if (work->body.head.override_state || !(work->orders & 0x400)) {
        work->point_time = 0;
        wtact_end_sub(work);
    }
}

void wtact_pose_blind_3(watcher_work *work, int time)
{
    work->view_range = 0;
    if (time == 0) {
        wtact_override(work, 19, 4, 1022);
    }
    if (time == 90) {
        sound_play_at(&work->ctrl.pos, 146);
    }
    if (work->body.head.override_state || !(work->orders & 0x800)) {
        work->point_time = 0;
        wtact_end_sub(work);
    }
}

// As the third blind pose, then from 110 Zs 500 above it each time the action reaches frame 30 (1 in 12 sets
// voice to 240 with the player within 1000 and gamed_flags' bit 0); orders' 0x1000 makes it a pause.
void wtact_pose_doze(watcher_work *work, int time)
{
    SVECTOR pos;

    work->view_range = 0;
    if (time == 0) {
        wtact_override(work, 19, 4, 1022);
    }
    if (time == 90) {
        sound_play_at(&work->ctrl.pos, 146);
    }
    if (time == 110) {
        wtact_override(work, 20, 4, 1022);
    }
    if (time > 110) {
        work->doing |= 0x10;
        if (work->m.b.frame == 30) {
            pos = work->ctrl.pos;
            pos.vy += 500;
            statefx_zzz(&pos);
            sound_play_at(&work->ctrl.pos, 147);
            if (work->player_dist < 1000 && (gamed_flags & 1) && rand_below(12) >= 11) {
                work->voice = 240;
            }
        }
        if (work->orders & 0x1000) {
            wtact_state(work, wtact_pause);
            wtact_end_sub(work);
            return;
        }
    }
    if (!(work->orders & 0x200)) {
        wtact_end_sub(work);
    }
}

void wtact_pee_steam(watcher_work *work)
{
    MATRIX m;

    geom_set_matrix(&work->body.head.objs->parts[6].world);
    geom_move(&wtact_steam_at);
    ReadRotMatrix(&m);
    smoke_rise(&m);
}

// A mosaic over its hips (mosaic.c), a sound every fifth frame from 31, steam below and in front from 46.
void wtact_pee(watcher_work *work, int time)
{
    work->view_range = 3000;
    work->doing |= 0x80;
    if (time == 0) {
        wtact_override(work, 25, 4, 1022);
        if (!work->mosaic) {
            work->mosaic = mosaic_new(&work->body.head.objs->parts[0].world, 300, 4, -250);
        }
        sound_play_at(&work->ctrl.pos, 185);
    }
    if (time > 30) {
        rand_below(4);
        if (time % 5 == 0) {
            sound_play_at(&work->ctrl.pos, 177);
        }
        if ((time & 3) && time > 45) {
            wtact_pee_steam(work);
        }
    }
    if (!(work->orders & 0x800000)) {
        wtact_end_sub(work);
    }
}

void wtact_pee_long(watcher_work *work, int time)
{
    work->view_range = 3000;
    if (time == 0) {
        wtact_override(work, 25, 4, 1022);
        if (!work->mosaic) {
            work->mosaic = mosaic_new(&work->body.head.objs->parts[0].world, 300, 4, -250);
        }
    }
    if (time == 186) {
        wtact_override(work, 26, 4, 0xFFFF);
    }
    if (time == 320) {
        sound_play_at(&work->ctrl.pos, 185);
    }
    if (time == 0 || time == 4 || time == 8 || time == 12 || time == 20 || time == 28 || time == 36 || time == 48 ||
        time == 60 || time == 120 || time == 122 || time == 124 || time == 126 || time == 180 || time == 182 ||
        time == 184 || time == 186) {
        sound_play_at(&work->ctrl.pos, 177);
        wtact_pee_steam(work);
    }
    if ((time > 186 && work->body.head.override_state) || !(work->orders & 0x1000000)) {
        sound_play_at(&work->ctrl.pos, 180);
        work->point_time = 0;
        wtact_end_sub(work);
    }
}

void wtact_blood(watcher_work *work, int part, int mode)
{
    MATRIX m;

    geom_set_matrix(&work->body.head.objs->parts[part].world);
    geom_move(&wtact_blood_at);
    geom_turn(&wtact_blood_turn);
    ReadRotMatrix(&m);
    blood_new(&m, mode);
}

void wtact_puff(watcher_work *work)
{
    MATRIX m;
    SVECTOR pos;

    geom_set_matrix(&work->body.head.objs->parts[1].world);
    geom_move(&wtact_puff_at);
    geom_turn(&wtact_puff_turn);
    ReadRotMatrix(&m);
    pos.vx = m.t[0];
    pos.vy = m.t[1];
    pos.vz = m.t[2];
    statefx_puff(&pos);
}

static char *wtact_drop_names[3] = {"RATION", "SOCOM/BULLET * 12", "FA-MAS/BULLET * 25"};

// What a guard drops, by 'h' (0 at random); a weapon's bullets only once the player has the weapon, else a ration.
// 'h' 3 gives drop_count SOCOM bullets, its count written into the name.
void wtact_drop_item(watcher_work *work)
{
    SVECTOR step;
    item_drop_info info;
    int n;
    int tens;
    int ones;
    control *ctrl;

    step = work->act.drop_at;
    step.vx += rand_below(8);
    step.vy += 100;
    n = rand_below(8);
    step.vz += n;
    ctrl = &work->ctrl;
    switch (work->drop_kind) {
    case 0:
        n = rand_below(4);
        break;
    case 1:
        n = 3;
        break;
    case 2:
        n = 0;
        break;
    case 3:
        n = 1;
        break;
    case 4:
        n = 2;
        break;
    }
    switch (n) {
    case 0:
        info.name = wtact_drop_names[0];
        info.kind = 4;
        info.id = 13;
        info.amount = 1;
        break;
    case 1:
        if (D_800B7534.ammo[0] < 0) {
            info.name = wtact_drop_names[0];
            info.kind = 4;
            info.id = 13;
            info.amount = 1;
        } else {
            info.kind = 2;
            info.id = 0;
            if (work->drop_count == 0) {
                info.name = wtact_drop_names[1];
                info.amount = 12;
            } else {
                if (work->drop_count >= 100) {
                    tens = 9;
                    ones = 9;
                } else {
                    tens = (unsigned char)(work->drop_count / 10);
                    ones = (unsigned char)(work->drop_count % 10);
                }
                if (tens == 0) {
                    wtact_drop_names[1][15] = ' ';
                } else {
                    wtact_drop_names[1][15] = tens + '0';
                }
                wtact_drop_names[1][16] = ones + '0';
                info.name = wtact_drop_names[1];
                info.amount = work->drop_count;
            }
        }
        break;
    case 2:
        if (D_800B7534.ammo[1] < 0) {
            info.name = wtact_drop_names[0];
            info.kind = 4;
            info.id = 13;
            info.amount = 1;
        } else {
            info.name = wtact_drop_names[2];
            info.kind = 2;
            info.id = 1;
            info.amount = 25;
        }
        break;
    case 3:
        return;
    }
    info.timer = 450;
    if (work->drops_on == 1) {
        item_drop(&ctrl->pos, &step, &info);
    }
}

// A mark over its head for 30 frames (kind 0 also calls command_alarm).
void wtact_mark(watcher_work *work, int kind)
{
    MATRIX *head;

    if (work->ctrl.map->bits & map_shown) {
        head = &work->body.head.objs->parts[6].world;
        if (kind == 0) {
            command_alarm(&work->ctrl.pos, 16);
        }
        if (work->mark_time) {
            actor_destroy_listed(work->mark);
        }
        work->mark = mark_show(head, kind);
        work->mark_time = 30;
    }
}

// Footsteps on two frames of walking and running, sounds 160 to 167 by slot.
void wtact_steps(watcher_work *work)
{
    int first;
    int second;
    int action;
    int frame;

    if (command_steps_on[0]) {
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
}

// Breath at its head: on frames of three poses, else every 64 frames, slot by slot.
void wtact_breath(watcher_work *work)
{
    int f;

    if (command.phase == 1) {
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

void wtact_sight_line(watcher_work *work)
{
    if (work->sight == 2) {
        l_sight_new(&gamed_player_pos, &work->ctrl.pos, 143);
    }
}

// A shot from the FAMAS, its damage by var_link[1]; the task ends itself.
void wtact_fire(watcher_work *work)
{
    SVECTOR rot;
    MATRIX m;
    MATRIX *hand;
    int damage;

    rot = zero_vector;
    rot.vz = rand_below(128);
    hand = &work->body.head.objs->parts[4].world;
    geom_set_matrix(hand);
    geom_move(&wtact_muzzle_at);
    geom_turn(&rot);
    rot.vx = rand_around(16) + 1024;
    rot.vz = 0;
    geom_turn(&rot);
    ReadRotMatrix(&m);
    switch (var_link[1]) {
    case 1:
        damage = 96;
        break;
    case 2:
    case 3:
        damage = 128;
        break;
    default:
        damage = 64;
        break;
    }
    if (gv_frame_count & 3) {
        bullet_new_full(0x100, &m, 2, 1, 0, 10, damage, 10000, 750);
    } else {
        bullet_new_full(0x1100, &m, 2, 1, 0, 10, damage, 10000, 750);
    }
    sound_play_kind(&work->ctrl.pos, 45, 1);
    anime_muzzle_smoke(hand, 0);
    anime_muzzle_flash(&m);
    wtact_queue_remove(work, wtact_fire);
}

int wtact_queue_add(watcher_work *work, int kind)
{
    int i;

    for (i = 0; i < 8; i++) {
        if (!work->tasks[i]) {
            work->tasks[i] = wtact_tasks[kind];
            return 1;
        }
    }
    return 0;
}

int wtact_queue_remove(watcher_work *work, watcher_task task)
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

void wtact_queue_run(watcher_work *work)
{
    int i;

    for (i = 0; i < 8; i++) {
        if (work->tasks[i]) {
            work->tasks[i](work);
        }
    }
}

// The cone on the radar: its direction, length and width.
void wtact_radar(watcher_work *work)
{
    work->ctrl.radar[0] = work->view_dir;
    work->ctrl.radar[1] = work->view_range;
    work->ctrl.radar[2] = work->view_width * 2;
    work->ctrl.radar[3] = 0;
}

// Hit (senses bit 2), or the f94C target reached (bits 2 and 3, unless gamed_flags has 0x1000 without 0x10).
// Not built: kept as assembly until it matches (open-items.md).
void wtact_sense_hits(watcher_work *work)
{
    if (work->senses_on & 4) {
        if (work->body_target->damaged & 6) {
            work->senses |= 4;
        } else if (work->f94C.damaged & 0x80) {
            work->f94C.damaged &= ~0x80;
            if ((gamed_flags & 0x1010) != 0x1000) {
                work->senses |= 0xC;
            }
        }
    }
}

// The noise of the frame heard (senses bit 0): 5 within 1500, 200 within command_noise_range, 100 by one slot only,
// 255 (a blast) in the blast's maps or in shown ones.
void wtact_sense_noise(watcher_work *work)
{
    control *ctrl;

    if (!(work->senses_on & 1)) {
        return;
    }
    if (work->doing & 0x68) {
        return;
    }
    ctrl = &work->ctrl;
    if (!gamed_noise_level) {
        return;
    }
    if (gamed_noise_level == 255) {
        if (!(work->ctrl.map->bits & gamed_blast_map)) {
            if (!(work->ctrl.map->bits & map_shown) || !(gamed_blast_map & map_shown)) {
                return;
            }
        }
    } else if (!(work->ctrl.map->bits & map_shown)) {
        return;
    }
    switch (gamed_noise_level) {
    case 5:
        if (vec_distance(&noise_pos, &ctrl->pos) < 1500) {
            work->senses |= 1;
        }
        break;
    case 200:
        if (vec_distance(&noise_pos, &ctrl->pos) < command_noise_range) {
            work->senses |= 1;
        }
        break;
    case 100:
        if (work->slot == command_noise_slot) {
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

// Seen near with gamed_flags' 0x1000 and not 0x10: where and how the player stood is kept (senses bit 1); standing
// so again within 1500 sets senses_kept bit 6, which is cleared on its look frame and added to senses.
void wtact_sense_player(watcher_work *work)
{
    if (!(work->senses_on & 2)) {
        return;
    }
    if (command.phase == 2 && command.phase_time == 300) {
        return;
    }
    if (command.tick % command.n_guards == work->slot) {
        work->senses_kept = 0;
    }
    if (work->sight == 2 && (gamed_flags & 0x1010) == 0x1000) {
        if (vec_distance(&work->seen_at, &gamed_player_pos) > 50 || work->seen_dir != control_list[0]->rot.vy) {
            if (command.phase == 1) {
                goto done;
            }
            work->seen_at = gamed_player_pos;
            work->seen_dir = control_list[0]->rot.vy;
            work->senses |= 2;
        } else if (vec_distance(&work->ctrl.pos, &gamed_player_pos) < 1500) {
            work->senses_kept |= 0x40;
        }
        work->senses_kept |= 0x80;
        work->sight = 0;
    }
done:
    work->senses |= work->senses_kept;
}

// Footprints ahead of it in its cone ('c'; senses bit 4).
void wtact_sense_prints(watcher_work *work)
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

void wtact_senses(watcher_work *work)
{
    work->senses = 0;
    wtact_sense_noise(work);
    if (command.phase != 1) {
        wtact_sense_hits(work);
        wtact_sense_player(work);
        wtact_sense_prints(work);
    }
}

// The alert, 0 to 255: up while seen near, down while seen far, falling unless just seen near in some player states.
void wtact_alert(watcher_work *work)
{
    switch (work->sight) {
    case 0:
        if (work->last_sight == 2 && !(gamed_flags & 0x2000000) && (gamed_flags & 0x40000002) && work->view_range) {
            work->alert = work->alert;
        } else {
            work->last_sight = 0;
            work->alert -= command_alert_fall;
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

// The player seen (sight): on its look frame, within command_range + 2000 and 2000 in height, in the cone or within
// 500, with no wall or target between; 2 within view_range, else 1. Item 10 hides the player unless 'b' is 'S'.
// Not built: kept as assembly until it matches (open-items.md).
void wtact_look(watcher_work *work)
{
    SVECTOR d;
    map_record *map;
    short *sight;
    int dir;
    int dist;
    int dy;

    vec_sub(&gamed_player_pos, &work->ctrl.pos, &d);
    dir = vec_dir(&d);
    work->player_dir = dir;
    dist = vec_length(&d);
    work->player_dist = dist;
    sight = &work->sight;
    if (dist == 0) {
        dist = 1;
    }
    dy = WTACT_ABS(gamed_player_pos.vy - work->ctrl.pos.vy);
    if (!(work->ctrl.map->bits & map_shown) || (gamed_flags & 0x2000002)) {
        work->sight = 0;
        return;
    }
    if (command.tick % command.n_guards == work->slot) {
        if (dist <= command_range + 2000 && dy <= 2000 &&
            (dist < 500 || angle_dist(work->view_dir, dir) < work->view_width)) {
            map = work->ctrl.map;
            if (!line_test(map->hzd, &gamed_player_pos, &work->ctrl.pos, 15, 4) &&
                !target_line_any(&work->ctrl.pos, &gamed_player_pos, map->bits, &d)) {
                if (work->view_range < dist) {
                    work->sight = 1;
                } else {
                    *sight = 2;
                }
            } else {
                work->sight = 0;
            }
        } else {
            work->sight = 0;
        }
    }
    if (snake_current_item() == 10 && work->fB79 != 83) {
        *sight = 0;
    }
}

// Each frame (watcher.c's act): looking, senses, alert and tasks while alive (actions below 49), then the states.
void wtact_think(watcher_work *work)
{
    if (work->act.action < 49) {
        wtact_radar(work);
        wtact_look(work);
        wtact_senses(work);
        wtact_alert(work);
        wtthink_run(work);
        wtact_queue_run(work);
    }
    wtact_run_states(work);
}

// Pushed (target class 8): walking or running, it turns to the push's direction or the opposite, odd and even
// slots the other way round, swapping every 256 frames.
void wtact_take_push(watcher_work *work)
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

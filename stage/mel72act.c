// Meryl's behaviour (wtact.c's, made hers): the states her work runs each frame, the poses beside them, what she
// senses, how alert she is, how long the player stares at her, and the tasks she runs every frame.
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "control.h"
#include "object.h"
#include "motion.h"
#include "target.h"
#include "homing.h"
#include "hzd.h"
#include "gcl.h"
#include "gamed.h"
#include "sound.h"
#include "strctrl.h"
#include "util.h"
#include "approach.h"
#include "geom.h"
#include "bullet.h"
#include "blood.h"
#include "anime.h"
#include "vibrate.h"
#include "line.h"
#include "smokefx.h"
#include "mark.h"
#include "statefx.h"
#include "meryl72.h"
#include "mel72act.h"
#include "mel72th7.h"
#include "mel72th9.h"

extern int GM_GameStatus;
extern int gv_frame_count;
extern int map_shown;
extern int player_action;
extern int gamed_alert_phase;
extern int gamed_over_state;
extern gm_object *player_object;
extern SVECTOR gamed_player_pos;
extern SVECTOR noise_pos;
extern SVECTOR zero_vector;
// In each stage's data:
extern short mel72act_actions[58];      // the body's actions, by the numbers act.action holds
extern SVECTOR mel72act_blow_at;        // (-200, 100, 900): the blow's place in front
extern SVECTOR mel72act_blow_at_2;      // (-200, -500, 600), and low
extern SVECTOR mel72act_blow_dir;       // (5, 0, 100): its push
extern SVECTOR mel72act_blow_dir_2;     // (0, 0, 0)
extern SVECTOR mel72act_blow_size;      // (400, 200, 400)
extern char mel72act_nokezori_text[];   // " nokezori end!!\n" (nokezori: reeling back)
extern unsigned char mel72act_vib_held[];       // {1, 4, 0, 0}
extern unsigned char mel72act_vib_held_2[];     // {255, 4, 0, 0}
extern SVECTOR mel72act_held_at;        // (-150, 0, 300): where she is kept, from the player
extern SVECTOR mel72act_blood_at;       // (0, 0, 100)
extern SVECTOR mel72act_blood_turn;     // (-1024, 0, 0)
extern SVECTOR mel72act_puff_at;        // (0, 0, 100)
extern SVECTOR mel72act_puff_turn;      // (-1024, 0, 0)
extern meryl72_task mel72act_tasks[5];  // mel72act_queue_add's kinds: none, none, the steps, a shot, the breath
extern SVECTOR mel72act_muzzle_at;      // (5, -500, 80), from the hand
extern char mel72act_noise_text[];      // "noise dis  =%d,\n"

int GM_ConfigMotionAdjust(gm_object *obj, SVECTOR *adjust);
int target_line_any(SVECTOR *a, SVECTOR *b, int map, SVECTOR *out);
void *grnad_e_new(control *ctrl, gm_object *body, int part, int *flags, SVECTOR *target, int unused);
void talk_mouth(int name, SVECTOR *rot);
void gamed_game_over(void);

void mel72act_thrown(meryl72_work *work, int time);
void mel72act_held(meryl72_work *work, int time);
void mel72act_damaged(meryl72_work *work, int time);
void mel72act_hurt(meryl72_work *work, int time);
void mel72act_stunned(meryl72_work *work, int time);
void mel72act_idle(meryl72_work *work, int time);
void mel72act_walk(meryl72_work *work, int time);
void mel72act_kneel(meryl72_work *work, int time);
void mel72act_watch(meryl72_work *work, int time);
void mel72act_punch(meryl72_work *work, int time);
void mel72act_wave(meryl72_work *work, int time);
void mel72act_punch_2(meryl72_work *work, int time);
void mel72act_punch_3(meryl72_work *work, int time);
void mel72act_face_a(meryl72_work *work, int time);
void mel72act_face_b(meryl72_work *work, int time);
void mel72act_face_c(meryl72_work *work, int time);
void mel72act_face_d(meryl72_work *work, int time);
void mel72act_face_e(meryl72_work *work, int time);
void mel72act_aim(meryl72_work *work, int time);
void mel72act_shoot(meryl72_work *work, int time);
void mel72act_shoot_3(meryl72_work *work, int time);
void mel72act_throw(meryl72_work *work, int time);
void mel72act_pause(meryl72_work *work, int time);
void mel72act_get_up(meryl72_work *work, int time);
void mel72act_roll(meryl72_work *work, int time);
void mel72act_rise(meryl72_work *work, int time);
void mel72act_dead(meryl72_work *work, int time);
void mel72act_look_left(meryl72_work *work, int time);
void mel72act_look_right(meryl72_work *work, int time);
void mel72act_pose_near(meryl72_work *work, int time);
void mel72act_pose_near_2(meryl72_work *work, int time);
void mel72act_pose_blind(meryl72_work *work, int time);
void mel72act_pose_blind_2(meryl72_work *work, int time);
void mel72act_pose(meryl72_work *work, int time);
void mel72act_pose_blind_3(meryl72_work *work, int time);
void mel72act_pose_doze(meryl72_work *work, int time);
void mel72act_blood(meryl72_work *work, int part, int mode);
void mel72act_puff(meryl72_work *work);
void mel72act_fire(meryl72_work *work);
int mel72act_queue_remove(meryl72_work *work, meryl72_task task);
void mel72act_run_states(meryl72_work *work);

#define MEL72ACT_ABS(x) ((x) < 0 ? -(x) : (x))

// A new state from its first frame; the turn's x and z cleared.
static __inline__ void mel72act_state(meryl72_work *work, meryl72_state fn)
{
    work->state = fn;
    work->time = 0;
    work->ctrl.turn.vz = 0;
    work->ctrl.turn.vx = 0;
}

static __inline__ void mel72act_action(meryl72_work *work, int n, int blend)
{
    work->act.action = n;
    GM_ConfigObjectAction(&work->body.head, mel72act_actions[n], 0, blend);
}

static __inline__ void mel72act_override(meryl72_work *work, int n, int blend, int mask)
{
    GM_ConfigObjectOverride(&work->body.head, mel72act_actions[n], 0, blend, mask);
}

// The sub state ends: its action goes.
static __inline__ void mel72act_end_sub(meryl72_work *work)
{
    mel72act_override(work, 0, 4, 0);
    work->sub = 0;
    work->sub_time = 0;
    work->ctrl.turn.vz = 0;
    work->ctrl.turn.vx = 0;
}

// A sub state, unless one runs already.
static __inline__ void mel72act_sub(meryl72_work *work, meryl72_state fn)
{
    if (!work->sub) {
        work->sub = fn;
        work->sub_time = 0;
    }
    work->ctrl.turn.vz = 0;
    work->ctrl.turn.vx = 0;
    GM_ConfigMotionAdjust(&work->body.head, 0);
}

// The 'z' option's procedure, run with n.
void mel72act_run_z(meryl72_work *work, int n)
{
    script_args args;
    int vals[4];

    if (work->z_proc >= 0) {
        args.argc = 1;
        args.argv = vals;
        vals[0] = n;
        GCL_ExecProc(work->z_proc, &args);
    }
}

// Grabbed (hit kind 36 throws her).
int mel72act_check_attack(meryl72_work *work)
{
    target *t;

    t = work->body_target;
    if (t->damaged & 2) {
        if (t->hit_kind == 36) {
            mel72act_state(work, mel72act_thrown);
        } else {
            mel72act_state(work, mel72act_held);
        }
        t->damaged = 0;
        return 1;
    }
    return 0;
}

int mel72act_damaged_20(meryl72_work *work)
{
    if (work->body_target->damaged & 0x20) {
        return 1;
    }
    return 0;
}

// Hit by a weapon: the damage reaction by its kind, her life down a share of the player's most; at none, the game
// over (with the 'z' procedure run with 1).
int mel72act_check_weapon(meryl72_work *work)
{
    target *t;

    t = work->body_target;
    if (t->damaged & 4) {
        switch (t->hit_kind) {
        case 3:
            t->hit_push = zero_vector;
            t->life -= var_link[12] / 48;
            if (t->f2A <= 0 || t->life <= 0) {
                work->act.damage = 1;
                mel72act_state(work, mel72act_damaged);
            } else {
                mel72act_state(work, mel72act_hurt);
            }
            break;
        case 4:
            work->act.damage = 0;
            t->life -= var_link[12] / 32;
            mel72act_state(work, mel72act_damaged);
            break;
        case 1:
            t->hit_push = zero_vector;
            if (t->life <= 0) {
                work->act.damage = 1;
                mel72act_state(work, mel72act_damaged);
            } else {
                mel72act_state(work, mel72act_hurt);
            }
            break;
        case 2:
            work->act.damage = 3;
            mel72act_state(work, mel72act_damaged);
            break;
        }
        t->taken = 0;
        t->damaged = 0;
        if (t->life <= 0 && gamed_over_state == 0 && var_link[11] > 0) {
            mel72act_run_z(work, 1);
            gamed_game_over();
            gamed_over_state = -2;
        }
        return 1;
    }
    return 0;
}

// While GM_GameStatus has 2 and her map is shown, she is stunned.
int mel72act_check_stun(meryl72_work *work)
{
    if (GM_GameStatus & 2) {
        if (work->ctrl.map->bits & map_shown) {
            mel72act_state(work, mel72act_stunned);
            return 1;
        }
        return 0;
    }
    return 0;
}

int mel72act_check_hits(meryl72_work *work)
{
    if (mel72act_check_weapon(work) || mel72act_check_attack(work) || mel72act_check_stun(work)) {
        work->body_target->class = 1;
        return 1;
    }
    return 0;
}

// wtact.c's: 1 if the wall's direction is 0 to 896 past dir, 2 if 1 to 896 short of it, else 0.
int mel72act_side(int dir, int wall)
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

// Part 5 turned up or down towards the player's head (256 at most) and across to the player (within 511).
void mel72act_aim_head(meryl72_work *work)
{
    int d;

    d = (ratan2(work->player_dist,
                player_object->objs->parts[6].world.t[1] - work->body.head.objs->parts[6].world.t[1]) & 0xFFF) - 1024;
    if (d > 256) {
        d = 256;
    } else if (d < -256) {
        d = -256;
    }
    work->adjust[5].vx = d;
    d = angle_diff_signed(work->ctrl.rot.vy, work->player_dir);
    if (d >= -511 && d <= 511) {
        work->adjust[5].vy = d;
    }
}

// ninjact.c's: the head's mouth with her voice.
void mel72act_mouth(meryl72_work *work)
{
    talk_mouth(work->ctrl.name, &work->adjust[6]);
}

// A blow: the f93C target 200 to her left, in front of her (n 0) or lower and nearer (else).
int mel72act_blow(meryl72_work *work, int n)
{
    SVECTOR push;
    SVECTOR at = mel72act_blow_at;
    SVECTOR at_2 = mel72act_blow_at_2;
    SVECTOR dir = mel72act_blow_dir;
    SVECTOR dir_2 = mel72act_blow_dir_2;
    SVECTOR size = mel72act_blow_size;
    target *t;

    t = &work->f93C;
    target_set(t, 4, 2, &size);
    geom_place(&work->ctrl.pos, &work->ctrl.rot);
    if (n == 0) {
        geom_rotate(&dir, &push, 1);
        target_set_weapon(t, 0, 2, 16, 1, &push);
        geom_transform(&at, &t->center, 1);
    } else {
        geom_rotate(&dir_2, &push, 1);
        target_set_weapon(t, 0, 2, 16, 1, &push);
        geom_transform(&at_2, &t->center, 1);
    }
    return target_damage(t);
}

// 1 when the player is low: with the body armour (item 8) under 9 life, else under 17 unless a ration (item
// 13) is held and not frozen (var_link[69]).
int mel72act_player_low(meryl72_work *work)
{
    int item;

    item = D_800B7534.item;
    if (item != 8) {
        if (var_link[11] < 17) {
            if (item != 13 || var_link[69] == 1) {
                return 1;
            }
            return 0;
        }
    } else if (var_link[11] < 9) {
        return 1;
    }
    return 0;
}

// The orders' bits: a sub state (0), or a state (1); the first bit set wins.
int mel72act_orders(meryl72_work *work)
{
    int orders;

    orders = work->orders;
    if (orders & 1) {
        mel72act_sub(work, mel72act_look_left);
        return 0;
    }
    if (orders & 2) {
        mel72act_sub(work, mel72act_look_right);
        return 0;
    }
    if (orders & 4) {
        mel72act_sub(work, mel72act_pose_near);
        return 0;
    }
    if (orders & 0x2000) {
        mel72act_sub(work, mel72act_pose_near_2);
        return 0;
    }
    if (orders & 0x40) {
        mel72act_sub(work, mel72act_pose_blind);
        return 0;
    }
    if (orders & 0x80) {
        mel72act_sub(work, mel72act_pose_blind_2);
        return 0;
    }
    if (orders & 0x400) {
        mel72act_sub(work, mel72act_pose);
        return 0;
    }
    if (orders & 0x800) {
        mel72act_sub(work, mel72act_pose_blind_3);
        return 0;
    }
    if (orders & 0x200) {
        mel72act_sub(work, mel72act_pose_doze);
        return 0;
    }
    if (orders & 0x100) {
        mel72act_state(work, mel72act_kneel);
        return 1;
    }
    if (orders & 0x20) {
        mel72act_state(work, mel72act_watch);
        return 1;
    }
    if (orders & 0x400000) {
        mel72act_state(work, mel72act_punch);
        return 1;
    }
    if (orders & 0x4000) {
        mel72act_state(work, mel72act_wave);
        return 1;
    }
    if (orders & 0x800000) {
        mel72act_state(work, mel72act_punch_2);
        return 1;
    }
    if (orders & 0x1000000) {
        mel72act_state(work, mel72act_punch_3);
        return 1;
    }
    if (orders & 0x2000000) {
        mel72act_state(work, mel72act_face_a);
        return 1;
    }
    if (orders & 0x4000000) {
        mel72act_state(work, mel72act_face_b);
        return 1;
    }
    if (orders & 0x20000000) {
        mel72act_state(work, mel72act_face_c);
        return 1;
    }
    if (orders & 0x10000000) {
        mel72act_state(work, mel72act_face_d);
        return 1;
    }
    if (orders & 0x40000000) {
        mel72act_state(work, mel72act_face_e);
        return 1;
    }
    if (orders & 0x30000) {
        mel72act_state(work, mel72act_aim);
        return 1;
    }
    return 0;
}

// Standing, turning to goal_dir; she walks once facing it.
void mel72act_idle(meryl72_work *work, int time)
{
    work->doing = 1;
    work->view_range = 4000;
    if (time == 0) {
        mel72act_action(work, 0, 4);
        GM_ConfigMotionAdjust(&work->body.head, work->adjust);
    }
    if (mel72act_check_hits(work) || mel72act_orders(work)) {
        mel72act_end_sub(work);
        return;
    }
    if (work->goal_dir >= 0) {
        if (angle_dist(work->ctrl.rot.vy, work->goal_dir) < 256) {
            if (work->run & 1) {
                mel72act_action(work, 2, 4);
            } else {
                mel72act_action(work, 1, 4);
            }
            mel72act_state(work, mel72act_walk);
        } else {
            work->ctrl.turn.vy = work->goal_dir;
        }
    }
    work->view_dir = work->ctrl.rot.vy;
    work->body_target->class |= 0x9E;
}

// Walking (action 1) or running (2, with run's bit 0) towards goal_dir, along a wall she touches.
void mel72act_walk(meryl72_work *work, int time)
{
    control *ctrl;
    SVECTOR *walls;
    int dir;
    int action;
    int wall;
    int wall2;
    int n;

    work->doing = 1;
    work->view_range = 4000;
    if (mel72act_check_hits(work)) {
        mel72act_end_sub(work);
        return;
    }
    if (mel72act_orders(work)) {
        mel72act_end_sub(work);
        return;
    }
    wall = -1;
    ctrl = &work->ctrl;
    dir = work->goal_dir;
    action = work->act.action;
    walls = work->ctrl.walls;
    if ((work->run & 1) && action != 2) {
        mel72act_action(work, 2, 4);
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
        mel72act_state(work, mel72act_idle);
        mel72act_end_sub(work);
        return;
    }
    switch (mel72act_side(dir, wall)) {
    case 1:
        dir = (wall - 1024) & 0xFFF;
        break;
    case 2:
        dir = (wall + 1024) & 0xFFF;
        break;
    }
    if (work->body.head.objs->on_screen == 0) {
        ctrl->rot.vy = dir;
    }
    ctrl->turn.vy = dir;
    work->view_dir = approach_angle_quarter(work->view_dir, work->ctrl.rot.vy);
    work->body_target->class |= 0x9E;
}

// Kneeling (action 41, damage kind 4) until the action ends, then getting up (mel72act_get_up).
void mel72act_kneel(meryl72_work *work, int time)
{
    if (time == 0) {
        work->act.damage = 4;
        mel72act_action(work, 41, 4);
    }
    if (mel72act_check_hits(work)) {
        return;
    }
    if (work->body.head.action_state) {
        work->fAD4 = 0;
        mel72act_state(work, mel72act_get_up);
    }
}

// Facing the player (action 21) while the orders have 0x20.
void mel72act_watch(meryl72_work *work, int time)
{
    work->doing = 1;
    work->body_target->class |= 0x9E;
    work->view_range = 4000;
    if (time == 0) {
        mel72act_action(work, 21, 4);
    }
    if (mel72act_check_hits(work)) {
        return;
    }
    if (work->body.head.action_state || !(work->orders & 0x20)) {
        mel72act_state(work, mel72act_idle);
    } else {
        work->ctrl.turn.vy = work->player_dir;
    }
}

// A punch (action 28, GM_GameStatus 0x10000000 meanwhile): the player turned to face her at frame 1, the sounds
// at 98, the blow at 101 (its sound, and the 'z' procedure with 2 when the player is low); then idle (report 3).
void mel72act_punch(meryl72_work *work, int time)
{
    work->view_range = 4000;
    work->doing |= 9;
    if (time == 0) {
        GM_GameStatus |= 0x10000000;
        mel72act_action(work, 28, 4);
    }
    if (time == 1) {
        gamed_player_control->turn.vy = (work->player_dir + 2048) & 0xFFF;
    }
    if (time == 98) {
        sound_play_at(&work->ctrl.pos, 56);
        if (work->s == 0) {
            sound_play_at(&work->ctrl.pos, 189);
        } else {
            sound_play_at(&work->ctrl.pos, 199);
        }
    }
    if (time == 101 && mel72act_blow(work, 0)) {
        if (work->s == 0) {
            sound_play_at(&work->ctrl.pos, 176);
        } else {
            sound_play_at(&work->ctrl.pos, 200);
        }
        if (mel72act_player_low(work)) {
            mel72act_run_z(work, 2);
        }
    }
    if (work->body.head.action_state) {
        work->report = 3;
        mel72act_state(work, mel72act_idle);
        GM_GameStatus &= ~0x10000000;
    } else {
        work->ctrl.turn.vy = work->player_dir;
    }
}

// A wave (action 13; sound 193 at frame 30), facing the player; then idle (report 3).
void mel72act_wave(meryl72_work *work, int time)
{
    work->view_range = 4000;
    work->doing |= 9;
    if (time == 0) {
        mel72act_action(work, 13, 4);
    }
    if (time == 30) {
        sound_play_kind(&work->ctrl.pos, 193, 1);
    }
    if (work->body.head.action_state) {
        work->report = 3;
        mel72act_state(work, mel72act_idle);
    } else {
        work->ctrl.turn.vy = work->player_dir;
    }
}

// The item taken from the player (action 31; at 90 D_800B7534's item -1, sound 20), then the punch (action 28 at
// 95, the player turned to face her; the sounds at 193, the blow at 196); then idle (report 3).
void mel72act_punch_3(meryl72_work *work, int time)
{
    int start;

    work->view_range = 4000;
    work->doing |= 9;
    if (time == 0) {
        GM_GameStatus |= 0x10000000;
        mel72act_action(work, 31, 4);
    }
    if (time == 90) {
        D_800B7534.item = -1;
        sound_play_at(&work->ctrl.pos, 20);
    }
    if (time == 95) {
        gamed_player_control->turn.vy = (work->player_dir + 2048) & 0xFFF;
    }
    start = 95;
    if (time == start) {
        mel72act_action(work, 28, 4);
    }
    if (time == 193) {
        sound_play_at(&work->ctrl.pos, 56);
        if (work->s == 0) {
            sound_play_at(&work->ctrl.pos, 189);
        } else {
            sound_play_at(&work->ctrl.pos, 199);
        }
    }
    if (time == start + 101 && mel72act_blow(work, 0)) {
        if (work->s == 0) {
            sound_play_at(&work->ctrl.pos, 176);
        } else {
            sound_play_at(&work->ctrl.pos, 200);
        }
        if (mel72act_player_low(work)) {
            mel72act_run_z(work, 2);
        }
    }
    if (time > start && work->body.head.action_state) {
        work->report = 3;
        mel72act_state(work, mel72act_idle);
        GM_GameStatus &= ~0x10000000;
    } else {
        work->ctrl.turn.vy = work->player_dir;
    }
}

// A punch (actions 28, then 29 at 50; GM_GameStatus 0x10000000 meanwhile): the sounds at 63, the lower blow at
// 67 (sound 53, and the 'z' procedure with 2 when the player is low); then idle (report 3).
void mel72act_punch_2(meryl72_work *work, int time)
{
    work->view_range = 4000;
    work->doing |= 9;
    if (time == 0) {
        GM_GameStatus |= 0x10000000;
        mel72act_action(work, 28, 4);
    }
    if (time == 50) {
        mel72act_action(work, 29, 4);
    }
    if (time == 63) {
        sound_play_at(&work->ctrl.pos, 56);
        if (work->s == 0) {
            sound_play_at(&work->ctrl.pos, 189);
        } else {
            sound_play_at(&work->ctrl.pos, 199);
        }
    }
    if (time == 67 && mel72act_blow(work, 1)) {
        sound_play_at(&work->ctrl.pos, 53);
        if (mel72act_player_low(work)) {
            mel72act_run_z(work, 2);
        }
    }
    if (time > 50 && work->body.head.action_state) {
        work->report = 3;
        mel72act_state(work, mel72act_idle);
        GM_GameStatus &= ~0x10000000;
    } else {
        work->ctrl.turn.vy = work->player_dir;
    }
}

// Action 9, facing the player, while the orders have 0x2000000; else the orders, or idle.
void mel72act_face_a(meryl72_work *work, int time)
{
    int orders;

    orders = work->orders;
    work->doing = 1;
    work->view_range = 4000;
    if (time == 0) {
        mel72act_action(work, 9, 4);
    }
    if (mel72act_check_hits(work)) {
        return;
    }
    if (!(orders & 0x2000000)) {
        if (!mel72act_orders(work)) {
            mel72act_state(work, mel72act_idle);
        }
    } else {
        work->ctrl.turn.vy = work->player_dir;
        work->view_dir = work->ctrl.rot.vy;
        work->body_target->class |= 0x9E;
    }
}

// Action 10, the same with 0x4000000.
void mel72act_face_b(meryl72_work *work, int time)
{
    int orders;

    orders = work->orders;
    work->doing = 1;
    work->view_range = 4000;
    if (time == 0) {
        mel72act_action(work, 10, 4);
    }
    if (mel72act_check_hits(work)) {
        return;
    }
    if (!(orders & 0x4000000)) {
        if (!mel72act_orders(work)) {
            mel72act_state(work, mel72act_idle);
        }
    } else {
        work->ctrl.turn.vy = work->player_dir;
        work->view_dir = work->ctrl.rot.vy;
        work->body_target->class |= 0x9E;
    }
}

// Action 11, the same with 0x20000000.
void mel72act_face_c(meryl72_work *work, int time)
{
    int orders;

    orders = work->orders;
    work->doing = 1;
    work->view_range = 4000;
    if (time == 0) {
        mel72act_action(work, 11, 4);
    }
    if (mel72act_check_hits(work)) {
        return;
    }
    if (!(orders & 0x20000000)) {
        if (!mel72act_orders(work)) {
            mel72act_state(work, mel72act_idle);
        }
    } else {
        work->ctrl.turn.vy = work->player_dir;
        work->view_dir = work->ctrl.rot.vy;
        work->body_target->class |= 0x9E;
    }
}

// Action 31, facing the player until the action ends (unless the orders start another).
void mel72act_face_d(meryl72_work *work, int time)
{
    work->doing = 1;
    work->view_range = 4000;
    if (time == 0) {
        mel72act_action(work, 31, 4);
    }
    if (mel72act_check_hits(work) || mel72act_orders(work)) {
        return;
    }
    if (work->body.head.action_state) {
        mel72act_state(work, mel72act_idle);
    } else {
        work->ctrl.turn.vy = work->player_dir;
        work->view_dir = work->ctrl.rot.vy;
        work->body_target->class |= 0x9E;
    }
}

// Action 12, the same.
void mel72act_face_e(meryl72_work *work, int time)
{
    work->doing = 1;
    work->view_range = 4000;
    if (time == 0) {
        mel72act_action(work, 12, 4);
    }
    if (mel72act_check_hits(work) || mel72act_orders(work)) {
        return;
    }
    if (work->body.head.action_state) {
        mel72act_state(work, mel72act_idle);
    } else {
        work->ctrl.turn.vy = work->player_dir;
        work->view_dir = work->ctrl.rot.vy;
        work->body_target->class |= 0x9E;
    }
}

// The turn kept while the player is within 767 of her heading, else the player's direction.
int mel72act_aim_dir(meryl72_work *work)
{
    int d;

    d = angle_diff_signed(work->ctrl.rot.vy, work->player_dir);
    if (d >= -767 && d <= 767) {
        return work->ctrl.turn.vy;
    }
    return work->player_dir;
}

// Aiming at the player (action 3 with the orders' 0x10000, else 5) while the orders have 0x30000: a shot with
// 0x40000, three with 0x80000, a grenade with 0x100000 or 0x200000.
void mel72act_aim(meryl72_work *work, int time)
{
    int orders;

    work->doing = 1;
    work->body_target->class |= 0x9E;
    orders = work->orders;
    work->view_range = 4000;
    if (time == 0) {
        if (orders & 0x10000) {
            mel72act_action(work, 3, 4);
        } else {
            mel72act_action(work, 5, 4);
        }
        GM_ConfigMotionAdjust(&work->body.head, work->adjust);
    }
    mel72act_aim_head(work);
    if (mel72act_check_hits(work)) {
        work->adjust[5].vx = 0;
        work->adjust[5].vy = 0;
        return;
    }
    if (!(orders & 0x30000)) {
        work->adjust[5].vx = 0;
        work->adjust[5].vy = 0;
        mel72act_state(work, mel72act_idle);
        return;
    }
    if (orders & 0x40000) {
        mel72act_state(work, mel72act_shoot);
        return;
    }
    if (orders & 0x80000) {
        mel72act_state(work, mel72act_shoot_3);
        return;
    }
    if (orders & 0x100000) {
        mel72act_state(work, mel72act_throw);
        return;
    }
    if (orders & 0x200000) {
        mel72act_state(work, mel72act_throw);
        return;
    }
    work->ctrl.turn.vy = mel72act_aim_dir(work);
    work->view_dir = work->ctrl.rot.vy + work->adjust[5].vy;
}

// One shot (action 4, the task mel72act_fire), then back to aiming.
void mel72act_shoot(meryl72_work *work, int time)
{
    work->doing = 1;
    work->body_target->class |= 0x9E;
    work->view_range = 4000;
    if (time == 0) {
        mel72act_action(work, 4, 0);
        mel72act_queue_add(work, 3);
        GM_ConfigMotionAdjust(&work->body.head, work->adjust);
    }
    work->ctrl.turn.vy = work->player_dir;
    if (mel72act_check_hits(work)) {
        return;
    }
    mel72act_state(work, mel72act_aim);
}

// Three shots (action 6 at frames 2, 4 and 6), turned 256 one way at 1 and 7 and back at 3 and 5; aiming again
// when the action ends.
void mel72act_shoot_3(meryl72_work *work, int time)
{
    SVECTOR *rot;

    work->doing = 1;
    work->body_target->class |= 0x9E;
    work->view_range = 4000;
    if (time == 0) {
        GM_ConfigMotionAdjust(&work->body.head, work->adjust);
    }
    rot = &work->ctrl.rot;
    if (time == 1 || time == 7) {
        work->ctrl.rot.vy = (work->ctrl.rot.vy - 256) & 0xFFF;
    }
    if (time == 3 || time == 5) {
        rot->vy = (rot->vy + 256) & 0xFFF;
    }
    if (time == 2 || time == 4 || time == 6) {
        mel72act_action(work, 6, 0);
        mel72act_queue_add(work, 3);
    }
    if (mel72act_check_hits(work)) {
        return;
    }
    if (work->body.head.action_state) {
        mel72act_state(work, mel72act_aim);
    }
    work->ctrl.rot.vy = rot->vy;
}

// A grenade (grnad_e.c) at the player (action 7): let go at 45 (grenade_bits 4); aiming again when the action ends.
void mel72act_throw(meryl72_work *work, int time)
{
    work->doing = 1;
    work->body_target->class |= 0x9E;
    work->view_range = 4000;
    if (time == 0) {
        mel72act_action(work, 7, 4);
        work->grenade = grnad_e_new(&work->ctrl, &work->body.head, 9, &work->grenade_bits, &gamed_player_pos, 2);
    }
    if (time >= 5) {
        work->grenade_bits |= 1;
    }
    if (time == 17) {
        sound_play_at(&work->ctrl.pos, 44);
    }
    if (time == 45) {
        work->grenade_bits |= 4;
    }
    if (mel72act_check_hits(work)) {
        GV_DestroyActor(work->grenade);
        return;
    }
    if (work->body.head.action_state) {
        GV_DestroyActor(work->grenade);
        mel72act_state(work, mel72act_aim);
    }
}

// Action 24, then idle.
void mel72act_pause(meryl72_work *work, int time)
{
    work->body_target->class |= 0x9E;
    if (time == 0) {
        mel72act_action(work, 24, 4);
    }
    if (mel72act_check_hits(work)) {
        return;
    }
    if (work->body.head.action_state) {
        mel72act_state(work, mel72act_idle);
    }
}

// Thrown by the player (action 36, damage kind 7, report 1): her f8F4 target strikes from 8 to 19, the sounds at 24;
// turned by the throw until then, getting up when the action ends.
void mel72act_thrown(meryl72_work *work, int time)
{
    control *ctrl;
    target *t;

    t = work->body_target;
    ctrl = &work->ctrl;
    work->act.no_walls = 0;
    if (time == 0) {
        work->report = 1;
        work->act.damage = 7;
        mel72act_action(work, 36, 4);
    }
    if (time >= 8 && time < 20) {
        GM_MoveTarget(&work->f8F4, &ctrl->pos);
        target_damage(&work->f8F4);
    }
    if (time == 24) {
        if (work->s == 0) {
            sound_play_at(&ctrl->pos, 195);
        } else {
            sound_play_at(&ctrl->pos, 194);
        }
        sound_play_at(&ctrl->pos, 51);
    }
    if (work->body.head.action_state) {
        mel72act_state(work, mel72act_get_up);
    }
    if (time < 24) {
        ctrl->turn = *t->f1C;
    }
}

// Kept in front of the player, mel72act_held_at from it.
void mel72act_follow(meryl72_work *work)
{
    SVECTOR at;

    work->ctrl.turn = gamed_player_control->rot;
    geom_place(&gamed_player_pos, &gamed_player_control->rot);
    geom_transform(&mel72act_held_at, &at, 1);
    vec_sub(&at, &work->ctrl.pos, &work->ctrl.step);
}

// Held by the player (report 1): its actions 7 and 13 (hers 32, then 30), 38 (33) and 39 (killed); let go by any
// other. Her voice at each new f2A; at no life the game over (the 'z' procedure with 1).
void mel72act_held(meryl72_work *work, int time)
{
    target *t;
    int action;

    t = work->body_target;
    action = work->act.action;
    work->act.no_walls = 0;
    if (time == 0) {
        work->report = 1;
        work->fAEA = t->f2A;
        work->held_time = 0;
        if (work->s == 0) {
            sound_play_at(&work->ctrl.pos, 190);
        } else {
            sound_play_at(&work->ctrl.pos, 196);
        }
    }
    if (work->fAEA != t->f2A) {
        if (work->s == 0) {
            sound_play_at(&work->ctrl.pos, 190);
        } else {
            sound_play_at(&work->ctrl.pos, 196);
        }
        work->fAEA = t->f2A;
    }
    if (t->damaged & 4) {
        mel72act_blood(work, 5, 0);
        if (work->s == 0) {
            sound_play_at(&work->ctrl.pos, 195);
        } else {
            sound_play_at(&work->ctrl.pos, 194);
        }
        t->hit_push = zero_vector;
        t->taken = 0;
        t->damaged = 0;
        if (t->life <= 0) {
            work->act.damage = 6;
            t->side = 2;
            if (gamed_over_state == 0 && var_link[11] > 0) {
                mel72act_run_z(work, 1);
                gamed_game_over();
                gamed_over_state = -2;
            }
            mel72act_state(work, mel72act_damaged);
            t->attacked = 0;
        }
    }
    switch (player_action) {
    case 7:
    case 13:
        if (action != 32 && action != 30) {
            t->side = 1;
            mel72act_action(work, 32, 4);
            work->held_time = 0;
        }
        if (work->held_time == 50 && t->f2A > 0) {
            mel72act_action(work, 30, 4);
        }
        if (action == 30 && !(work->held_time & 7)) {
            vibrate_new_pattern(mel72act_vib_held, 1);
            vibrate_new_pattern(mel72act_vib_held_2, 2);
        }
        work->ctrl.turn = gamed_player_control->rot;
        mel72act_follow(work);
        work->held_time++;
        break;
    case 38:
        if (action != 33) {
            t->side = 1;
            mel72act_action(work, 33, 4);
        }
        work->ctrl.turn = gamed_player_control->rot;
        mel72act_follow(work);
        break;
    case 39:
        work->act.damage = 5;
        t->side = 2;
        t->life = 0;
        if (gamed_over_state == 0 && var_link[11] > 0) {
            mel72act_run_z(work, 1);
            gamed_game_over();
            gamed_over_state = -2;
        }
        mel72act_state(work, mel72act_damaged);
        return;
    default:
        work->act.damage = 6;
        t->side = 2;
        mel72act_state(work, mel72act_damaged);
        return;
    }
    if (work->player_dist > 800) {
        t->attacked = 0;
    }
    work->body_target->class |= 0x14;
    work->view_dir = work->ctrl.rot.vy;
}

// Action 44, then dead.
void mel72act_fall_dead(meryl72_work *work, int time)
{
    if (time == 0) {
        mel72act_action(work, 44, 4);
    }
    if (work->body.head.action_state) {
        mel72act_state(work, mel72act_dead);
    }
}

// Stunned (GM_GameStatus 2; action 37, report 1, her f2A 0, a stream stopped): at 10 action 38 (damage kind 2), the
// sounds at 58 and 84; from 60 getting up when the action ends.
void mel72act_stunned(meryl72_work *work, int time)
{
    control *ctrl;
    int start;

    ctrl = &work->ctrl;
    work->act.no_walls = 0;
    work->view_range = 0;
    if (time == 0) {
        work->report = 1;
        mel72act_action(work, 37, 4);
        work->body_target->f2A = 0;
        if (strctrl_status() != -1) {
            GM_StreamPlayStop();
        }
    }
    if (mel72act_check_hits(work)) {
        return;
    }
    start = 10;
    if (time == start) {
        work->act.damage = 2;
        mel72act_action(work, 38, 4);
    } else {
        work->body_target->class |= 0x9E;
    }
    if (time == start + 48) {
        sound_play_at(&ctrl->pos, 81);
    }
    if (time == start + 74) {
        sound_play_at(&ctrl->pos, 51);
    }
    if (time >= start + 50 && work->body.head.action_state) {
        mel72act_state(work, mel72act_get_up);
    }
}

// Down (action 47, 45 or 46 by the damage kind): with no f2A left, f2A 7 and stars at her head for 150
// frames, else 10; then rising (f2A back to fB08), or rolling over when the target is hit by 0x20.
void mel72act_get_up(meryl72_work *work, int time)
{
    SVECTOR v;
    target *t;

    if (time == 0) {
        if (work->act.damage < 4) {
            if (work->act.damage == 1) {
                mel72act_action(work, 47, 4);
            } else {
                mel72act_action(work, 45, 4);
            }
        } else {
            mel72act_action(work, 46, 4);
        }
        t = work->body_target;
        if (t->f2A <= 0) {
            t->f2A = 7;
            v.vx = work->body.head.objs->parts[6].world.t[0];
            v.vy = work->body.head.objs->parts[6].world.t[1];
            v.vz = work->body.head.objs->parts[6].world.t[2];
            statefx_stars(&v);
            work->fAEA = 150;
        } else {
            work->fAEA = 10;
        }
    }
    if (mel72act_damaged_20(work)) {
        mel72act_state(work, mel72act_roll);
        return;
    }
    if (work->fAEA < time) {
        t = work->body_target;
        if (t->f2A <= 0) {
            t->f2A = work->fB08;
        }
        mel72act_state(work, mel72act_rise);
    } else {
        work->body_target->class |= 0x22;
    }
}

// Rolled over while down (action 52, or 53 from damage kind 4 on; sound 54), then dead.
void mel72act_roll(meryl72_work *work, int time)
{
    if (time == 0) {
        if (work->act.damage < 4) {
            mel72act_action(work, 52, 4);
        } else {
            mel72act_action(work, 53, 4);
        }
        sound_play_at(&work->ctrl.pos, 54);
    }
    if (work->body.head.action_state) {
        mel72act_state(work, mel72act_dead);
    }
}

// Rising (actions 48 to 51 by the damage kind and whether she was dizzy), then idle (safe_time 30, report 2).
void mel72act_rise(meryl72_work *work, int time)
{
    work->act.no_walls = 0;
    if (time == 0) {
        if (work->act.damage < 4) {
            if (work->fAEA == 150) {
                mel72act_action(work, 50, 4);
            } else {
                mel72act_action(work, 48, 4);
            }
        } else if (work->fAEA == 150) {
            mel72act_action(work, 51, 4);
        } else {
            mel72act_action(work, 49, 4);
        }
    }
    if (work->body.head.action_state) {
        work->safe_time = 30;
        mel72act_state(work, mel72act_idle);
        work->report = 2;
    }
}

// Hurt (action 20, report 1): her voice, a puff for hit kind 3 (sound 52), else blood; then idle (safe_time 30,
// report 2).
void mel72act_hurt(meryl72_work *work, int time)
{
    target *t;

    work->act.no_walls = 0;
    work->view_range = 4000;
    if (mel72act_check_hits(work)) {
        return;
    }
    t = work->body_target;
    if (time == 0) {
        work->report = 1;
        mel72act_action(work, 20, 4);
        if (work->s == 0) {
            sound_play_at(&work->ctrl.pos, 195);
        } else {
            sound_play_at(&work->ctrl.pos, 194);
        }
        if (t->hit_kind == 3) {
            sound_play_at(&work->ctrl.pos, 52);
            mel72act_puff(work);
        } else {
            mel72act_blood(work, 5, 0);
        }
    }
    if (work->body.head.action_state) {
        work->safe_time = 30;
        work->report = 2;
        printf(mel72act_nokezori_text);
        mel72act_state(work, mel72act_idle);
    }
    work->body_target->class |= 0x9E;
}

// The damage reaction by act.damage (report 1, her voice, blood): pushed by the hit, f8F4 striking for kinds 0, 3, 4;
// at no life a death stream (sounds[voice]) at frame 2 with GM_GameStatus 0x10000000. Then dead, or down.
void mel72act_damaged(meryl72_work *work, int time)
{
    meryl72_act_info *act;
    SVECTOR *pos;
    int voice;

    voice = 15;
    act = &work->act;
    work->act.no_walls = 0;
    work->ctrl.step = work->body_target->hit_push;
    pos = &work->ctrl.pos;
    if (time == 0) {
        work->report = 1;
        switch (work->act.damage) {
        case 0:
            sound_play_at(pos, 52);
            mel72act_action(work, 40, 4);
            if (work->s == 0) {
                sound_play_at(pos, 195);
            } else {
                sound_play_at(pos, 194);
            }
            mel72act_blood(work, 5, 0);
            work->fAEA = 17;
            voice = 16;
            break;
        case 1:
            mel72act_action(work, 43, 4);
            if (work->body_target->life <= 0) {
                if (work->s == 0) {
                    sound_play_at(pos, 196);
                } else {
                    sound_play_at(pos, 195);
                }
                if (D_800B7534.weapon == 9) {
                    mel72act_blood(work, 6, 2);
                } else {
                    mel72act_blood(work, 6, 1);
                }
                if (work->body_target->hit_kind == 3) {
                    sound_play_at(&work->ctrl.pos, 52);
                }
            } else {
                if (work->s == 0) {
                    sound_play_at(pos, 195);
                } else {
                    sound_play_at(pos, 194);
                }
                mel72act_blood(work, 5, 0);
            }
            work->fAEA = 46;
            voice = 15;
            break;
        case 4:
            if (work->s == 0) {
                sound_play_at(pos, 195);
            } else {
                sound_play_at(pos, 194);
            }
            voice = 15;
            mel72act_action(work, 41, 4);
            mel72act_blood(work, 5, 0);
            work->fAEA = 14;
            break;
        case 3:
            if (work->s == 0) {
                sound_play_at(pos, 195);
            } else {
                sound_play_at(pos, 194);
            }
            voice = 17;
            mel72act_action(work, 42, 4);
            mel72act_blood(work, 5, 0);
            work->fAEA = 22;
            break;
        case 5:
            if (work->s == 0) {
                sound_play_at(pos, 191);
            } else {
                sound_play_at(pos, 197);
            }
            voice = 15;
            sound_play_at(pos, 144);
            mel72act_action(work, 34, 4);
            work->fAEA = 67;
            break;
        case 6:
            mel72act_action(work, 35, 4);
            voice = 16;
            work->fAEA = 15;
            break;
        }
        if (strctrl_status() != -1) {
            GM_StreamPlayStop();
        }
    }
    if (time == 2 && work->body_target->life <= 0) {
        GM_GameStatus |= 0x10000000;
        if (strctrl_status() == -1) {
            VoxStream(work->sounds[voice], 0);
        }
    }
    switch (act->damage) {
    case 1:
        if (time == 24) {
            sound_play_at(&work->ctrl.pos, 81);
        }
        break;
    case 0:
    case 3:
    case 4:
        if (time >= 7 && time < 30) {
            GM_MoveTarget(&work->f8F4, &work->ctrl.pos);
            target_damage(&work->f8F4);
        }
        break;
    case 5:
        break;
    }
    if (time >= 17 && work->ctrl.level_hit) {
        work->ctrl.step = zero_vector;
    }
    if (time == work->fAEA) {
        sound_play_at(&work->ctrl.pos, 51);
    }
    if (work->body.head.action_state) {
        work->act.no_walls = 1;
        work->body_target->hit_push = zero_vector;
        if (work->body_target->life <= 0) {
            mel72act_state(work, mel72act_dead);
        } else {
            mel72act_state(work, mel72act_get_up);
        }
    }
}

// Dead (actions 54 to 56 by the damage kind; her control's attribute 0 and her target's class 1): after 32 frames,
// with no stream, a game over waiting (-2) goes on (1); at 600 the game over.
void mel72act_dead(meryl72_work *work, int time)
{
    if (time == 0) {
        if (work->act.damage < 4) {
            if (work->act.damage == 1) {
                mel72act_action(work, 56, 4);
            } else {
                mel72act_action(work, 54, 4);
            }
        } else {
            mel72act_action(work, 55, 4);
        }
        GM_ConfigControlAttribute(&work->ctrl, 0);
        work->body_target->class = 1;
    }
    if (time > 32 && strctrl_status() == -1 && gamed_over_state == -2) {
        gamed_over_state = 1;
    }
    if (time == 600) {
        gamed_over_state = 0;
        gamed_game_over();
    }
}

// Her light matrix's t[0] up by the blush times 5.
void mel72act_light(meryl72_work *work)
{
    work->light[0].t[0] += work->blush * 5;
}

// While safe_time counts down, her target's class is 1.
void mel72act_hit_fade(meryl72_work *work)
{
    if (work->safe_time > 0) {
        work->body_target->class = 1;
        work->safe_time--;
    } else {
        work->safe_time = 0;
    }
}

// Each frame: the state and the sub state with their frame counts, then the control's height and radius, the
// homing target (at alert phase 3 while her target can be hit by weapons) and the fall.
void mel72act_run_states(meryl72_work *work)
{
    meryl72_state state;
    meryl72_act_info *act;
    control *ctrl;
    int time;

    act = &work->act;
    work->grenade_bits = 0;
    work->view_range = 0;
    work->body_target->class = 1;
    state = work->state;
    time = work->time;
    ctrl = &work->ctrl;
    work->f8EC = 0;
    work->report = 0;
    work->doing = 0;
    work->act.no_walls = 1;
    work->fB9C = 0;
    work->time = time + 1;
    if (!state) {
        state = mel72act_idle;
        work->state = state;
    }
    state(work, time);
    if ((state = work->sub)) {
        state(work, work->sub_time++);
    }
    work->ctrl.height = work->body.head.height;
    if (!work->act.no_walls) {
        work->ctrl.radius = approach_half(work->ctrl.radius, work->act.radius);
    } else {
        work->ctrl.radius = -1;
    }
    mel72act_hit_fade(work);
    mel72act_mouth(work);
    mel72act_light(work);
    if (gamed_alert_phase == 3 && (work->body_target->class & 4)) {
        work->homing->flag = 1;
    } else {
        work->homing->flag = 0;
    }
    if (act->fall < 0 && ctrl->level_hit) {
        act->fall = 0;
    }
    ctrl->step.vy = act->fall -= 16;
}

void mel72act_look_left(meryl72_work *work, int time)
{
    if (time == 0) {
        mel72act_override(work, 14, 4, 1022);
    }
    if (!(work->orders & 1)) {
        mel72act_end_sub(work);
        return;
    }
    if (time < 4) {
        work->view_dir = (work->ctrl.rot.vy - time * 256) & 0xFFF;
    } else {
        work->view_dir = (work->ctrl.rot.vy - 1024) & 0xFFF;
    }
}

void mel72act_look_right(meryl72_work *work, int time)
{
    if (time == 0) {
        mel72act_override(work, 15, 4, 1022);
    }
    if (!(work->orders & 2)) {
        mel72act_end_sub(work);
        return;
    }
    if (time < 4) {
        work->view_dir = (work->ctrl.rot.vy + time * 256) & 0xFFF;
    } else {
        work->view_dir = (work->ctrl.rot.vy + 1024) & 0xFFF;
    }
}

// The poses: sub states over the upper body while their bit of the orders is set ("near" ones see 2000 only), or
// until their action ends ("blind" ones, seeing nothing).
void mel72act_pose_near(meryl72_work *work, int time)
{
    work->view_range = 2000;
    if (time == 0) {
        mel72act_override(work, 16, 4, 1022);
    }
    if (!(work->orders & 4)) {
        mel72act_end_sub(work);
    }
}

void mel72act_pose_near_2(meryl72_work *work, int time)
{
    work->view_range = 2000;
    if (time == 0) {
        mel72act_override(work, 19, 4, 1022);
    }
    if (!(work->orders & 0x2000)) {
        mel72act_end_sub(work);
    }
}

void mel72act_pose_blind(meryl72_work *work, int time)
{
    work->view_range = 0;
    if (time == 0) {
        mel72act_override(work, 27, 4, 1022);
    }
    if (work->body.head.override_state) {
        mel72act_end_sub(work);
    }
}

void mel72act_pose_blind_2(meryl72_work *work, int time)
{
    work->view_range = 0;
    if (time == 0) {
        mel72act_override(work, 25, 4, 1022);
    }
    if (work->body.head.override_state) {
        mel72act_end_sub(work);
    }
}

void mel72act_pose(meryl72_work *work, int time)
{
    if (time == 0) {
        mel72act_override(work, 26, 4, 1022);
    }
    if (work->body.head.override_state) {
        mel72act_end_sub(work);
    }
}

void mel72act_pose_blind_3(meryl72_work *work, int time)
{
    work->view_range = 0;
    if (time == 0) {
        mel72act_override(work, 22, 4, 1022);
    }
    if (work->body.head.override_state) {
        mel72act_end_sub(work);
    }
}

// Action 23 (with her map shown, 7 in 12 set fADC to 240), Zs 500 above her at 20; orders' 0x1000 makes it a
// pause; it ends at 130.
void mel72act_pose_doze(meryl72_work *work, int time)
{
    SVECTOR pos;

    work->view_range = 0;
    if (time == 0) {
        mel72act_override(work, 23, 4, 1022);
        if ((work->ctrl.map->bits & map_shown) && rand_below(12) >= 5) {
            work->fADC = 240;
        }
    }
    if (time == 20) {
        pos = work->ctrl.pos;
        pos.vy += 500;
        statefx_zzz(&pos);
    }
    if (work->orders & 0x1000) {
        mel72act_state(work, mel72act_pause);
        mel72act_end_sub(work);
        return;
    }
    if (time == 130) {
        mel72act_end_sub(work);
    }
}

// wtact.c's.
void mel72act_blood(meryl72_work *work, int part, int mode)
{
    MATRIX m;

    geom_set_matrix(&work->body.head.objs->parts[part].world);
    geom_move(&mel72act_blood_at);
    geom_turn(&mel72act_blood_turn);
    ReadRotMatrix(&m);
    blood_new(&m, mode);
}

// wtact.c's.
void mel72act_puff(meryl72_work *work)
{
    MATRIX m;
    SVECTOR pos;

    geom_set_matrix(&work->body.head.objs->parts[1].world);
    geom_move(&mel72act_puff_at);
    geom_turn(&mel72act_puff_turn);
    ReadRotMatrix(&m);
    pos.vx = m.t[0];
    pos.vy = m.t[1];
    pos.vz = m.t[2];
    statefx_puff(&pos);
}

// The mark of the kind over her head, with her map shown.
void mel72act_mark(meryl72_work *work, int kind)
{
    if (work->ctrl.map->bits & map_shown) {
        mark_show(&work->body.head.objs->parts[6].world, kind);
    }
}

void mel72act_none(meryl72_work *work)
{
}

void mel72act_none_2(meryl72_work *work)
{
}

// Breath at her head every 64 frames, by her slot.
void mel72act_breath(meryl72_work *work)
{
    if (gv_frame_count % 64 == work->slot * 16) {
        smoke_drift(&work->body.head.objs->parts[6].world);
    }
}

// Footsteps on frames 10 and 1 of walking and running (sounds 3 and 2, with 's' 192 and 191).
void mel72act_steps(meryl72_work *work)
{
    int first;
    int second;
    int action;
    int frame;

    action = work->act.action;
    frame = work->m.a.frame;
    if (work->s == 0) {
        first = 3;
        second = 2;
    } else {
        first = 192;
        second = 191;
    }
    if (action == 1) {
        if (frame == 10) {
            sound_play_at(&work->ctrl.pos, first);
        } else if (frame == 1) {
            sound_play_at(&work->ctrl.pos, second);
        }
    } else if (action == 2) {
        if (frame == 10) {
            sound_play_at(&work->ctrl.pos, first);
        } else if (frame == 1) {
            sound_play_at(&work->ctrl.pos, second);
        }
    }
}

// A shot from the Desert Eagle; the task ends itself.
void mel72act_fire(meryl72_work *work)
{
    MATRIX m;
    MATRIX *hand;

    hand = &work->body.head.objs->parts[4].world;
    geom_set_matrix(hand);
    geom_move(&mel72act_muzzle_at);
    ReadRotMatrix(&m);
    bullet_new(&m, 2, 1, 0);
    sound_play_at(&work->ctrl.pos, 45);
    anime_muzzle_smoke(hand, 0);
    anime_muzzle_flash(&m);
    mel72act_queue_remove(work, mel72act_fire);
}

int mel72act_queue_add(meryl72_work *work, int kind)
{
    int i;

    for (i = 0; i < 8; i++) {
        if (!work->tasks[i]) {
            work->tasks[i] = mel72act_tasks[kind];
            return 1;
        }
    }
    return 0;
}

int mel72act_queue_remove(meryl72_work *work, meryl72_task task)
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

void mel72act_queue_run(meryl72_work *work)
{
    int i;

    for (i = 0; i < 8; i++) {
        if (work->tasks[i]) {
            work->tasks[i](work);
        }
    }
}

// The cone on the radar: her view's direction and length, 1024 wide.
void mel72act_radar(meryl72_work *work)
{
    work->ctrl.radar[0] = work->view_dir;
    work->ctrl.radar[1] = work->view_range;
    work->ctrl.radar[2] = 1024;
    work->ctrl.radar[3] = 0;
}

// Hit (senses bit 2); the f8F4 target reached makes her see the player near.
void mel72act_sense_hits(meryl72_work *work)
{
    if (work->senses_on & 4) {
        if (work->body_target->damaged & 6) {
            work->senses |= 4;
        }
        if (work->f8F4.damaged & 0x80) {
            work->sight = 2;
        }
    }
}

// command.c's.
int mel72act_route_cost(hzd_handler *hzd, SVECTOR *a, SVECTOR *b)
{
    int za;
    int zb;

    za = zone_locate(hzd, a, -1);
    zb = zone_locate(hzd, b, -1);
    za &= 0xFF;
    zb &= 0xFF;
    return zone_route_cost(hzd, za, zb);
}

// The noise of the frame heard (senses bit 0), with her map shown: 5 within 500, 200 within 4000, 255 always, 100
// within 4000 and under 300 by the zones (which also ends the noise).
void mel72act_sense_noise(meryl72_work *work)
{
    control *ctrl;
    int d;

    if (!(work->senses_on & 1)) {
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
        d = vec_distance(&noise_pos, &ctrl->pos);
        if (d < 500) {
            work->senses |= 1;
        }
        break;
    case 200:
        d = vec_distance(&noise_pos, &ctrl->pos);
        if (d < 4000) {
            work->senses |= 1;
        }
        break;
    case 100:
        d = vec_distance(&noise_pos, &ctrl->pos);
        fprintf(1, mel72act_noise_text, d);
        if (d < 4000 && mel72act_route_cost(work->ctrl.map->hzd, &ctrl->pos, &noise_pos) < 300) {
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

void mel72act_sense_player(meryl72_work *work)
{
}

void mel72act_senses(meryl72_work *work)
{
    work->senses = 0;
    mel72act_sense_noise(work);
    if (gamed_alert_phase != 3) {
        mel72act_sense_hits(work);
        mel72act_sense_player(work);
    }
}

// The alert, 0 to 255: up while seen near, down while seen far, down 4 a frame unseen unless full with gamed_flags'
// 2.
void mel72act_alert(meryl72_work *work)
{
    switch (work->sight) {
    case 0:
        if (work->alert == 255 && (gamed_flags & 2)) {
            work->alert = work->alert;
        } else {
            work->alert -= 4;
        }
        break;
    case 1:
        work->alert--;
        break;
    case 2:
        work->alert++;
        break;
    }
    if (work->alert < 0) {
        work->alert = 0;
    } else if (work->alert > 255) {
        work->alert = 255;
    }
}

// The stare, 0 to 1000: seen near in the first-person view, up 1 while the player faces her within 248, else down
// 2; down 4 a frame otherwise.
void mel72act_stare(meryl72_work *work)
{
    switch (work->sight) {
    case 2:
        if (gamed_flags & 1) {
            if (angle_dist(work->player_dir, gamed_player_control->rot.vy) > 1800) {
                work->stare++;
            } else {
                work->stare -= 2;
            }
            break;
        }
    case 0:
    case 1:
        work->stare -= 4;
        break;
    }
    if (work->stare < 0) {
        work->stare = 0;
    } else if (work->stare > 1000) {
        work->stare = 1000;
    }
}

// The player seen (sight), with her map shown and not in gamed_flags' 2: on her look frame, within 6000 and 2000 in
// height, in the cone, with no wall or target between; 2 within view_range, else 1.
void mel72act_look(meryl72_work *work)
{
    SVECTOR d;
    map_record *map;
    short *sight;
    int dir;
    int dist;
    int dy;

    vec_sub(&gamed_player_pos, &work->ctrl.pos, &d);
    d.vy = 0;
    dir = vec_dir(&d);
    work->player_dir = dir;
    dist = vec_length(&d);
    work->player_dist = dist;
    sight = &work->sight;
    dy = MEL72ACT_ABS(gamed_player_pos.vy - work->ctrl.pos.vy);
    if (!(work->ctrl.map->bits & map_shown) || (gamed_flags & 2)) {
        work->sight = 0;
        return;
    }
    if (gv_frame_count % 3 != work->slot) {
        return;
    }
    if (dist > 6000 || dy > 2000 || angle_dist(work->view_dir, dir) > work->view_width) {
        *sight = 0;
        return;
    }
    map = work->ctrl.map;
    if (line_test(map->hzd, &gamed_player_pos, &work->ctrl.pos, 15, 4) ||
        target_line_any(&work->ctrl.pos, &gamed_player_pos, map->bits, &d)) {
        work->sight = 0;
        return;
    }
    if (work->view_range < dist) {
        work->sight = 1;
    } else {
        work->sight = 2;
    }
}

// Each frame (meryl72.c's act): looking, senses, alert, stare, her thinking (mel72th7.c's with 's' 0, else
// mel72th9.c's) and tasks while alive (actions below 54), then the states.
void mel72act_think(meryl72_work *work)
{
    if (work->act.action < 54) {
        mel72act_radar(work);
        mel72act_look(work);
        mel72act_senses(work);
        mel72act_alert(work);
        mel72act_stare(work);
        if (work->s == 0) {
            mel72th7_run(work);
        } else {
            mel72th9_run(work);
        }
        mel72act_queue_run(work);
    }
    mel72act_run_states(work);
}

// wtact.c's: pushed (target class 8), walking or running, she turns to the push's direction or the opposite, odd
// and even slots the other way round, swapping every 256 frames.
void mel72act_take_push(meryl72_work *work)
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

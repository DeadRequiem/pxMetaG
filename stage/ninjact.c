// The ninja's actions (s08b, s08br): its states, started by the number its thinking asks for (ninjact_start, 1 to 30),
// the attack's target and each frame's work (ninjact_frame). A file of ours: the code after ninja.c has no file name.
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "control.h"
#include "object.h"
#include "motion.h"
#include "target.h"
#include "homing.h"
#include "geom.h"
#include "sound.h"
#include "approach.h"
#include "jimctrl.h"
#include "gamed.h"
#include "gcl.h"
#include "util.h"
#include "bullet.h"
#include "ninja.h"

extern int gv_frame_count;
extern int GM_GameStatus;               // gamed.c's
extern SVECTOR gamed_player_pos;
extern SVECTOR zero_vector;
extern MATRIX prim_identity;
extern short ninjact_motions[];          // the states' actions
extern SVECTOR ninjact_shot_turn;
extern char ninjact_jump_text[];        // " jumpf ctrl turn vy =%d \n"
extern char ninjact_punch_text[];       // "Punch Damage life = %d combo %d\n"

void *windcrcl_new_full(MATRIX *world, int size, int wobble, int grow, int time);
void *plasma_new_parts(dg_obj **obj, int a, int b, int time, int type, int width);
void talk_mouth(int name, SVECTOR *rot);
void *NewKogaku2(control *ctrl, gm_object *obj, int part);

void *ninjact_copy_new(int name, int map, SVECTOR *pos, int n);
void ninjact_wind_ring(ninja_work *work);
void ninjact_wind_small(ninja_work *work);
void ninjact_wind_large(ninja_work *work);
int ninjact_start(ninja_work *work);
int ninjact_hit(ninja_work *work);
int ninjact_taken(ninja_work *work);
int ninjact_check_hit(ninja_work *work);
int ninjact_attack(ninja_work *work, int kind);
int ninjact_sparks(dg_obj **objs);
int ninjact_sparks_all(dg_obj **objs);
void ninjact_idle(ninja_work *work, int time);
int ninjact_in_area(SVECTOR *pos);
void ninjact_stance(ninja_work *work, int time);
void ninjact_jump_to(ninja_work *work, int time);
void ninjact_jump_to_2(ninja_work *work, int time);
void ninjact_jump_to_3(ninja_work *work, int time);
void ninjact_jump_twice(ninja_work *work, int time);
void ninjact_leap(ninja_work *work, int time);
void ninjact_leap_short(ninja_work *work, int time);
void ninjact_guard(ninja_work *work, int time);
void ninjact_hold_8(ninja_work *work, int time);
void ninjact_hold_9(ninja_work *work, int time);
void ninjact_act_21(ninja_work *work, int time);
void ninjact_draw(ninja_work *work, int time);
void ninjact_still_22(ninja_work *work, int time);
void ninjact_still_23(ninja_work *work, int time);
void ninjact_still_24(ninja_work *work, int time);
void ninjact_still_26(ninja_work *work, int time);
void ninjact_still_27(ninja_work *work, int time);
void ninjact_spin(ninja_work *work, int time);
void ninjact_still_30(ninja_work *work, int time);
void ninjact_spin_29(ninja_work *work, int time);
void ninjact_slash(ninja_work *work, int time);
void ninjact_slash_2(ninja_work *work, int time);
void ninjact_kicks(ninja_work *work, int time);
void ninjact_run_kick(ninja_work *work, int time);
void ninjact_punch(ninja_work *work, int time);
void ninjact_fly_kick(ninja_work *work, int time);
void ninjact_jump_attack(ninja_work *work, int time);
void ninjact_punch_2(ninja_work *work, int time);
void ninjact_shoot(ninja_work *work, int time);
void ninjact_hurt_punch(ninja_work *work, int time);
void ninjact_hurt_kick(ninja_work *work, int time);
void ninjact_thrown(ninja_work *work, int time);
void ninjact_thrown_2(ninja_work *work, int time);
void ninjact_act_25(ninja_work *work, int time);
void ninjact_parry(ninja_work *work, int time);
void ninjact_mouth(ninja_work *work);
void ninjact_voice(ninja_work *work);
void ninjact_show_katana(ninja_work *work);
void ninjact_blink(ninja_work *work);
void ninjact_stealth(ninja_work *work);
void ninjact_sparking(ninja_work *work);
void ninjact_frame(ninja_work *work);

// The n'th copy of the ninja where pos is: none is made (0).
void *ninjact_copy_new(int name, int map, SVECTOR *pos, int n)
{
    return 0;
}

// A ring of wind at the ninja's feet, wider on difficulty 1 to 3.
void ninjact_wind_ring(ninja_work *work)
{
    MATRIX m;

    m = prim_identity;
    m.t[0] = work->ctrl.pos.vx;
    m.t[1] = 20;
    m.t[2] = work->ctrl.pos.vz;
    switch (var_link[1]) {
    case 1:
        windcrcl_new_full(&m, 200, 100, 300, 10);
        break;
    case 2:
    case 3:
        windcrcl_new_full(&m, 200, 100, 400, 10);
        break;
    default:
        windcrcl_new_full(&m, 200, 100, 200, 10);
        break;
    }
}

// A small ring of wind at the ninja's feet (as ninjact_wind_ring's least).
void ninjact_wind_small(ninja_work *work)
{
    MATRIX m;

    m = prim_identity;
    m.t[0] = work->ctrl.pos.vx;
    m.t[1] = 20;
    m.t[2] = work->ctrl.pos.vz;
    windcrcl_new_full(&m, 200, 100, 200, 10);
}

// A large ring of wind at the ninja's feet.
void ninjact_wind_large(ninja_work *work)
{
    MATRIX m;

    m = prim_identity;
    m.t[0] = work->ctrl.pos.vx;
    m.t[1] = 20;
    m.t[2] = work->ctrl.pos.vz;
    windcrcl_new_full(&m, 400, 400, 400, 10);
}

// The state for the action asked (1 to 30); 0 if none.
int ninjact_start(ninja_work *work)
{
    switch (work->action) {
    case 1:
        work->state = ninjact_jump_to;
        work->state_time = 0;
        work->ctrl.turn.vx = work->ctrl.turn.vz = 0;
        return 1;
    case 2:
        work->state = ninjact_jump_to_2;
        work->state_time = 0;
        work->ctrl.turn.vx = work->ctrl.turn.vz = 0;
        return 1;
    case 3:
        work->state = ninjact_jump_to_3;
        work->state_time = 0;
        work->ctrl.turn.vx = work->ctrl.turn.vz = 0;
        return 1;
    case 4:
        work->state = ninjact_jump_twice;
        work->state_time = 0;
        work->ctrl.turn.vx = work->ctrl.turn.vz = 0;
        return 1;
    case 5:
        work->state = ninjact_leap;
        work->state_time = 0;
        work->ctrl.turn.vx = work->ctrl.turn.vz = 0;
        return 1;
    case 6:
        work->state = ninjact_leap_short;
        work->state_time = 0;
        work->ctrl.turn.vx = work->ctrl.turn.vz = 0;
        return 1;
    case 7:
        work->state = ninjact_guard;
        work->state_time = 0;
        work->ctrl.turn.vx = work->ctrl.turn.vz = 0;
        return 1;
    case 8:
        work->state = ninjact_hold_8;
        work->state_time = 0;
        work->ctrl.turn.vx = work->ctrl.turn.vz = 0;
        return 1;
    case 9:
        work->state = ninjact_hold_9;
        work->state_time = 0;
        work->ctrl.turn.vx = work->ctrl.turn.vz = 0;
        return 1;
    case 21:
        work->state = ninjact_act_21;
        work->state_time = 0;
        work->ctrl.turn.vx = work->ctrl.turn.vz = 0;
        return 1;
    case 10:
        work->state = ninjact_draw;
        work->state_time = 0;
        work->ctrl.turn.vx = work->ctrl.turn.vz = 0;
        return 1;
    case 22:
        work->state = ninjact_still_22;
        work->state_time = 0;
        work->ctrl.turn.vx = work->ctrl.turn.vz = 0;
        return 1;
    case 23:
        work->state = ninjact_still_23;
        work->state_time = 0;
        work->ctrl.turn.vx = work->ctrl.turn.vz = 0;
        return 1;
    case 24:
        work->state = ninjact_still_24;
        work->state_time = 0;
        work->ctrl.turn.vx = work->ctrl.turn.vz = 0;
        return 1;
    case 12:
        work->state = ninjact_slash;
        work->state_time = 0;
        work->ctrl.turn.vx = work->ctrl.turn.vz = 0;
        return 1;
    case 13:
        work->state = ninjact_slash_2;
        work->state_time = 0;
        work->ctrl.turn.vx = work->ctrl.turn.vz = 0;
        return 1;
    case 14:
        work->state = ninjact_kicks;
        work->state_time = 0;
        work->ctrl.turn.vx = work->ctrl.turn.vz = 0;
        return 1;
    case 15:
        work->state = ninjact_run_kick;
        work->state_time = 0;
        work->ctrl.turn.vx = work->ctrl.turn.vz = 0;
        return 1;
    case 16:
        work->state = ninjact_punch;
        work->state_time = 0;
        work->ctrl.turn.vx = work->ctrl.turn.vz = 0;
        return 1;
    case 17:
        work->state = ninjact_fly_kick;
        work->state_time = 0;
        work->ctrl.turn.vx = work->ctrl.turn.vz = 0;
        return 1;
    case 18:
        work->state = ninjact_jump_attack;
        work->state_time = 0;
        work->ctrl.turn.vx = work->ctrl.turn.vz = 0;
        return 1;
    case 19:
        work->state = ninjact_punch_2;
        work->state_time = 0;
        work->ctrl.turn.vx = work->ctrl.turn.vz = 0;
        return 1;
    case 20:
        work->state = ninjact_shoot;
        work->state_time = 0;
        work->ctrl.turn.vx = work->ctrl.turn.vz = 0;
        return 1;
    case 25:
        work->state = ninjact_act_25;
        work->state_time = 0;
        work->ctrl.turn.vx = work->ctrl.turn.vz = 0;
        return 1;
    case 26:
        work->state = ninjact_still_26;
        work->state_time = 0;
        work->ctrl.turn.vx = work->ctrl.turn.vz = 0;
        return 1;
    case 27:
        work->state = ninjact_still_27;
        work->state_time = 0;
        work->ctrl.turn.vx = work->ctrl.turn.vz = 0;
        return 1;
    case 28:
        work->state = ninjact_spin;
        work->state_time = 0;
        work->ctrl.turn.vx = work->ctrl.turn.vz = 0;
        return 1;
    case 29:
        work->state = ninjact_spin_29;
        work->state_time = 0;
        work->ctrl.turn.vx = work->ctrl.turn.vz = 0;
        return 1;
    case 30:
        work->state = ninjact_still_30;
        work->state_time = 0;
        work->ctrl.turn.vx = work->ctrl.turn.vz = 0;
        return 1;
    }
    return 0;
}

// What the ninja's target took: the state for a hit (kinds 1 to 4; 1 and 2 hurt only with f1A08 set, else a parry or
// ninjact_idle) or a throw (36); 1 if it took anything, the target cleared.
int ninjact_hit(ninja_work *work)
{
    target *t;

    t = work->target;
    if (t->damaged & 4) {
        fprintf(1, "WEAPON=0x%x a_mode=0x%x \n", D_800B7534.weapon, t->hit_kind);
        switch (t->hit_kind) {
        case 3:
            t->hit_push = zero_vector;
            work->state = ninjact_hurt_punch;
            break;
        case 4:
            work->state = ninjact_hurt_kick;
            break;
        case 1:
            t->hit_push = zero_vector;
            if (work->f1A08) {
                work->state = ninjact_hurt_punch;
            } else {
                work->state = ninjact_parry;
            }
            break;
        case 2:
            if (work->f1A08) {
                work->state = ninjact_hurt_kick;
            } else {
                work->f19F0 = 30;
                work->state = ninjact_idle;
            }
            break;
        default:
            goto clear;
        }
        work->state_time = 0;
        work->ctrl.turn.vx = work->ctrl.turn.vz = 0;
    clear:
        t->taken = 0;
        t->damaged = 0;
        return 1;
    }
    if (t->damaged & 2) {
        if (t->hit_kind == 36) {
            if (work->f1A08) {
                work->state = ninjact_thrown_2;
            } else {
                work->state = ninjact_thrown;
            }
            work->state_time = 0;
            work->ctrl.turn.vx = work->ctrl.turn.vz = 0;
        } else {
            t->attacked = 0;
        }
        t->damaged = 0;
        return 1;
    }
    return 0;
}

// The kind the target took by a weapon (-1 none), cleared.
int ninjact_taken(ninja_work *work)
{
    target *t;
    int kind;

    t = work->target;
    if (t->damaged & 4) {
        kind = t->hit_kind;
        t->taken = 0;
        t->damaged = 0;
        return kind;
    }
    return -1;
}

// As ninjact_hit, the target's class back to 1 when it took anything.
int ninjact_check_hit(ninja_work *work)
{
    if (ninjact_hit(work)) {
        work->target->class = 1;
        return 1;
    }
    return 0;
}

// The attack's target for this frame (kind 0 to 6; none for a copy): its size and damage by kind, pushing ahead, put at
// its place from the ninja and tested; what it hurt.
int ninjact_attack(ninja_work *work, int kind)
{
    SVECTOR at;
    SVECTOR off0 = {-200, 200, 200, 0};     // from the ninja: kinds 0 and 3
    SVECTOR off1 = {-200, -500, 400, 0};    // kinds 1, 4 and the others
    SVECTOR off2 = {0, -500, 0, 0};         // kind 2
    SVECTOR off3 = {0, 0, 0, 0};            // kinds 5 and 6
    SVECTOR size = {500, 400, 800, 0};
    SVECTOR size5 = {3000, 2000, 3000, 0};
    SVECTOR size6 = {1000, 2000, 1000, 0};
    SVECTOR size6_1 = {1500, 2000, 1500, 0};
    SVECTOR size6_2 = {2000, 2000, 2000, 0};
    SVECTOR push = {5, 0, 50, 0};
    target *t;

    if (work->f7D8) {
        return 0;
    }
    geom_place(&work->ctrl.pos, &work->ctrl.rot);
    t = &work->attack;
    if (kind == 5) {
        target_set(t, 4, 2, &size5);
    } else if (kind == 6) {
        switch (var_link[1]) {
        case 1:
            target_set(t, 4, 2, &size6_1);
            break;
        case 2:
        case 3:
            target_set(t, 4, 2, &size6_2);
            break;
        default:
            target_set(t, 4, 2, &size6);
            break;
        }
    } else {
        target_set(t, 4, 2, &size);
    }
    geom_rotate(&push, &at, 1);
    switch (kind) {
    case 0:
        target_set_weapon(t, 0, 2, work->damage[2], 1, &at);
        geom_transform(&off0, &at, 1);
        break;
    case 1:
        target_set_weapon(t, 0, 2, work->damage[2], 1, &at);
        geom_transform(&off1, &at, 1);
        break;
    case 2:
        target_set_weapon(t, 0, 2, work->damage[4], 1, &at);
        geom_transform(&off2, &at, 1);
        break;
    case 3:
        target_set_weapon(t, 0, 2, work->damage[3], 1, &at);
        geom_transform(&off0, &at, 1);
        break;
    case 4:
        target_set_weapon(t, 0, 2, work->damage[3], 1, &at);
        geom_transform(&off1, &at, 1);
        break;
    case 5:
    case 6:
        target_set_weapon(t, 0, 2, work->damage[5], 1, &at);
        geom_transform(&off3, &at, 1);
        break;
    default:
        target_set_weapon(t, 0, 2, 5, 1, &at);
        geom_transform(&off1, &at, 1);
        break;
    }
    GM_MoveTarget(t, &at);
    return target_damage(t);
}

// Every 8 frames, at random, sparks between two of the body's parts: 1 if made from the first two.
int ninjact_sparks(dg_obj **objs)
{
    if (gv_frame_count & 7) {
        return 0;
    }
    switch (rand_below(8)) {
    case 0:
        plasma_new_parts(objs, 3, 1, 4, 0, 1000);
        return 1;
    case 1:
        plasma_new_parts(objs, 5, 6, 4, 0, 1000);
        return 1;
    case 2:
        plasma_new_parts(objs, 7, 8, 4, 0, 1000);
        break;
    case 3:
        plasma_new_parts(objs, 8, 9, 4, 0, 1000);
        break;
    case 4:
        plasma_new_parts(objs, 0, 5, 4, 0, 1000);
        break;
    case 5:
    case 6:
    case 7:
        break;
    }
    return 0;
}

// Every 4 frames, sparks between five pairs of parts. Nothing in s08b or s08br calls it or holds its address.
int ninjact_sparks_all(dg_obj **objs)
{
    if (!(gv_frame_count & 3)) {
        plasma_new_parts(objs, 6, 0, 4, 4, 1000);
        plasma_new_parts(objs, 1, 9, 4, 4, 1000);
        plasma_new_parts(objs, 5, 4, 4, 4, 1000);
        plasma_new_parts(objs, 0, 15, 4, 4, 1000);
        plasma_new_parts(objs, 10, 12, 4, 4, 1000);
        return 1;
    }
    return 0;
}

// State, standing (pose 0); then the action asked, or ninjact_stance once f19B4 is 0 or more.
void ninjact_idle(ninja_work *work, int time)
{
    work->target->class |= 0x1F;
    if (time == 0) {
        work->pose = 0;
        GM_ConfigObjectAction(&work->body.head, ninjact_motions[0], 0, 4);
    }
    if (ninjact_check_hit(work)) {
        return;
    }
    if (ninjact_start(work)) {
        GM_ConfigObjectOverride(&work->body.head, ninjact_motions[0], 0, 4, 0);
        work->override = 0;
        work->override_time = 0;
    } else {
        if (work->f19B4 < 0) {
            return;
        }
        work->state = ninjact_stance;
        work->state_time = 0;
    }
    work->ctrl.turn.vx = work->ctrl.turn.vz = 0;
}

// 1 if pos is in one of two boxes of the room (x 5,001 to 5,749 and z -499 to 5,999, or x -3,249 to 2,499 and z -249 to
// 249).
int ninjact_in_area(SVECTOR *pos)
{
    if (pos->vx > 5000 && pos->vx < 5750 && pos->vz > -500 && pos->vz < 6000) {
        return 1;
    }
    if (pos->vx > -3250 && pos->vx < 2500 && pos->vz > -250 && pos->vz < 250) {
        return 1;
    }
    return 0;
}

// State, standing in the stance f19B8 (0 to 3) facing f19B4 (-1 none: then ninjact_idle).
// Not built: kept as assembly until it matches (open-items.md).
void ninjact_stance(ninja_work *work, int time)
{
    int dir;
    control *ctrl;

    if (work->f19B8 != 3) {
        work->target->class |= 0x1F;
    }
    dir = work->f19B4;
    ctrl = &work->ctrl;
    if (time == 0) {
        switch (work->f19B8) {
        case 1:
            if (work->f8C0 == 1) {
                work->pose = 2;
                GM_ConfigObjectAction(&work->body.head, ninjact_motions[2], 0, 4);
            } else {
                work->pose = 1;
                GM_ConfigObjectAction(&work->body.head, ninjact_motions[1], 0, 4);
            }
            break;
        case 0:
            work->pose = 3;
            GM_ConfigObjectAction(&work->body.head, ninjact_motions[3], 0, 4);
            break;
        case 2:
            work->pose = 8;
            GM_ConfigObjectAction(&work->body.head, ninjact_motions[8], 0, 4);
            break;
        case 3:
            work->pose = 4;
            GM_ConfigObjectAction(&work->body.head, ninjact_motions[4], 0, 4);
            break;
        }
    }
    switch (work->pose) {
    case 3:
        if (work->f19B8 == 1) {
            if (work->f8C0 == 1) {
                work->pose = 2;
                GM_ConfigObjectAction(&work->body.head, ninjact_motions[2], 0, 4);
            } else {
                work->pose = 1;
                GM_ConfigObjectAction(&work->body.head, ninjact_motions[1], 0, 4);
            }
        } else if (work->f19B8 == 2) {
            work->pose = 8;
            GM_ConfigObjectAction(&work->body.head, ninjact_motions[8], 0, 4);
        }
        break;
    case 1:
    case 2:
        if (work->f19B8 == 0) {
            work->pose = 3;
            GM_ConfigObjectAction(&work->body.head, ninjact_motions[3], 0, 4);
        } else if (work->f19B8 == 2) {
            work->pose = 8;
            GM_ConfigObjectAction(&work->body.head, ninjact_motions[8], 0, 4);
        }
        break;
    case 8:
        if (work->f19B8 == 0) {
            work->pose = 3;
            GM_ConfigObjectAction(&work->body.head, ninjact_motions[3], 0, 4);
        } else if (work->f19B8 == 1) {
            work->pose = 1;
            GM_ConfigObjectAction(&work->body.head, ninjact_motions[1], 0, 4);
        }
        break;
    }
    if (ninjact_check_hit(work)) {
        return;
    }
    if (ninjact_start(work)) {
        GM_ConfigObjectOverride(&work->body.head, ninjact_motions[0], 0, 4, 0);
        work->override = 0;
        work->override_time = 0;
        work->ctrl.turn.vx = work->ctrl.turn.vz = 0;
        return;
    }
    if (dir < 0) {
        work->state = ninjact_idle;
        work->state_time = 0;
        work->ctrl.turn.vx = work->ctrl.turn.vz = 0;
        GM_ConfigObjectOverride(&work->body.head, ninjact_motions[0], 0, 4, 0);
        work->override = 0;
        work->override_time = 0;
        work->ctrl.turn.vx = work->ctrl.turn.vz = 0;
        return;
    }
    if (work->body.head.objs->on_screen == 0) {
        ctrl->rot.vy = dir;
    }
    ctrl->turn.vy = dir;
    if (!ninjact_in_area(&ctrl->pos)) {
        work->f1A10 = 1;
    }
}

// State (action 1), a jump to goal over frames 7 to 25; sound 188 and a small ring of wind at 26, sound 56 at 13.
// Not built: kept as assembly until it matches (open-items.md).
void ninjact_jump_to(ninja_work *work, int time)
{
    control *ctrl;
    int dir;
    int frame;

    dir = work->f19B4;
    frame = work->m.a.frame;
    ctrl = &work->ctrl;
    if (time == 0) {
        work->pose = 5;
        GM_ConfigObjectAction(&work->body.head, ninjact_motions[5], 0, 4);
        work->jump_from = work->ctrl.pos;
        work->ctrl.turn.vy = dir;
        printf(ninjact_jump_text, work->ctrl.turn.vy);
    }
    if (time == 26) {
        sound_play_kind(&ctrl->pos, 188, 1);
        ninjact_wind_small(work);
    }
    if (time == 13) {
        sound_play_kind(&ctrl->pos, 56, 1);
    }
    if (time >= 8) {
        work->bunsin_state = 1;
    }
    if (work->body.head.action_state) {
        work->state = ninjact_idle;
        work->state_time = 0;
        work->ctrl.turn.vx = work->ctrl.turn.vz = 0;
        work->f19A8 = 1;
        return;
    }
    if (frame >= 7 && frame < 26) {
        work->ctrl.step.vx = (work->goal.vx - work->jump_from.vx) / 18;
        work->ctrl.step.vz = (work->goal.vz - work->jump_from.vz) / 18;
    } else {
        work->ctrl.step.vx = 0;
        work->ctrl.step.vz = 0;
    }
    ctrl->pos.vy = work->body.head.height;
    ctrl->wall_mask = 4;
}

// State (action 2), a jump to goal over frames 7 to 25 (pose 7); sound 188 and a ring at 18, 56 at 8.
void ninjact_jump_to_2(ninja_work *work, int time)
{
    control *ctrl;
    int frame;

    work->bunsin_state = 1;
    frame = work->m.a.frame;
    ctrl = &work->ctrl;
    if (time == 0) {
        work->pose = 7;
        GM_ConfigObjectAction(&work->body.head, ninjact_motions[7], 0, 4);
        work->jump_from = work->ctrl.pos;
    }
    if (time == 18) {
        sound_play_kind(&ctrl->pos, 188, 1);
        ninjact_wind_small(work);
    }
    if (time == 8) {
        sound_play_kind(&ctrl->pos, 56, 1);
    }
    if (work->body.head.action_state) {
        work->state = ninjact_idle;
        work->state_time = 0;
        work->ctrl.turn.vx = work->ctrl.turn.vz = 0;
        work->f19A8 = 1;
        return;
    }
    if (frame >= 7 && frame < 26) {
        work->ctrl.step.vx = (work->goal.vx - work->jump_from.vx) / 18;
        work->ctrl.step.vz = (work->goal.vz - work->jump_from.vz) / 18;
    } else {
        work->ctrl.step.vx = 0;
        work->ctrl.step.vz = 0;
    }
    ctrl->pos.vy = work->body.head.height;
    ctrl->wall_mask = 4;
}

// State (action 3), as ninjact_jump_to_2 with pose 6.
void ninjact_jump_to_3(ninja_work *work, int time)
{
    control *ctrl;
    int frame;

    work->bunsin_state = 1;
    frame = work->m.a.frame;
    ctrl = &work->ctrl;
    if (time == 0) {
        work->pose = 6;
        GM_ConfigObjectAction(&work->body.head, ninjact_motions[6], 0, 4);
        work->jump_from = work->ctrl.pos;
    }
    if (time == 18) {
        sound_play_kind(&ctrl->pos, 188, 1);
        ninjact_wind_small(work);
    }
    if (time == 8) {
        sound_play_kind(&ctrl->pos, 56, 1);
    }
    if (work->body.head.action_state) {
        work->state = ninjact_idle;
        work->state_time = 0;
        work->ctrl.turn.vx = work->ctrl.turn.vz = 0;
        work->f19A8 = 1;
        return;
    }
    if (frame >= 7 && frame < 26) {
        work->ctrl.step.vx = (work->goal.vx - work->jump_from.vx) / 18;
        work->ctrl.step.vz = (work->goal.vz - work->jump_from.vz) / 18;
    } else {
        work->ctrl.step.vx = 0;
        work->ctrl.step.vz = 0;
    }
    ctrl->pos.vy = work->body.head.height;
    ctrl->wall_mask = 4;
}

// State (action 4, pose 20), a jump with two landings: sounds 188 and 182 and a ring at 17, 188 and a ring at 40, 56 at
// 8 and 28.
void ninjact_jump_twice(ninja_work *work, int time)
{
    control *ctrl;
    int frame;

    work->bunsin_state = 1;
    frame = work->m.a.frame;
    ctrl = &work->ctrl;
    if (time == 0) {
        work->pose = 20;
        GM_ConfigObjectAction(&work->body.head, ninjact_motions[20], 0, 4);
        work->jump_from = work->ctrl.pos;
    }
    if (time == 17) {
        sound_play_kind(&ctrl->pos, 188, 1);
        ninjact_wind_small(work);
    }
    if (time == 40) {
        sound_play_kind(&ctrl->pos, 188, 1);
        ninjact_wind_small(work);
    }
    if (time == 17) {
        sound_play_kind(&ctrl->pos, 182, 1);
    }
    if (time == 8 || time == 28) {
        sound_play_kind(&ctrl->pos, 56, 1);
    }
    if (work->body.head.action_state) {
        work->state = ninjact_idle;
        work->state_time = 0;
        work->ctrl.turn.vx = work->ctrl.turn.vz = 0;
        work->f19A8 = 1;
        return;
    }
    if (frame >= 7 && frame < 26) {
        ctrl->step.vx = (work->goal.vx - work->jump_from.vx) / 18;
        ctrl->step.vz = (work->goal.vz - work->jump_from.vz) / 18;
    } else {
        ctrl->step.vx = 0;
        ctrl->step.vz = 0;
    }
    ctrl->pos.vy = work->body.head.height;
    ctrl->wall_mask = 4;
}

// State (action 5, pose 5), a leap out of sight to goal: hidden (with its shadow) from frame 9 to 65, out of reach
// above from 16 to 55, there at 39, down by 79; sounds 188 at 7 and 70 (a ring at 70), 187 at 13 and 60.
void ninjact_leap(ninja_work *work, int time)
{
    control *ctrl;
    int dir;

    dir = work->f19B4;
    ctrl = &work->ctrl;
    if (time == 0) {
        work->pose = 5;
        GM_ConfigObjectAction(&work->body.head, ninjact_motions[5], 0, 4);
        work->jump_from = work->ctrl.pos;
        work->ctrl.turn.vy = dir;
    }
    if (ninjact_check_hit(work)) {
        return;
    }
    if (time == 7) {
        sound_play_kind(&ctrl->pos, 188, 1);
    }
    if (time == 70) {
        sound_play_kind(&ctrl->pos, 188, 1);
        ninjact_wind_small(work);
    }
    if (time == 13 || time == 60) {
        sound_play_kind(&ctrl->pos, 187, 1);
    }
    if (time == 79) {
        work->state = ninjact_idle;
        work->state_time = 0;
        work->ctrl.turn.vx = work->ctrl.turn.vz = 0;
        work->f19A8 = 1;
        return;
    }
    if (work->body.head.action_state) {
        work->body.head.action_state = 0;
    }
    if (time >= 7 && time < 69) {
        work->katana_on = 0;
        work->f19C0 |= 2;
        if (time == 9) {
            work->body.head.objs->flags |= 0x80;
            work->shadow->flags |= 0x100;
        }
        if (time == 65) {
            work->body.head.objs->flags &= ~0x80;
            work->shadow->flags &= ~0x100;
        }
    }
    if (time == 39) {
        ctrl->pos.vx = work->goal.vx;
        ctrl->pos.vz = work->goal.vz;
    }
    if ((time >= 7 && time < 16) || (time >= 56 && time < 66)) {
        ctrl->pos.vy = ctrl->floor + work->body.head.height * 2;
    } else if (time >= 16 && time < 56) {
        ctrl->pos.vy = 6000;
        ctrl->step.vy = 0;
    } else {
        ctrl->pos.vy = work->body.head.height + ctrl->floor;
    }
    if (time >= 67) {
        work->target->class |= 0x1F;
    }
    ctrl->step.vx = 0;
    ctrl->step.vz = 0;
}

// State (action 6, pose 5), a shorter leap: hidden from 9 to 25, there at 15, down by 39; sounds 188 at 7 and 26 (a
// ring at 26), 187 at 13.
void ninjact_leap_short(ninja_work *work, int time)
{
    control *ctrl;

    work->bunsin_state = 1;
    ctrl = &work->ctrl;
    if (time == 0) {
        work->pose = 5;
        GM_ConfigObjectAction(&work->body.head, ninjact_motions[5], 0, 4);
        work->jump_from = work->ctrl.pos;
    }
    if (time == 7) {
        sound_play_kind(&ctrl->pos, 188, 1);
    }
    if (time == 26) {
        sound_play_kind(&ctrl->pos, 188, 1);
        ninjact_wind_small(work);
    }
    if (time == 13) {
        sound_play_kind(&ctrl->pos, 187, 1);
    }
    if (time == 39) {
        work->f19A8 = 1;
        work->state = ninjact_idle;
        work->state_time = 0;
        work->ctrl.turn.vx = work->ctrl.turn.vz = 0;
        return;
    }
    if (work->body.head.action_state) {
        work->body.head.action_state = 0;
    }
    if (time >= 7 && time < 29) {
        work->f19C0 |= 2;
        if (time == 9) {
            work->body.head.objs->flags |= 0x80;
            work->shadow->flags |= 0x100;
        }
        if (time == 25) {
            work->body.head.objs->flags &= ~0x80;
            work->shadow->flags &= ~0x100;
        }
    }
    if (time == 15) {
        ctrl->pos.vx = work->goal.vx;
        ctrl->pos.vz = work->goal.vz;
    }
    if (time >= 9 && time < 26) {
        ctrl->pos.vy = ctrl->floor + work->body.head.height * 2;
    } else {
        ctrl->pos.vy = work->body.head.height + ctrl->floor;
    }
    ctrl->step.vx = 0;
    ctrl->step.vz = 0;
}

// State (action 7, pose 8), guarding: sound 189 when a weapon of kind 3 or 4 meets it.
void ninjact_guard(ninja_work *work, int time)
{
    control *ctrl;
    int kind;

    ctrl = &work->ctrl;
    if (time == 0) {
        work->pose = 8;
        GM_ConfigObjectAction(&work->body.head, ninjact_motions[8], 0, 4);
    }
    if (work->f19B4 >= 0) {
        work->ctrl.turn.vy = work->f19B4;
    }
    kind = ninjact_taken(work);
    if (kind > 0) {
        if (kind < 5) {
            if (kind > 2) {
                sound_play_kind(&ctrl->pos, 189, 1);
            }
        }
    }
    if (work->action != 7) {
        work->state = ninjact_idle;
        work->state_time = 0;
        work->ctrl.turn.vx = work->ctrl.turn.vz = 0;
    }
    work->target->class |= 0x1F;
}

// State (action 8, pose 9), held while action 8 is asked.
void ninjact_hold_8(ninja_work *work, int time)
{
    work->target->class |= 0x1F;
    if (time == 0) {
        work->pose = 9;
        GM_ConfigObjectAction(&work->body.head, ninjact_motions[9], 0, 4);
    }
    if (ninjact_check_hit(work)) {
        return;
    }
    if (work->f19B4 >= 0) {
        work->ctrl.turn.vy = work->f19B4;
    }
    if (work->action == 8) {
        return;
    }
    if (ninjact_start(work)) {
        GM_ConfigObjectOverride(&work->body.head, ninjact_motions[0], 0, 4, 0);
        work->override = 0;
        work->override_time = 0;
    } else {
        work->state = ninjact_idle;
        work->state_time = 0;
    }
    work->ctrl.turn.vx = work->ctrl.turn.vz = 0;
}

// State (action 9, pose 8), held while action 9 is asked.
void ninjact_hold_9(ninja_work *work, int time)
{
    work->target->class |= 0x1F;
    if (time == 0) {
        work->pose = 8;
        GM_ConfigObjectAction(&work->body.head, ninjact_motions[8], 0, 4);
    }
    if (ninjact_check_hit(work)) {
        return;
    }
    if (work->f19B4 >= 0) {
        work->ctrl.turn.vy = work->f19B4;
    }
    if (work->action == 9) {
        return;
    }
    if (ninjact_start(work)) {
        GM_ConfigObjectOverride(&work->body.head, ninjact_motions[0], 0, 4, 0);
        work->override = 0;
        work->override_time = 0;
    } else {
        work->state = ninjact_idle;
        work->state_time = 0;
    }
    work->ctrl.turn.vx = work->ctrl.turn.vz = 0;
}

// State (action 21, pose 31); sound 180 at frames 22, 30 and 100 (sound_play_with, not placed).
void ninjact_act_21(ninja_work *work, int time)
{
    if (time == 0) {
        work->pose = 31;
        GM_ConfigObjectAction(&work->body.head, ninjact_motions[31], 0, 4);
    }
    work->katana_on = 2;
    if ((time >= 1 && time < 7) || (time >= 20 && time < 36) || (time >= 101 && time < 106)) {
        work->bunsin_state = 1;
    }
    if (time == 22 || time == 30 || time == 100) {
        sound_play_with(0, 63, 180);
    }
    if (!ninjact_start(work) && work->body.head.action_state) {
        work->state = ninjact_idle;
        work->state_time = 0;
        work->ctrl.turn.vx = work->ctrl.turn.vz = 0;
    }
}

// State (action 10, pose 30), the katana drawn at frame 33 (f8C0 1); sounds 180 at 0 and 20, 179 at 33
// (sound_play_with, not placed); pose 0 at 90; ninjact_idle at 104.
void ninjact_draw(ninja_work *work, int time)
{
    work->bunsin_state = 1;
    if (time == 0) {
        work->pose = 30;
        GM_ConfigObjectAction(&work->body.head, ninjact_motions[30], 0, 4);
        sound_play_with(0, 63, 180);
    }
    if (time == 90) {
        work->pose = 0;
        GM_ConfigObjectAction(&work->body.head, ninjact_motions[0], 0, 15);
    }
    if (work->f19B4 >= 0) {
        work->ctrl.turn.vy = work->f19B4;
    }
    if ((time >= 21 && time < 34) || (time >= 57 && time < 70)) {
        work->bunsin_state = 1;
    }
    if (time == 20) {
        sound_play_with(0, 63, 180);
    }
    if (time == 33) {
        sound_play_with(0, 63, 179);
        work->f8C0 = 1;
    }
    if (time < 33) {
        work->katana_on = 2;
    }
    if (!ninjact_start(work) && time == 104) {
        work->state = ninjact_idle;
        work->state_time = 0;
        work->ctrl.turn.vx = work->ctrl.turn.vz = 0;
    }
}

// State (action 22, pose 27), still while action 22 is asked.
void ninjact_still_22(ninja_work *work, int time)
{
    if (time == 0) {
        work->pose = 27;
        GM_ConfigObjectAction(&work->body.head, ninjact_motions[27], 0, 4);
    }
    if (work->action != 22) {
        if (ninjact_start(work)) {
            return;
        }
        work->state = ninjact_idle;
        work->state_time = 0;
        work->ctrl.turn.vx = work->ctrl.turn.vz = 0;
    }
    work->ctrl.step.vx = 0;
    work->ctrl.step.vz = 0;
}

// State (action 23, pose 28), still with sparks over the body (f1A00 1) while action 23 is asked.
void ninjact_still_23(ninja_work *work, int time)
{
    if (time == 0) {
        work->pose = 28;
        GM_ConfigObjectAction(&work->body.head, ninjact_motions[28], 0, 4);
    }
    work->f1A00 = 1;
    if (work->action != 23) {
        if (!ninjact_start(work)) {
            work->state = ninjact_idle;
            work->state_time = 0;
            work->ctrl.turn.vx = work->ctrl.turn.vz = 0;
        }
    } else {
        work->ctrl.step.vx = 0;
        work->ctrl.step.vz = 0;
        work->target->class |= 0x1F;
    }
}

// State (action 24, pose 29), as ninjact_still_23.
void ninjact_still_24(ninja_work *work, int time)
{
    if (time == 0) {
        work->pose = 29;
        GM_ConfigObjectAction(&work->body.head, ninjact_motions[29], 0, 4);
    }
    work->f1A00 = 1;
    if (work->action != 24) {
        if (!ninjact_start(work)) {
            work->state = ninjact_idle;
            work->state_time = 0;
            work->ctrl.turn.vx = work->ctrl.turn.vz = 0;
        }
    } else {
        work->ctrl.step.vx = 0;
        work->ctrl.step.vz = 0;
        work->target->class |= 0x1F;
    }
}

// State (action 26, pose 32), still with sparks (f1A00 1) while action 26 is asked; hits taken.
void ninjact_still_26(ninja_work *work, int time)
{
    if (time == 0) {
        work->pose = 32;
        GM_ConfigObjectAction(&work->body.head, ninjact_motions[32], 0, 4);
    }
    if (ninjact_check_hit(work)) {
        return;
    }
    work->f1A00 = 1;
    if (work->action != 26) {
        if (ninjact_start(work)) {
            return;
        }
        work->state = ninjact_idle;
        work->state_time = 0;
        work->ctrl.turn.vx = work->ctrl.turn.vz = 0;
    }
    work->ctrl.step.vx = 0;
    work->ctrl.step.vz = 0;
    work->target->class |= 0x1F;
}

// State (action 27, pose 27), still with sparks (f1A00 1) while action 27 is asked; then ninjact_idle, blinking for 30
// frames (f19F0).
void ninjact_still_27(ninja_work *work, int time)
{
    if (time == 0) {
        work->pose = 27;
        GM_ConfigObjectAction(&work->body.head, ninjact_motions[27], 0, 4);
    }
    work->f1A00 = 1;
    if (work->action != 27) {
        if (ninjact_start(work)) {
            return;
        }
        work->f19F0 = 30;
        work->state = ninjact_idle;
        work->state_time = 0;
        work->ctrl.turn.vx = work->ctrl.turn.vz = 0;
    }
    work->ctrl.step.vx = 0;
    work->ctrl.step.vz = 0;
}

// State (action 28, pose 34), spinning with the katana (attacks 5 and then 6), sound 183 and a ring of wind every 4
// frames.
void ninjact_spin(ninja_work *work, int time)
{
    control *ctrl;

    ctrl = &work->ctrl;
    if (time == 0) {
        work->pose = 34;
        GM_ConfigObjectAction(&work->body.head, ninjact_motions[34], 0, 4);
        ninjact_attack(work, 5);
        ninjact_wind_large(work);
    }
    if (!(time & 3)) {
        sound_play_kind(&ctrl->pos, 183, 1);
        ninjact_wind_ring(work);
    }
    work->f1A00 = 2;
    if (work->action != 28) {
        if (ninjact_start(work)) {
            return;
        }
        work->state = ninjact_idle;
        work->state_time = 0;
        work->ctrl.turn.vx = work->ctrl.turn.vz = 0;
    }
    ninjact_attack(work, 6);
    work->ctrl.step.vx = 0;
    work->ctrl.step.vz = 0;
}

// State (action 30, pose 35), still with sparks (f1A00 1) while action 30 is asked; hits taken.
void ninjact_still_30(ninja_work *work, int time)
{
    if (time == 0) {
        work->pose = 35;
        GM_ConfigObjectAction(&work->body.head, ninjact_motions[35], 0, 4);
    }
    if (ninjact_check_hit(work)) {
        return;
    }
    work->f1A00 = 1;
    if (work->action != 30) {
        if (ninjact_start(work)) {
            return;
        }
        work->state = ninjact_idle;
        work->state_time = 0;
        work->ctrl.turn.vx = work->ctrl.turn.vz = 0;
    }
    work->ctrl.step.vx = 0;
    work->ctrl.step.vz = 0;
    work->target->class |= 0x1F;
}

// State (action 29, pose 34), spinning (attack 6), sound 183 and a ring every 4 frames; hits taken.
void ninjact_spin_29(ninja_work *work, int time)
{
    control *ctrl;

    ctrl = &work->ctrl;
    if (time == 0) {
        work->pose = 34;
        GM_ConfigObjectAction(&work->body.head, ninjact_motions[34], 0, 4);
    }
    if (ninjact_check_hit(work)) {
        return;
    }
    if (!(time & 3)) {
        sound_play_kind(&ctrl->pos, 183, 1);
        ninjact_wind_ring(work);
    }
    if (work->action != 29) {
        if (ninjact_start(work)) {
            return;
        }
        work->state = ninjact_idle;
        work->state_time = 0;
        work->ctrl.turn.vx = work->ctrl.turn.vz = 0;
    }
    ninjact_attack(work, 6);
    work->ctrl.step.vx = 0;
    work->ctrl.step.vz = 0;
    work->target->class |= 0x1F;
}

// State (action 12, pose 10), a slash towards the player (attack 0, frames 5 to 19; sound 177 at the first hit);
// sounds 81 at 3 and 16, 180 at 5. Faster on difficulty 1 to 3.
void ninjact_slash(ninja_work *work, int time)
{
    control *ctrl;
    int hit;

    hit = 0;
    work->katana_on = 2;
    ctrl = &work->ctrl;
    if (time == 0) {
        work->pose = 10;
        GM_ConfigObjectAction(&work->body.head, ninjact_motions[10], 0, 4);
        work->hit_sound = 1;
        work->ctrl.rot.vy = work->player_dir;
        work->ctrl.turn.vy = work->player_dir;
    }
    if (ninjact_check_hit(work)) {
        return;
    }
    if (time == 3) {
        sound_play_kind(&ctrl->pos, 81, 1);
    }
    if (time == 5) {
        sound_play_kind(&ctrl->pos, 180, 1);
    }
    if (time == 16) {
        sound_play_kind(&ctrl->pos, 81, 1);
    }
    if (time >= 5 && time < 20) {
        work->bunsin_state = 1;
        hit = ninjact_attack(work, 0);
    }
    if (hit && work->hit_sound) {
        sound_play_kind(&ctrl->pos, 177, 1);
        work->hit_sound = 0;
    }
    if (work->body.head.action_state) {
        if (work->f8C0 == 1) {
            sound_play_with(0, 63, 179);
        }
        work->state = ninjact_idle;
        work->state_time = 0;
        work->ctrl.turn.vx = work->ctrl.turn.vz = 0;
        work->f19A8 = 1;
        return;
    }
    work->target->class |= 0x1F;
    switch (var_link[1]) {
    case 1:
        ctrl->step.vx *= 2;
        ctrl->step.vz *= 2;
        break;
    case 2:
        ctrl->step.vx = ctrl->step.vx * 3 / 2;
        ctrl->step.vz = ctrl->step.vz * 3 / 2;
        if (!(time & 3)) {
            ctrl->turn.vy = work->player_dir;
        }
        break;
    case 3:
        ctrl->step.vx *= 2;
        ctrl->step.vz *= 2;
        ctrl->turn.vy = work->player_dir;
        break;
    }
}

// State (action 13, pose 11), a second slash (attack 0, frames 7 to 29; sound 177 at the first hit); sound 180 at 6 and
// 17.
void ninjact_slash_2(ninja_work *work, int time)
{
    control *ctrl;
    int hit;

    hit = 0;
    work->katana_on = 2;
    ctrl = &work->ctrl;
    if (time == 0) {
        work->pose = 11;
        GM_ConfigObjectAction(&work->body.head, ninjact_motions[11], 0, 4);
        work->hit_sound = 1;
        work->ctrl.rot.vy = work->player_dir;
        work->ctrl.turn.vy = work->player_dir;
    }
    if (ninjact_check_hit(work)) {
        return;
    }
    if (time == 6 || time == 17) {
        sound_play_kind(&ctrl->pos, 180, 1);
    }
    if (time >= 7 && time < 30) {
        work->bunsin_state = 1;
        hit = ninjact_attack(work, 0);
    }
    if (hit && work->hit_sound) {
        sound_play_kind(&work->ctrl.pos, 177, 1);
        work->hit_sound = 0;
    }
    if (work->body.head.action_state) {
        if (work->f8C0 == 1) {
            sound_play_with(0, 63, 179);
        }
        work->state = ninjact_idle;
        work->state_time = 0;
        work->ctrl.turn.vx = work->ctrl.turn.vz = 0;
        work->f19A8 = 1;
        return;
    }
    work->target->class |= 0x1F;
}

// State (action 14, pose 12), three kicks (attacks 3, 3 and 4 at frames 13 to 17, 39 to 41 and 57 to 59; sound 52 at
// the first hit); sound 56 at 12, 38 and 56.
void ninjact_kicks(ninja_work *work, int time)
{
    int hit;

    work->target->class |= 0x1F;
    hit = 0;
    if (time == 0) {
        work->pose = 12;
        GM_ConfigObjectAction(&work->body.head, ninjact_motions[12], 0, 4);
        work->hit_sound = 1;
        work->ctrl.rot.vy = work->player_dir;
        work->ctrl.turn.vy = work->player_dir;
    }
    if (ninjact_check_hit(work)) {
        return;
    }
    if (time == 12 || time == 38 || time == 56) {
        sound_play_kind(&work->ctrl.pos, 56, 1);
    }
    if (time >= 13 && time < 18) {
        work->bunsin_state = 1;
        hit = ninjact_attack(work, 3);
    }
    if (time >= 39 && time < 42) {
        work->bunsin_state = 1;
        hit = ninjact_attack(work, 3);
    }
    if (time >= 57 && time < 60) {
        work->bunsin_state = 1;
        hit = ninjact_attack(work, 4);
    }
    if (hit && work->hit_sound) {
        sound_play_kind(&work->ctrl.pos, 52, 1);
        work->hit_sound = 0;
    }
    if (work->body.head.action_state) {
        work->state = ninjact_idle;
        work->state_time = 0;
        work->ctrl.turn.vx = work->ctrl.turn.vz = 0;
        work->f19A8 = 1;
    }
}

// State (action 15, pose 13), a running kick (attack 3 at frames 14 to 18 and 22 to 39; sound 52 at the first hit);
// sound 56 at 13, 21 and 34. Faster on difficulty 1 to 3.
void ninjact_run_kick(ninja_work *work, int time)
{
    control *ctrl;
    int hit;

    hit = 0;
    ctrl = &work->ctrl;
    if (time == 0) {
        work->pose = 13;
        GM_ConfigObjectAction(&work->body.head, ninjact_motions[13], 0, 4);
        work->hit_sound = 1;
        work->ctrl.rot.vy = work->player_dir;
        work->ctrl.turn.vy = work->player_dir;
    }
    if (ninjact_check_hit(work)) {
        return;
    }
    if (time == 13 || time == 21 || time == 34) {
        sound_play_kind(&work->ctrl.pos, 56, 1);
    }
    if (time >= 14 && time < 19) {
        work->bunsin_state = 1;
        hit = ninjact_attack(work, 3);
    }
    if (time >= 22 && time < 40) {
        work->bunsin_state = 1;
        hit = ninjact_attack(work, 3);
    }
    if (hit && work->hit_sound) {
        sound_play_kind(&work->ctrl.pos, 52, 1);
        work->hit_sound = 0;
    }
    if (work->body.head.action_state) {
        work->state = ninjact_idle;
        work->state_time = 0;
        work->ctrl.turn.vx = work->ctrl.turn.vz = 0;
        work->f19A8 = 1;
        return;
    }
    work->target->class |= 0x1F;
    switch (var_link[1]) {
    case 1:
        ctrl->step.vx *= 2;
        ctrl->step.vz *= 2;
        break;
    case 2:
        ctrl->step.vx = ctrl->step.vx * 3 / 2;
        ctrl->step.vz = ctrl->step.vz * 3 / 2;
        if (!(time & 3)) {
            ctrl->turn.vy = work->player_dir;
        }
        break;
    case 3:
        ctrl->step.vx *= 2;
        ctrl->step.vz *= 2;
        ctrl->turn.vy = work->player_dir;
        break;
    }
}

// State (action 16, pose 14), a punch (attack 0 at frames 14 to 20; sound 52 at the first hit); sound 56 at 13.
void ninjact_punch(ninja_work *work, int time)
{
    control *ctrl;
    int hit;

    hit = 0;
    ctrl = &work->ctrl;
    if (time == 0) {
        work->pose = 14;
        GM_ConfigObjectAction(&work->body.head, ninjact_motions[14], 0, 4);
        work->hit_sound = 1;
        work->ctrl.rot.vy = work->player_dir;
        work->ctrl.turn.vy = work->player_dir;
    }
    if (ninjact_check_hit(work)) {
        return;
    }
    if (time == 13) {
        sound_play_kind(&ctrl->pos, 56, 1);
    }
    if (time >= 14 && time < 21) {
        work->bunsin_state = 1;
        hit = ninjact_attack(work, 0);
    }
    if (hit && work->hit_sound) {
        sound_play_kind(&ctrl->pos, 52, 1);
        work->hit_sound = 0;
    }
    if (work->body.head.action_state) {
        work->state = ninjact_idle;
        work->state_time = 0;
        work->ctrl.turn.vx = work->ctrl.turn.vz = 0;
        work->f19A8 = 1;
        return;
    }
    work->target->class |= 0x1F;
}

// State (action 17, pose 15), a flying kick (attack 0 at frames 11 to 27; sound 52 at the first hit); sounds 182 at 6,
// 57 at 10, 188 at 24. Faster on difficulty 1 to 3.
void ninjact_fly_kick(ninja_work *work, int time)
{
    control *ctrl;
    int hit;

    hit = 0;
    ctrl = &work->ctrl;
    if (time == 0) {
        work->pose = 15;
        GM_ConfigObjectAction(&work->body.head, ninjact_motions[15], 0, 4);
        work->hit_sound = 1;
        work->ctrl.rot.vy = work->player_dir;
        work->ctrl.turn.vy = work->player_dir;
    }
    if (time == 6) {
        sound_play_kind(&ctrl->pos, 182, 1);
    }
    if (time == 10) {
        sound_play_kind(&ctrl->pos, 57, 1);
    }
    if (time == 24) {
        sound_play_kind(&ctrl->pos, 188, 1);
    }
    if (time >= 11 && time < 28) {
        hit = ninjact_attack(work, 0);
        work->bunsin_state = 1;
    }
    if (hit && work->hit_sound) {
        sound_play_kind(&ctrl->pos, 52, 1);
        work->hit_sound = 0;
    }
    if (ninjact_check_hit(work)) {
        return;
    }
    if (work->body.head.action_state) {
        work->state = ninjact_idle;
        work->state_time = 0;
        work->ctrl.turn.vx = work->ctrl.turn.vz = 0;
        work->f19A8 = 1;
        return;
    }
    work->target->class |= 0x1F;
    switch (var_link[1]) {
    case 1:
        ctrl->step.vx *= 2;
        ctrl->step.vz *= 2;
        break;
    case 2:
        ctrl->step.vx = ctrl->step.vx * 3 / 2;
        ctrl->step.vz = ctrl->step.vz * 3 / 2;
        if (!(time & 3)) {
            ctrl->turn.vy = work->player_dir;
        }
        break;
    case 3:
        ctrl->step.vx *= 2;
        ctrl->step.vz *= 2;
        ctrl->turn.vy = work->player_dir;
        break;
    }
}

// State (action 18, pose 16), a jump onto the player (attack 2 at frames 31 to 42; sound 53 at the first hit), over by
// frame 60 (difficulty 1), 50 (2 and 3) or 100; sounds 187 at 10, 57 at 39, 188 and a large ring at 41.
void ninjact_jump_attack(ninja_work *work, int time)
{
    control *ctrl;
    int hit;
    int frame;
    int end;

    hit = 0;
    frame = work->m.a.frame;
    ctrl = &work->ctrl;
    if (time == 0) {
        work->pose = 16;
        GM_ConfigObjectAction(&work->body.head, ninjact_motions[16], 0, 4);
        work->jump_from = work->ctrl.pos;
        work->hit_sound = 1;
        work->ctrl.turn.vy = work->ctrl.rot.vy = work->player_dir;
    }
    if (ninjact_check_hit(work)) {
        return;
    }
    switch (var_link[1]) {
    case 1:
        end = 60;
        break;
    case 2:
    case 3:
        end = 50;
        break;
    default:
        end = 100;
        break;
    }
    if (work->body.head.action_state || time > end) {
        work->f19A8 = 1;
        work->state = ninjact_idle;
        work->state_time = 0;
        work->ctrl.turn.vx = work->ctrl.turn.vz = 0;
        return;
    }
    if (time == 10) {
        sound_play_kind(&work->ctrl.pos, 187, 1);
    }
    if (time == 39) {
        sound_play_kind(&work->ctrl.pos, 57, 1);
    }
    if (time == 41) {
        sound_play_kind(&work->ctrl.pos, 188, 1);
        ninjact_wind_large(work);
    }
    if (time >= 21 && time < 43) {
        work->bunsin_state = 1;
    }
    if (time >= 31 && time < 43) {
        hit = ninjact_attack(work, 2);
    }
    if (hit && work->hit_sound) {
        sound_play_kind(&work->ctrl.pos, 53, 1);
        work->hit_sound = 0;
    }
    if (frame >= 7 && frame < 26) {
        ctrl->step.vx = (gamed_player_pos.vx - work->jump_from.vx) / 18;
        ctrl->step.vz = (gamed_player_pos.vz - work->jump_from.vz) / 18;
    } else {
        if (frame != 26) {
            work->target->class |= 0x1F;
        }
        ctrl->step.vx = 0;
        ctrl->step.vz = 0;
    }
    ctrl->pos.vy = work->body.head.height;
}

// State (action 19, pose 17), a second punch (attack 0 at frames 18 to 22; sound 52 at the first hit); sound 56 at 16.
void ninjact_punch_2(ninja_work *work, int time)
{
    control *ctrl;
    int hit;

    ctrl = &work->ctrl;
    if (time == 0) {
        work->pose = 17;
        GM_ConfigObjectAction(&work->body.head, ninjact_motions[17], 0, 4);
        work->hit_sound = 1;
        work->ctrl.rot.vy = work->player_dir;
        work->ctrl.turn.vy = work->player_dir;
    }
    if (ninjact_check_hit(work)) {
        return;
    }
    if (time == 16) {
        sound_play_kind(&ctrl->pos, 56, 1);
    }
    hit = 0;
    if (time >= 18 && time < 23) {
        work->bunsin_state = 1;
        hit = ninjact_attack(work, 0);
    }
    if (hit && work->hit_sound) {
        sound_play_kind(&ctrl->pos, 52, 1);
        work->hit_sound = 0;
    }
    if (work->body.head.action_state) {
        work->state = ninjact_idle;
        work->state_time = 0;
        work->ctrl.turn.vx = work->ctrl.turn.vz = 0;
        work->f19A8 = 1;
        return;
    }
    work->target->class |= 0x1F;
}

// State (action 20, pose 33), turning on the spot 128 a frame and shooting from the body's part 4 (sound 73) for 150
// frames; over at 181.
void ninjact_shoot(ninja_work *work, int time)
{
    MATRIX m;
    control *ctrl;

    ctrl = &work->ctrl;
    if (time == 0) {
        work->pose = 33;
        GM_ConfigObjectAction(&work->body.head, ninjact_motions[33], 0, 4);
    }
    work->bunsin_state = 1;
    if (time < 150) {
        geom_set_matrix(&work->body.head.objs->parts[4].world);
        geom_turn(&ninjact_shot_turn);
        ReadRotMatrix(&m);
        bullet_new_turned(&m, 2, 1, 0, 50, 3, 10000, 750);
        sound_play_kind(&ctrl->pos, 73, 1);
    }
    if (ninjact_check_hit(work)) {
        return;
    }
    if (time > 180) {
        work->state = ninjact_idle;
        work->state_time = 0;
        work->ctrl.turn.vx = work->ctrl.turn.vz = 0;
        work->f19A8 = 1;
        return;
    }
    work->target->class |= 0x1F;
    work->ctrl.step.vx = 0;
    work->ctrl.step.vz = 0;
    work->ctrl.rot.vy += 128;
    work->ctrl.turn.vy += 128;
}

// State, hit by a punch (the punch's damage from life; sound 137, and 52 unless kind 1; sparks between two parts at
// random); again while hits come (combo counts them), then ninjact_idle, blinking 30 frames (f19F0).
void ninjact_hurt_punch(ninja_work *work, int time)
{
    control *ctrl;
    target *t;
    int a;
    int b;

    work->bunsin_state = 1;
    ctrl = &work->ctrl;
    if (ninjact_check_hit(work)) {
        work->combo++;
        return;
    }
    t = work->target;
    if (time == 0) {
        work->life -= work->damage[0];
        fprintf(1, ninjact_punch_text, work->life, work->combo);
        work->pose = 18;
        GM_ConfigObjectAction(&work->body.head, ninjact_motions[18], 0, 4);
        sound_play_kind(&ctrl->pos, 137, 1);
        if (t->hit_kind != 1) {
            sound_play_kind(&ctrl->pos, 52, 1);
        }
        work->ctrl.rot.vy = work->player_dir;
        work->ctrl.turn.vy = work->player_dir;
        a = rand_below(16);
        b = a + 2;
        if (b >= 16) {
            b = a - 14;
        }
        plasma_new_parts(&work->body.head.objs, a, b, 4, 0, 0);
    }
    if (work->body.head.action_state) {
        work->f19A8 = 1;
        work->f19F0 = 30;
        work->combo = 0;
        work->state = ninjact_idle;
        work->state_time = 0;
        work->ctrl.turn.vx = work->ctrl.turn.vz = 0;
    }
    if (work->combo < 2 && time < 10) {
        work->target->class |= 0x1F;
    }
}

// State, hit by a kick (the kick's damage from life; sounds 138 and 52); then ninjact_idle, blinking 30 frames.
void ninjact_hurt_kick(ninja_work *work, int time)
{
    control *ctrl;

    ctrl = &work->ctrl;
    if (time == 0) {
        work->life -= work->damage[1];
        work->pose = 19;
        GM_ConfigObjectAction(&work->body.head, ninjact_motions[19], 0, 4);
        sound_play_kind(&ctrl->pos, 138, 1);
        sound_play_kind(&ctrl->pos, 52, 1);
        work->ctrl.rot.vy = work->player_dir;
        work->ctrl.turn.vy = work->player_dir;
    }
    if (work->body.head.action_state) {
        work->f19A8 = 1;
        work->f19F0 = 30;
        work->combo = 0;
        work->state = ninjact_idle;
        work->state_time = 0;
        work->ctrl.turn.vx = work->ctrl.turn.vz = 0;
    }
}

// State (pose 21), thrown (hit kind 36): turned as the thrower's f1C over the first 24 frames; sounds 181 at 30, 182 at
// 36, 188 and a small ring at 60.
void ninjact_thrown(ninja_work *work, int time)
{
    target *t;

    t = work->target;
    if (time == 0) {
        work->pose = 21;
        GM_ConfigObjectAction(&work->body.head, ninjact_motions[21], 0, 4);
    }
    work->bunsin_state = 1;
    if (time == 30) {
        sound_play_kind(&work->ctrl.pos, 181, 1);
    }
    if (time == 36) {
        sound_play_kind(&work->ctrl.pos, 182, 1);
    }
    if (time == 60) {
        sound_play_kind(&work->ctrl.pos, 188, 1);
        ninjact_wind_small(work);
    }
    if (work->body.head.action_state) {
        work->state = ninjact_idle;
        work->state_time = 0;
        work->ctrl.turn.vx = work->ctrl.turn.vz = 0;
        work->f19A8 = 1;
    }
    if (time < 24) {
        work->ctrl.turn = *t->f1C;
    }
}

// State (poses 22, 38, 39), thrown with f1A08 set: sound 51 at 24; turned as the thrower's f1C over the first 24
// frames.
void ninjact_thrown_2(ninja_work *work, int time)
{
    target *t;

    t = work->target;
    if (time == 0) {
        work->pose = 22;
        GM_ConfigObjectAction(&work->body.head, ninjact_motions[22], 0, 4);
    }
    if (time == 24) {
        sound_play_kind(&work->ctrl.pos, 51, 1);
    }
    if (time == 30) {
        work->pose = 38;
        GM_ConfigObjectAction(&work->body.head, ninjact_motions[38], 0, 4);
    }
    if (time == 60) {
        work->pose = 39;
        GM_ConfigObjectAction(&work->body.head, ninjact_motions[39], 0, 4);
    }
    if (time > 60 && work->body.head.action_state) {
        work->state = ninjact_idle;
        work->state_time = 0;
        work->ctrl.turn.vx = work->ctrl.turn.vz = 0;
        work->f19A8 = 1;
    }
    if (time < 24) {
        work->ctrl.turn = *t->f1C;
    }
}

// State (action 25, pose 26), sound 51 at 60.
void ninjact_act_25(ninja_work *work, int time)
{
    if (time == 0) {
        work->pose = 26;
        GM_ConfigObjectAction(&work->body.head, ninjact_motions[26], 0, 4);
    }
    if (time == 60) {
        sound_play_kind(&work->ctrl.pos, 51, 1);
    }
    if (!ninjact_start(work) && work->body.head.action_state) {
        work->f19A8 = 1;
        work->state = ninjact_idle;
        work->state_time = 0;
        work->ctrl.turn.vx = work->ctrl.turn.vz = 0;
    }
}

// State (poses 23 to 25), parrying with the katana: each weapon meeting it parried by the next of three (sound 189, 180
// for kinds but 1, a spark at part 4); at its end the glow (event 3), sound 80 and ninjact_idle.
void ninjact_parry(ninja_work *work, int time)
{
    control *ctrl;
    target *t;
    int pose;

    ctrl = &work->ctrl;
    work->target->class |= 0x1F;
    work->bunsin_state = 1;
    work->katana_on = 2;
    work->f19C0 &= ~2;
    t = work->target;
    if (time == 0) {
        sound_play_kind(&ctrl->pos, 189, 1);
        ninjthnk_spark(work, 4);
        t->taken = 0;
        t->damaged = 0;
        t->life = 30;
        if (gv_frame_count & 1) {
            work->pose = 23;
            GM_ConfigObjectAction(&work->body.head, ninjact_motions[23], 0, 0);
        } else {
            work->pose = 24;
            GM_ConfigObjectAction(&work->body.head, ninjact_motions[24], 0, 0);
        }
    }
    pose = work->pose;
    if (t->damaged & 4) {
        t->hit_push = zero_vector;
        t->life = 30;
        t->taken = 0;
        t->damaged = 0;
        if (t->hit_kind == 1) {
            sound_play_kind(&work->ctrl.pos, 189, 1);
        } else {
            sound_play_kind(&work->ctrl.pos, 180, 1);
        }
        ninjthnk_spark(work, 4);
        if (pose == 23) {
            work->pose = 24;
            GM_ConfigObjectAction(&work->body.head, ninjact_motions[24], 0, 0);
        } else if (pose == 24) {
            work->pose = 25;
            GM_ConfigObjectAction(&work->body.head, ninjact_motions[25], 0, 0);
        } else {
            work->pose = 23;
            GM_ConfigObjectAction(&work->body.head, ninjact_motions[23], 0, 0);
        }
    }
    if (work->body.head.action_state) {
        work->f19A8 = 1;
        ninjthnk_event_add(work, 3);
        work->state = ninjact_idle;
        work->state_time = 0;
        work->ctrl.turn.vx = work->ctrl.turn.vz = 0;
        sound_play_kind(&work->ctrl.pos, 80, 1);
    }
    ctrl->rot.vy = work->player_dir;
    ctrl->turn.vy = work->player_dir;
}

// The head's mouth with the ninja's voice.
void ninjact_mouth(ninja_work *work)
{
    talk_mouth(work->ctrl.name, &work->adjust[6]);
}

// The voice's state for the ninja's name (lamp_signal).
void ninjact_voice(ninja_work *work)
{
    work->lamp_signal = 0;
    work->lamp_signal = jimctrl_get(work->ctrl.name) & 0xFF;
}

// The katana shown unless katana_on is 0.
void ninjact_show_katana(ninja_work *work)
{
    if (work->katana_on == 0) {
        work->katana.head.objs->flags |= 0x80;
    } else {
        work->katana.head.objs->flags &= ~0x80;
    }
}

// While f19F0 runs down, the body blinking every 2 frames and the target only of class 1.
void ninjact_blink(ninja_work *work)
{
    if (work->f19F0 > 0) {
        if (work->f19F0 & 2) {
            work->body.head.objs->flags |= 0x80;
        } else {
            work->body.head.objs->flags &= ~0x80;
        }
        work->target->class = 1;
        work->f19F0--;
    } else {
        work->f19F0 = 0;
    }
}

// The stealth camouflage (NewKogaku2, sound 78 on and off) while f19C0 bit 2 is set and the game's status has no bit 8;
// the homing target and the shadow off with it.
void ninjact_stealth(ninja_work *work)
{
    if (work->f19C0 & 2) {
        if (GM_GameStatus & 8) {
            if (work->kogaku) {
                sound_play_kind(&work->ctrl.pos, 78, 1);
                GV_DestroyActorQuick(work->kogaku);
                work->kogaku = 0;
                work->homing->flag = 1;
                work->shadow->flags &= ~0x100;
            }
        } else if (!work->kogaku) {
            sound_play_kind(&work->ctrl.pos, 78, 1);
            work->kogaku = NewKogaku2(&work->ctrl, &work->body.head, 0);
            work->homing->flag = 0;
            work->shadow->flags |= 0x100;
        }
        work->lamp_signal = -1;
    } else if (work->kogaku) {
        sound_play_kind(&work->ctrl.pos, 78, 1);
        GV_DestroyActorQuick(work->kogaku);
        work->kogaku = 0;
        work->homing->flag = 1;
        work->shadow->flags &= ~0x100;
    }
}

// Sparks over the body (sound 178) while f1A00 is 1; f1A00 1 once life is under 90 (unless 2).
void ninjact_sparking(ninja_work *work)
{
    if (work->f1A00 == 1) {
        if (ninjact_sparks(&work->body.head.objs)) {
            sound_play_kind(&work->ctrl.pos, 178, 1);
        }
    } else if (work->f1A00 != 2 && work->life < 90) {
        work->f1A00 = 1;
    }
}

// Each frame: the state and override, mouth, voice, katana, blinking, stealth and sparks; with f19C0 bit 4 and copies,
// shown on its own frame of three (f7D8); the radius by f1A10 (above 3,800 out of reach); the fall.
void ninjact_frame(ninja_work *work)
{
    control *ctrl;
    gm_object *body;
    ninja_state state;
    int time;

    work->target->class = 1;
    work->f19A8 = 0;
    work->bunsin_state = 0;
    work->f1A00 = 0;
    work->f1A10 = 0;
    if (work->f8C0 == 1) {
        work->katana_on = 0;
    } else {
        work->katana_on = 1;
    }
    ctrl = &work->ctrl;
    state = work->state;
    time = work->state_time++;
    body = &work->body.head;
    work->ctrl.wall_mask = 2;
    if (!state) {
        state = ninjact_idle;
        work->state = state;
    }
    state(work, time);
    state = work->override;
    if (state) {
        state(work, work->override_time++);
    }
    work->target->damaged = 0;
    if (work->f1A14) {
        work->target->class &= ~2;
        work->bunsin_state = 0;
    }
    ninjact_mouth(work);
    ninjact_voice(work);
    ninjact_show_katana(work);
    ninjact_blink(work);
    ninjact_stealth(work);
    ninjact_sparking(work);
    if (GM_GameStatus & 8) {
        work->bunsin_state = 0;
    }
    if (work->f19C0 & 4) {
        if (!(work->f7D8 || work->copies[0] || work->copies[1]) || work->f7D8 == gv_frame_count % 3) {
            work->body.head.objs->flags &= ~0x80;
        } else {
            work->body.head.objs->flags |= 0x80;
        }
    }
    ctrl->height = body->height;
    if (ctrl->pos.vy > 3800) {
        work->f1A10 = 2;
    }
    switch (work->f1A10) {
    case 1:
        ctrl->radius = -1;
        break;
    case 2:
        ctrl->radius = -2;
        break;
    default:
        ctrl->radius = approach_half(ctrl->radius, 450);
        break;
    }
    if (work->fall < 0 && ctrl->level_hit) {
        work->fall = 0;
    }
    work->fall -= 16;
    ctrl->step.vy = work->fall;
    work->target->attacked = 0;
}

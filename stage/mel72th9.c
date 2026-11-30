// Meryl's thinking with any 's' but 0 (her "mel_09a" motions): her mode, plan and step each frame, which set her
// orders and goal_dir for mel72act.c's states; waiting in a room, talking in the hall, then close to the player.
#include "sdk.h"
#include "actor.h"
#include "control.h"
#include "hzd.h"
#include "gcl.h"
#include "gamed.h"
#include "strctrl.h"
#include "util.h"
#include "meryl72.h"
#include "mel72th9.h"

extern int GM_GameStatus;
extern int gv_frame_count;
extern int gamed_over_state;
extern SVECTOR gamed_player_pos;
extern unsigned short item_kinds[];     // each item's kind bits
extern unsigned short weapon_kinds[];   // each weapon's kind bits ([-1]: none)
extern int dog_flags;                   // (dog.c's name) bit 0 asked, bit 1 answered
// In each stage's data:
extern char mel72th9_binta_text[];      // " binta dis=%d\n" (binta: a slap)
extern char mel72th9_stop_text[];       // " stop dis=%d\n"

int mel72th9_way(meryl72_work *work);

// The goal at the player (the zone, place and maps meryl72.c keeps).
void mel72th9_goal_player(meryl72_work *work)
{
    work->goal_zone = work->player_zone;
    work->goal_pos = work->player_pos;
    work->goal_map = work->player_map;
}

void mel72th9_goal_point(meryl72_work *work)
{
    work->goal_pos = work->points[work->point_at];
    work->goal_zone = zone_locate(work->ctrl.map->hzd, &work->goal_pos, -1);
    work->goal_map = work->home_map;
}

// 1 in the room: x from 6000 and z to 1000, but not where x is below 8500 and z above -1000.
int mel72th9_in_room(SVECTOR *pos)
{
    if (pos->vz > 1000 || pos->vx < 6000) {
        return 0;
    }
    if (pos->vz > -1000 && pos->vx < 8500) {
        return 0;
    }
    return 1;
}

// 1 in the hall: z to -5000, x from 6000.
int mel72th9_in_hall(SVECTOR *pos)
{
    if (pos->vz >= -4999 || pos->vx < 6000) {
        return 0;
    }
    return 1;
}

// The 'a' option's procedure n, if it has one.
void mel72th9_run_a(meryl72_work *work, int n)
{
    if (work->procs[n] >= 0) {
        GCL_ExecProc(work->procs[n], 0);
    }
}

// The direction to the next place on the way to the goal through the zones; -1 (the way at the goal) once at the
// goal's zone (the same, or one end of its pair).
int mel72th9_way(meryl72_work *work)
{
    hzd_handler *hzd;
    hzd_zone *z;
    SVECTOR d;
    int goal;
    int now;
    int next;
    int rel;

    hzd = work->ctrl.map->hzd;
    goal = work->goal_zone;
    now = zone_locate(hzd, &work->ctrl.pos, work->zone_now);
    work->zone_now = now;
    rel = zone_relation(hzd, now, work->way_zone);
    if (goal != work->way_goal || rel <= 0) {
        work->way_goal = goal;
        if (zone_relation(hzd, now, goal) < 2) {
            work->way_pos = work->goal_pos;
            work->way_zone = goal;
            vec_sub(&work->way_pos, &work->ctrl.pos, &d);
            work->goal_dir = vec_dir(&d);
            return -1;
        }
        next = zone_step(hzd, now, goal, &work->ctrl.pos);
        z = &hzd->hzm->zones[next];
        work->way_pos.vx = z->x;
        work->way_pos.vy = z->y;
        work->way_pos.vz = z->z;
        work->way_zone = (next & 0xFF) | ((next & 0xFF) << 8);
    }
    vec_sub(&work->way_pos, &work->ctrl.pos, &d);
    return vec_dir(&d);
}

// On the way (found afresh every 32 frames); 1 at the goal.
int mel72th9_go(meryl72_work *work)
{
    if (!(work->step_time & 0x1F)) {
        work->zone_now = -1;
        work->way_goal = -1;
        mel72th9_way(work);
    }
    work->goal_dir = mel72th9_way(work);
    return work->goal_dir < 0;
}

// Straight to the goal; 1 within dist in x and z.
int mel72th9_go_near(meryl72_work *work, int dist)
{
    SVECTOR d;
    int x;
    int z;

    d.vx = x = work->goal_pos.vx - work->ctrl.pos.vx;
    d.vz = z = work->goal_pos.vz - work->ctrl.pos.vz;
    if (x > -dist && x < dist && z > -dist && z < dist) {
        return 1;
    }
    work->goal_dir = vec_dir(&d);
    return 0;
}

// Her first step: with 's' 1 waiting in the room (step 4); else close to the player (mode 2) with frames at 5400.
void mel72th9_start(meryl72_work *work)
{
    if (work->s == 1) {
        work->step = 4;
        work->frames = 0;
    } else {
        work->mode = 2;
        work->plan = 2;
        work->step = 4;
        work->frames = 5400;
    }
    work->step_time = 0;
}

// In the hall: out of her 'n' zone, back to the route's point (step 2); with no stream, in a state that sets
// doing's bit 0, the player turned to face her (step 4); step 4 also after 900 frames of hall_time.
void mel72th9_hall_wait(meryl72_work *work)
{
    if (work->hall_time > 900) {
        work->step = 4;
        work->hall_time = 0;
        work->step_time = 0;
        return;
    }
    if (!zone_contains_point(work->ctrl.map->hzd, &work->ctrl.pos, work->zones[0])) {
        mel72th9_goal_point(work);
        work->step = 2;
        work->step_time = 0;
        return;
    }
    if (strctrl_status() == -1 && (work->doing & 1)) {
        gamed_player_control->turn.vy = (work->player_dir + 2048) & 0xFFF;
        work->step = 4;
        work->hall_time = 0;
        work->step_time = 0;
        return;
    }
    work->step_time++;
}

// Hit: the stream stopped; up again (report 2), after the player (GM_GameStatus 0x10000000); after 6000 frames
// in a state that sets doing's bit 0, back to the route's point (plan 2, step 4).
void mel72th9_hit_wait(meryl72_work *work)
{
    if (work->step_time == 0 && strctrl_status() != -1) {
        GM_StreamPlayStop();
    }
    if (work->report == 2) {
        work->step = 2;
        GM_GameStatus |= 0x10000000;
        work->step_time = 0;
        work->goal_dir = work->player_dir;
        return;
    }
    if (work->step_time > 6000 && (work->doing & 1)) {
        mel72th9_goal_point(work);
        work->plan = 2;
        work->step = 4;
        work->step_time = 0;
        work->goal_dir = work->player_dir;
        return;
    }
    work->step_time++;
}

// The slap ("binta"): on the first frame the punch gamed_flags chooses (as mel72th7.c's), the blush down 2; once
// it is over (report 3, or after 30 frames out of the punching states) step 9; hit, step 6.
void mel72th9_slap(meryl72_work *work)
{
    if (work->report == 1) {
        work->step = 6;
        work->step_time = 0;
        GM_GameStatus &= ~0x10000000;
        return;
    }
    if (work->step_time == 0) {
        if (gamed_flags & 0x60) {
            work->orders |= 0x800000;
        } else if (gamed_flags & 0x1000) {
            work->orders |= 0x1000000;
            if (strctrl_status() == -1) {
                VoxStream(work->sounds[12], 0);
            }
        } else {
            work->orders |= 0x400000;
        }
        work->blush -= 2;
        if (work->blush < 0) {
            work->blush = 0;
        }
        printf(mel72th9_binta_text, work->player_dist);
    }
    if (work->step_time > 30 && !(work->doing & 8)) {
        work->step = 9;
        work->step_time = 0;
        GM_GameStatus &= ~0x10000000;
        return;
    }
    if (work->report == 3) {
        work->step = 9;
        work->step_time = 0;
        GM_GameStatus &= ~0x10000000;
        return;
    }
    work->step_time++;
}

// A wave (the orders' 0x4000 at 4, the blush down 2) with dog_flags 1 set: an answer (bit 1) at frame 2, step 7
// (the slap); else step 9 (the scolding) once bit 0 is cleared or after 1500 frames.
void mel72th9_wave(meryl72_work *work)
{
    if (work->report == 1) {
        work->step = 6;
        work->step_time = 0;
        return;
    }
    if (work->step_time == 0) {
        dog_flags = 1;
    }
    if (work->step_time == 2 && (dog_flags & 2)) {
        dog_flags &= ~2;
        work->step = 7;
        work->step_time = 0;
        return;
    }
    if (work->step_time == 4) {
        work->orders |= 0x4000;
        work->blush -= 2;
        if (work->blush < 0) {
            work->blush = 0;
        }
    }
    if (work->step_time >= 5 && (work->step_time > 1500 || !(dog_flags & 1))) {
        work->step = 9;
        work->step_time = 0;
        GM_GameStatus &= ~0x10000000;
        return;
    }
    work->step_time++;
}

// Aiming at the player with her line 13 or 14 (by the frame), then back to the route's point (plan 2, step 4);
// hit, the stream stops.
void mel72th9_scold(meryl72_work *work)
{
    int n;

    work->orders |= 0x10000;
    work->goal_dir = work->player_dir;
    if (work->report == 1) {
        work->step = 6;
        work->step_time = 0;
        if (strctrl_status() != -1) {
            GM_StreamPlayStop();
        }
        return;
    }
    if (work->step_time == 0 && strctrl_status() == -1) {
        n = gv_frame_count % 2;
        VoxStream(work->sounds[n + 13], 0);
    }
    if (work->step_time > 30) {
        if (strctrl_status() == -1) {
            mel72th9_goal_point(work);
            work->plan = 2;
            work->step = 4;
            work->step_time = 0;
        }
        return;
    }
    work->step_time++;
}

// In the room: aiming at the player there (the orders' 0x10000), else facing him (0x20000000); out of her 'n'
// zone, back to the route's point (step 2).
void mel72th9_room_wait(meryl72_work *work)
{
    if (mel72th9_in_room(&gamed_player_pos)) {
        work->orders |= 0x10000;
    } else {
        work->orders |= 0x20000000;
    }
    work->goal_dir = work->player_dir;
    if (!(work->step_time & 0x1F) && !zone_contains_point(work->ctrl.map->hzd, &work->ctrl.pos, work->zones[0])) {
        mel72th9_goal_point(work);
        work->step = 2;
        work->step_time = 0;
    }
    work->step_time++;
}

// In the hall: her line 0 held and let begin at 160, facing the player for 150 frames; after 180, with no stream,
// close to him (mode 2), GM_GameStatus losing 0x104A2040, procedure 1.
void mel72th9_hall_talk(meryl72_work *work)
{
    if (work->step_time == 0) {
        work->goal_dir = work->player_dir;
        VoxStream(work->sounds[0], 0x40000000);
    }
    if (work->step_time < 150) {
        work->orders |= 0x2000000;
    }
    if (work->step_time == 160) {
        strctrl_start();
        work->area_wait[0] = 1800;
        work->orders |= 0x40000000;
    }
    if (work->step_time > 180 && strctrl_status() == -1) {
        work->mode = 2;
        work->plan = 2;
        work->step = 4;
        work->step_time = 0;
        work->frames = 0;
        GM_GameStatus &= ~0x104A2040;
        mel72th9_run_a(work, 1);
        return;
    }
    work->step_time++;
}

// Stared at: aiming and facing him, one of her lines 7 to 11 in turn, the blush up 1 (to 14); then step 4; hit
// in the room, plan 3.
void mel72th9_stared(meryl72_work *work)
{
    work->stare = 0;
    if (mel72th9_in_room(&gamed_player_pos) && work->report == 1) {
        work->plan = 3;
        work->step = 6;
        work->step_time = 0;
        if (strctrl_status() != -1) {
            GM_StreamPlayStop();
        }
        return;
    }
    if (work->step_time == 0) {
        if (strctrl_status() == -1) {
            if (gamed_over_state == 0 && var_link[11] > 0) {
                VoxStream(work->sounds[work->stare_voice + 7], 0);
            }
            work->blush++;
            if (work->blush >= 15) {
                work->blush = 14;
            }
            work->stare_voice++;
            if (work->stare_voice >= 5) {
                work->stare_voice = 0;
            }
        } else {
            work->step = 4;
            work->step_time = 0;
            return;
        }
    }
    if (work->step_time > 60 && strctrl_status() == -1) {
        work->step = 4;
        work->step_time = 0;
        work->orders |= 0x10000;
        return;
    }
    work->orders |= 0x10000;
    work->goal_dir = work->player_dir;
    work->step_time++;
}

// Close to the player: aiming in the room, else facing him and counting frames (past 5400, her line 18 once he
// is in the hall); stared at past 150, step 5; hit in the room, plan 3; out of her 'n' zone, step 2.
void mel72th9_follow_close(meryl72_work *work)
{
    if (mel72th9_in_room(&gamed_player_pos)) {
        work->orders |= 0x10000;
    } else {
        work->orders |= 0x20000000;
        work->frames++;
    }
    work->goal_dir = work->player_dir;
    if (strctrl_status() != -1) {
        work->step_time = 0;
    }
    if (mel72th9_in_room(&gamed_player_pos) && work->report == 1) {
        work->plan = 3;
        work->step = 6;
        work->step_time = 0;
        return;
    }
    if (work->frames > 5400) {
        if (mel72th9_in_hall(&gamed_player_pos)) {
            if (strctrl_status() == -1 && gamed_over_state == 0 && var_link[11] > 0) {
                VoxStream(work->sounds[18], 0);
            }
            work->frames = 0;
        }
    } else if (work->step_time > 60 && work->stare > 150) {
        work->step = 5;
        work->step_time = 0;
        work->orders |= 0x10000;
        return;
    }
    if (!(work->step_time & 0x1F) && !zone_contains_point(work->ctrl.map->hzd, &work->ctrl.pos, work->zones[0])) {
        mel72th9_goal_point(work);
        work->step = 2;
        work->step_time = 0;
    }
    work->step_time++;
}

// On the way to the goal; step 3 there.
void mel72th9_go_step(meryl72_work *work)
{
    if (mel72th9_go(work)) {
        work->step = 3;
        work->step_time = 0;
        return;
    }
    work->step_time++;
}

// On the way to the goal; step 3 there; step 4 after 900 frames of hall_time.
void mel72th9_hall_go(meryl72_work *work)
{
    if (work->hall_time > 900) {
        work->step = 4;
        work->hall_time = 0;
        work->step_time = 0;
        return;
    }
    if (mel72th9_go(work)) {
        work->step = 3;
        work->step_time = 0;
        return;
    }
    work->step_time++;
}

// On the way to the goal; step 3 there; hit in the room, plan 3.
void mel72th9_follow_go(meryl72_work *work)
{
    if (mel72th9_in_room(&gamed_player_pos) && work->report == 1) {
        work->plan = 3;
        work->step = 6;
        work->step_time = 0;
        return;
    }
    if (mel72th9_go(work)) {
        work->step = 3;
        work->step_time = 0;
        return;
    }
    work->step_time++;
}

// After the player: step 3 at the goal; out of the room, step 9 (the scolding), GM_GameStatus losing 0x10000000;
// within 1000 or after 300 frames, step 8 (the wave).
void mel72th9_hit_chase(meryl72_work *work)
{
    mel72th9_goal_player(work);
    if (mel72th9_go(work)) {
        work->step = 3;
        work->step_time = 0;
        return;
    }
    if (!mel72th9_in_room(&gamed_player_pos)) {
        work->step = 9;
        work->step_time = 0;
        GM_GameStatus &= ~0x10000000;
        return;
    }
    if (work->player_dist < 1000 || work->step_time > 300) {
        work->step = 8;
        work->step_time = 0;
        return;
    }
    work->step_time++;
}

// Straight to the goal (within 300), then plan 2's step 4; hit in the room, plan 3.
void mel72th9_follow_near(meryl72_work *work)
{
    if (mel72th9_in_room(&gamed_player_pos) && work->report == 1) {
        work->plan = 3;
        work->step = 6;
        work->step_time = 0;
        return;
    }
    if (mel72th9_go_near(work, 300) > 0) {
        work->plan = 2;
        work->step = 4;
        work->run = 0;
        work->step_time = 0;
        return;
    }
    work->step_time++;
}

// Straight to the goal (within 300), then step 4.
void mel72th9_near_step(meryl72_work *work)
{
    if (mel72th9_go_near(work, 300) > 0) {
        work->step = 4;
        work->run = 0;
        work->step_time = 0;
        return;
    }
    work->step_time++;
}

// Straight to the goal (within 300), then step 4; also after 900 frames of hall_time.
void mel72th9_hall_near(meryl72_work *work)
{
    if (work->hall_time > 900) {
        work->step = 4;
        work->hall_time = 0;
        work->step_time = 0;
        return;
    }
    if (mel72th9_go_near(work, 300) > 0) {
        work->step = 4;
        work->hall_time = 0;
        work->step_time = 0;
        return;
    }
    work->step_time++;
}

// Straight to the player: within 1000 or after 300 frames, step 8 (the wave).
void mel72th9_hit_near(meryl72_work *work)
{
    mel72th9_goal_player(work);
    if (mel72th9_go_near(work, 1000) > 0 || work->step_time > 300) {
        printf(mel72th9_stop_text, work->player_dist);
        work->step = 8;
        work->run = 0;
        work->step_time = 0;
        return;
    }
    work->step_time++;
}

// Mode 0's plan: the first step, waiting in the room, to the route's point; once the player is in the hall, mode 1
// (his item with kind bit 1 and weapon with 0x200 put away, GM_GameStatus 0x104A2040, procedure 0).
void mel72th9_start_plan(meryl72_work *work)
{
    switch (work->step) {
    case 0:
        mel72th9_start(work);
        break;
    case 4:
        mel72th9_room_wait(work);
        break;
    case 2:
        mel72th9_go_step(work);
        break;
    case 3:
        mel72th9_near_step(work);
        break;
    }
    if (mel72th9_in_hall(&gamed_player_pos)) {
        work->mode = 1;
        work->plan = 0;
        work->step = 0;
        if (item_kinds[D_800B7534.item] & 2) {
            D_800B7534.item = -1;
        }
        if (weapon_kinds[D_800B7534.weapon] & 0x200) {
            D_800B7534.weapon = -1;
        }
        work->hall_time = 0;
        work->step_time = 0;
        work->frames = 0;
        GM_GameStatus |= 0x104A2040;
        mel72th9_run_a(work, 0);
    }
}

void mel72th9_hall_plan(meryl72_work *work)
{
    switch (work->step) {
    case 0:
        mel72th9_hall_wait(work);
        break;
    case 2:
        mel72th9_hall_go(work);
        break;
    case 3:
        mel72th9_hall_near(work);
        break;
    case 4:
        mel72th9_hall_talk(work);
        break;
    }
}

// Plan 3, after a hit: waiting to be up, after the player, the slap, the wave, the scolding.
void mel72th9_hit_plan(meryl72_work *work)
{
    switch (work->step) {
    case 6:
        mel72th9_hit_wait(work);
        break;
    case 2:
        mel72th9_hit_chase(work);
        break;
    case 3:
        mel72th9_hit_near(work);
        break;
    case 7:
        mel72th9_slap(work);
        break;
    case 8:
        mel72th9_wave(work);
        break;
    case 9:
        mel72th9_scold(work);
        break;
    }
}

void mel72th9_close_plan(meryl72_work *work)
{
    switch (work->step) {
    case 2:
        mel72th9_follow_go(work);
        break;
    case 3:
        mel72th9_follow_near(work);
        break;
    case 4:
        mel72th9_follow_close(work);
        break;
    case 5:
        mel72th9_stared(work);
        break;
    }
}

void mel72th9_mode_start(meryl72_work *work)
{
    if (work->plan == 0) {
        mel72th9_start_plan(work);
    }
}

void mel72th9_mode_hall(meryl72_work *work)
{
    if (work->plan == 0) {
        mel72th9_hall_plan(work);
    }
}

void mel72th9_mode_follow(meryl72_work *work)
{
    switch (work->plan) {
    case 2:
        mel72th9_close_plan(work);
        break;
    case 3:
        mel72th9_hit_plan(work);
        break;
    }
}

// Each frame (any 's' but 0, from mel72act_think): her orders and goal_dir cleared, the mode's plan and step run,
// the three places' waits counted down and hall_time up.
void mel72th9_run(meryl72_work *work)
{
    int i;

    work->goal_dir = -1;
    work->orders = 0;
    switch (work->mode) {
    case 0:
        mel72th9_mode_start(work);
        break;
    case 1:
        mel72th9_mode_hall(work);
        break;
    case 2:
        mel72th9_mode_follow(work);
        break;
    }
    for (i = 0; i < 3; i++) {
        work->area_wait[i]--;
        if (work->area_wait[i] < 0) {
            work->area_wait[i] = 0;
        }
    }
    work->hall_time++;
}

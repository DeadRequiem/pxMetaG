// Meryl's thinking with 's' 0 (her "mel_07a" motions): her mode, plan and step each frame, which set her orders
// and goal_dir for mel72act.c's states; a scene with Snake, a route, following the player, and a place to wait.
#include "sdk.h"
#include "actor.h"
#include "message.h"
#include "control.h"
#include "hzd.h"
#include "gcl.h"
#include "gamed.h"
#include "strctrl.h"
#include "util.h"
#include "cine_ctl.h"
#include "meryl72.h"
#include "mel72th7.h"

extern int GM_GameStatus;
extern int gv_frame_count;
extern int gamed_over_state;
extern SVECTOR gamed_player_pos;
// In each stage's data:
extern char mel72th7_binta_text[];      // " binta dis=%d\n" (binta: a slap)
extern unsigned char mel72th7_snake[];  // "suneeku" (Snake) in katakana, EUC-JP: the player's control
extern unsigned char mel72th7_run_move[];       // "run_move"
extern char mel72th7_stare_text[];      // " mitumete voice = %d \n" (mitsumete: staring)
extern char mel72th7_stop_text[];       // " stop dis=%d\n"

int mel72th7_way(meryl72_work *work);

// The goal at the player (the zone, place and maps meryl72.c keeps).
void mel72th7_goal_player(meryl72_work *work)
{
    work->goal_zone = work->player_zone;
    work->goal_pos = work->player_pos;
    work->goal_map = work->player_map;
}

void mel72th7_next_point(meryl72_work *work)
{
    int n;

    n = work->point_at + 1;
    if (n >= work->n_points) {
        n = 0;
    }
    work->point_at = n;
    work->goal_pos = work->points[n];
    work->goal_zone = zone_locate(work->ctrl.map->hzd, &work->goal_pos, -1);
    work->goal_map = work->home_map;
}

void mel72th7_goal_point(meryl72_work *work)
{
    work->goal_pos = work->points[work->point_at];
    work->goal_zone = zone_locate(work->ctrl.map->hzd, &work->goal_pos, -1);
    work->goal_map = work->home_map;
}

// The goal at (-5500, 0, -18000).
void mel72th7_goal_place(meryl72_work *work)
{
    work->goal_pos.vx = -5500;
    work->goal_pos.vy = 0;
    work->goal_pos.vz = -18000;
    work->goal_zone = zone_locate(work->ctrl.map->hzd, &work->goal_pos, -1);
    work->goal_map = work->home_map;
}

// The 'a' option's procedure n, if it has one.
void mel72th7_run_a(meryl72_work *work, int n)
{
    if (work->procs[n] >= 0) {
        GCL_ExecProc(work->procs[n], 0);
    }
}

// The direction to the next place on the way to the goal through the zones; -1 (the way at the goal) once at the
// goal's zone (the same, or one end of its pair).
int mel72th7_way(meryl72_work *work)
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
int mel72th7_go(meryl72_work *work)
{
    if (!(work->step_time & 0x1F)) {
        work->zone_now = -1;
        work->way_goal = -1;
        mel72th7_way(work);
    }
    work->goal_dir = mel72th7_way(work);
    return work->goal_dir < 0;
}

// Straight to the goal; 1 within dist in x and z.
int mel72th7_go_near(meryl72_work *work, int dist)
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

// Her first step: with 'c' mode 1's escort, the goal the route's fourth point; else her procedures 1, then 0 and 4,
// GM_GameStatus 0x10000000 and then 0x104A2000, facing the player, and her line 0 at 60; the route when it ends.
void mel72th7_intro(meryl72_work *work)
{
    if (!work->c) {
        if (work->step_time == 0) {
            mel72th7_run_a(work, 1);
            GM_GameStatus |= 0x10000000;
        }
        if (work->step_time == 1) {
            work->goal_dir = work->player_dir;
            GM_GameStatus |= 0x104A2000;
        }
        if (work->step_time == 60) {
            VoxStream(work->sounds[0], 0);
        }
        if (work->step_time > 60 && strctrl_status() == -1) {
            mel72th7_run_a(work, 0);
            mel72th7_run_a(work, 4);
            work->step = 1;
            work->step_time = 0;
            return;
        }
    } else {
        work->point_at = 2;
        mel72th7_next_point(work);
        work->mode = 1;
        work->plan = 2;
        work->step = 4;
        work->step_time = 0;
        return;
    }
    work->step_time++;
}

// Her line 6 once the stream is over (after 30 frames).
void mel72th7_wait_voice(meryl72_work *work)
{
    if (work->step_time > 30 && strctrl_status() == -1) {
        if (gamed_over_state == 0 && var_link[11] > 0) {
            VoxStream(work->sounds[6], 0);
        }
        work->step = 4;
        work->step_time = 0;
        return;
    }
    work->step_time++;
}

// After 60 frames, with no stream: GM_GameStatus loses 0x10000000, and plan 1.
void mel72th7_wait_free(meryl72_work *work)
{
    if (work->step_time > 60 && strctrl_status() == -1) {
        work->plan = 1;
        work->step = 2;
        work->step_time = 0;
        GM_GameStatus &= ~0x10000000;
        return;
    }
    work->step_time++;
}

// Hit: until she is up again (report 2), or after 6000 frames in a state that sets doing's bit 0.
void mel72th7_hit_wait(meryl72_work *work)
{
    if (work->report == 2 || (work->step_time > 6000 && (work->doing & 1))) {
        work->step = 2;
        work->step_time = 0;
        return;
    }
    work->step_time++;
}

// The slap ("binta"): on the first frame the punch gamed_flags chooses (0x60 the low one, 0x1000 the one taking
// the item, with her line 12; else the first), the blush down 2; then until it ends (report 3) or 300 frames.
void mel72th7_slap(meryl72_work *work)
{
    if (work->report == 1) {
        work->step = 6;
        work->step_time = 0;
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
        printf(mel72th7_binta_text, work->player_dist);
    }
    if (work->report == 3 || work->step_time > 300) {
        work->step = 8;
        work->step_time = 0;
        return;
    }
    work->step_time++;
}

// Aiming at the player with her line 13 or 14 (by the frame), then back to the route's point (plan 2, step 4);
// hit, the stream stops.
void mel72th7_scold(meryl72_work *work)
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
            mel72th7_goal_point(work);
            work->plan = 2;
            work->step = 4;
            work->step_time = 0;
        }
        return;
    }
    work->step_time++;
}

// Along the route to its third point (within 350), then the scene.
void mel72th7_route(meryl72_work *work)
{
    if (work->step_time == 0) {
        mel72th7_next_point(work);
    }
    if (mel72th7_go_near(work, 350)) {
        if (work->point_at == 2) {
            work->step = 4;
            work->step_time = 0;
            return;
        }
        mel72th7_next_point(work);
    }
    work->step_time++;
}

// To the route's next point (within 350); at 30 GM_GameStatus loses 0x10000000 and 0x104A2000 and the cinema ends.
void mel72th7_route_2(meryl72_work *work)
{
    if (work->step_time == 0) {
        mel72th7_next_point(work);
    }
    if (work->step_time == 30) {
        GM_GameStatus &= ~0x10000000;
        GM_GameStatus &= ~0x104A2000;
        cine_ctl_stop();
    }
    if (mel72th7_go_near(work, 350)) {
        work->step = 4;
        work->step_time = 0;
        return;
    }
    work->step_time++;
}

int mel72th7_in_area(SVECTOR *pos)
{
    if (pos->vx < 5500 || pos->vx > 7000 || pos->vz < -10500 || pos->vz > -8000) {
        return 0;
    }
    return 1;
}

int mel72th7_in_area_2(SVECTOR *pos)
{
    if (pos->vx < 5500 || pos->vx > 7000 || pos->vz < -8500 || pos->vz > -7000) {
        return 0;
    }
    return 1;
}

// Message "run_move" to Snake: to (6500, 500, -7500), with 500, 0 and 0.
void mel72th7_tell_snake(void)
{
    message msg;

    msg.address = name_code(mel72th7_snake);
    msg.data[0] = name_code(mel72th7_run_move);
    msg.data[1] = 6500;
    msg.data[2] = 500;
    msg.data[3] = -7500;
    msg.data[4] = 500;
    msg.data[5] = 0;
    msg.data[6] = 0;
    msg.n = 7;
    message_send(&msg);
}

// The scene: once the player is in the first area, Snake told to move and a cinema (scene 100); her lines 1 to 3
// with procedures 2 and 3, then 4 and the route (mode 1); a game over runs procedure 4 and ends it (255).
void mel72th7_scene(meryl72_work *work)
{
    switch (work->scene) {
    case 0:
        if (work->step_time == 0) {
            work->goal_dir = 3076;
            GM_GameStatus &= ~0x10000000;
            GM_GameStatus &= ~0x104A2000;
        }
        if (mel72th7_in_area(&gamed_player_pos) && var_link[11] != 0) {
            mel72th7_tell_snake();
            cine_ctl_start(0, 60000);
            work->scene = 100;
            work->step_time = 0;
            GM_GameStatus |= 0x10000000;
            GM_GameStatus |= 0x104A2000;
        }
        break;
    case 100:
        if (work->step_time > 30 && (mel72th7_in_area_2(&gamed_player_pos) || work->step_time > 120) &&
            (work->doing & 1)) {
            work->goal_dir = work->player_dir;
            if (strctrl_status() == -1) {
                VoxStream(work->sounds[1], 0);
            }
            mel72th7_run_a(work, 2);
            work->scene = 1;
        }
        break;
    case 1:
        if (work->step_time < 140) {
            work->orders |= 0x2000000;
        }
        if (work->step_time > 60 && strctrl_status() == -1) {
            VoxStream(work->sounds[2], 0);
            work->step_time = 0;
            work->scene = 2;
            mel72th7_run_a(work, 3);
            return;
        }
        if (gamed_over_state) {
            if (strctrl_status() != -1) {
                GM_StreamPlayStop();
            }
            mel72th7_run_a(work, 4);
            work->scene = 255;
        }
        break;
    case 2:
        if (work->step_time > 60 && strctrl_status() == -1) {
            VoxStream(work->sounds[3], 0);
            work->step_time = 0;
            work->scene = 3;
        }
        if (gamed_over_state) {
            if (strctrl_status() != -1) {
                GM_StreamPlayStop();
            }
            mel72th7_run_a(work, 4);
            work->scene = 255;
        }
        break;
    case 3:
        if (work->step_time > 60 && strctrl_status() == -1) {
            mel72th7_run_a(work, 4);
            work->mode = 1;
            work->plan = 2;
            work->step = 1;
            work->step_time = 0;
            work->frames = 0;
            return;
        }
        break;
    case 255:
        break;
    }
    work->step_time++;
}

// 1 when gamed_flags has 0x10000 and the player is within x0 to x1 and z0 to z1.
int mel72th7_player_in(int x0, int z0, int x1, int z1)
{
    int x;
    int z;

    if (!(gamed_flags & 0x10000)) {
        return 0;
    }
    x = gamed_player_pos.vx;
    z = gamed_player_pos.vz;
    if (x < x0 || x > x1 || z < z0 || z > z1) {
        return 0;
    }
    return 1;
}

int mel72th7_player_out(void)
{
    if (gamed_player_pos.vz < -14000 && gamed_player_pos.vx > -6000 && gamed_player_pos.vx < -4000) {
        return 1;
    }
    return 0;
}

// Escorted: facing and aiming at the player; her lines 4, 5 and 5 in three places (each again after 1800 frames);
// stared at past 150, step 5; after 3600 frames or with the player out, mode 2; out of her 'n' zone, step 2.
void mel72th7_escort(meryl72_work *work)
{
    if (work->report == 1) {
        work->plan = 3;
        work->step = 6;
        work->step_time = 0;
        return;
    }
    if (strctrl_status() != -1) {
        work->step_time = 0;
    }
    if (work->step_time > 60) {
        if (mel72th7_player_in(-1000, -9000, 1500, -8500)) {
            if (!work->area_wait[0]) {
                if (gamed_over_state == 0 && var_link[11] > 0) {
                    VoxStream(work->sounds[4], 0);
                }
                work->area_wait[0] = 1800;
            }
        } else if (mel72th7_player_in(5500, -9000, 7000, -8500)) {
            if (!work->area_wait[1]) {
                if (gamed_over_state == 0 && var_link[11] > 0) {
                    VoxStream(work->sounds[5], 0);
                }
                work->area_wait[1] = 1800;
            }
        } else if (mel72th7_player_in(-9000, -9000, -7500, -8500)) {
            if (!work->area_wait[2]) {
                if (gamed_over_state == 0 && var_link[11] > 0) {
                    VoxStream(work->sounds[5], 0);
                }
                work->area_wait[2] = 1800;
            }
        }
    }
    if (work->step_time > 60 && work->stare > 150) {
        work->step = 5;
        work->step_time = 0;
        work->orders |= 0x10000;
        return;
    }
    if (work->frames > 3600 || mel72th7_player_out()) {
        work->mode = 2;
        work->plan = 2;
        work->step = 4;
        work->step_time = 0;
        work->frames = 0;
        return;
    }
    if (!(work->step_time & 0x1F) && !zone_contains_point(work->ctrl.map->hzd, &work->ctrl.pos, work->zones[0])) {
        work->step = 2;
        work->step_time = 0;
    }
    work->orders |= 0x10000;
    work->goal_dir = work->player_dir;
    work->step_time++;
}

// Stared at: aiming and facing him, one of her lines 7 to 11 in turn, the blush up 1 (to 14); then step 4.
void mel72th7_stared(meryl72_work *work)
{
    work->stare = 0;
    if (work->report == 1) {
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
            printf(mel72th7_stare_text, work->stare_voice + 7);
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

// Close to the player, facing him, her lines in three places; stared at past 150, step 5; after 3600 frames (not
// hit or stunned) mode 3; beyond 3000, unless gamed_flags has 2, plan 1.
void mel72th7_follow_close(meryl72_work *work)
{
    if (strctrl_status() != -1) {
        work->step_time = 0;
    }
    if (work->report == 1) {
        work->plan = 3;
        work->step = 6;
        work->step_time = 0;
        return;
    }
    if (work->step_time > 15) {
        if (mel72th7_player_in(1000, -9000, 1500, -8500)) {
            if (!work->area_wait[0]) {
                if (gamed_over_state == 0 && var_link[11] > 0) {
                    VoxStream(work->sounds[4], 0);
                }
                work->area_wait[0] = 1800;
            }
        } else if (mel72th7_player_in(5500, -9000, 7000, -8500)) {
            if (!work->area_wait[1]) {
                if (gamed_over_state == 0 && var_link[11] > 0) {
                    VoxStream(work->sounds[5], 0);
                }
                work->area_wait[1] = 1800;
            }
        } else if (mel72th7_player_in(-9000, -9000, -7500, -8500)) {
            if (!work->area_wait[2]) {
                if (gamed_over_state == 0 && var_link[11] > 0) {
                    VoxStream(work->sounds[5], 0);
                }
                work->area_wait[2] = 1800;
            }
        }
    }
    if (work->step_time > 60 && work->stare > 150) {
        work->step = 5;
        work->step_time = 0;
        work->orders |= 0x10000;
        return;
    }
    if (work->frames > 3600 && !(work->senses & 4) && !(GM_GameStatus & 2)) {
        work->mode = 3;
        work->plan = 0;
        work->step = 0;
        GM_GameStatus |= 0x10000000;
        work->step_time = 0;
        work->frames = 0;
        return;
    }
    if (work->player_dist > 3000 && !(gamed_flags & 2)) {
        work->plan = 1;
        work->step = 2;
        work->step_time = 0;
        return;
    }
    work->orders |= 0x4000000;
    work->goal_dir = work->player_dir;
    work->step_time++;
}

// At the place: facing the player; out of her second 'n' zone, plan 1; stared at past 150, step 5.
void mel72th7_wait_place(meryl72_work *work)
{
    if (work->report == 1) {
        work->plan = 3;
        work->step = 6;
        work->step_time = 0;
        return;
    }
    if (work->step_time == 0) {
        mel72th7_goal_place(work);
    }
    if (!(work->step_time & 0x1F) && !zone_contains_point(work->ctrl.map->hzd, &work->ctrl.pos, work->zones[1])) {
        work->plan = 1;
        work->step = 2;
        work->step_time = 0;
    }
    if (work->step_time > 60 && work->stare > 150) {
        work->step = 5;
        work->step_time = 0;
        work->orders |= 0x10000;
        return;
    }
    work->orders |= 0x4000000;
    work->goal_dir = work->player_dir;
    work->step_time++;
}

// After the player (running beyond 3000): step 3 at the goal; within 2000 and seeing him, plan 2.
void mel72th7_follow(meryl72_work *work)
{
    if (work->report == 1) {
        work->plan = 3;
        work->step = 6;
        work->step_time = 0;
        return;
    }
    if (work->player_dist > 3000) {
        work->run = 1;
    } else {
        work->run = 0;
    }
    mel72th7_goal_player(work);
    if (mel72th7_go(work)) {
        work->step = 3;
        work->run = 0;
        work->step_time = 0;
        return;
    }
    if (work->player_dist < 2000 && work->sight == 2) {
        work->plan = 2;
        work->step = 4;
        work->run = 0;
        work->step_time = 0;
        return;
    }
    work->step_time++;
}

// On the way to the goal; step 3 there; after 3600 frames, mode 2.
void mel72th7_go_step(meryl72_work *work)
{
    if (work->report == 1) {
        work->plan = 3;
        work->step = 6;
        work->step_time = 0;
        return;
    }
    if (mel72th7_go(work)) {
        work->step = 3;
        work->step_time = 0;
        return;
    }
    if (work->frames > 3600) {
        work->mode = 2;
        work->plan = 2;
        work->step = 4;
        work->step_time = 0;
        work->frames = 0;
        return;
    }
    work->step_time++;
}

// After the player: step 3 at the goal, step 7 (the slap) within 1000 seeing him.
void mel72th7_hit_chase(meryl72_work *work)
{
    mel72th7_goal_player(work);
    if (mel72th7_go(work)) {
        work->step = 3;
        work->step_time = 0;
        return;
    }
    if (work->player_dist < 1000 && work->sight == 2) {
        work->step = 7;
        work->step_time = 0;
        return;
    }
    work->step_time++;
}

// To the place; step 3 there.
void mel72th7_to_place(meryl72_work *work)
{
    if (work->step_time == 0) {
        mel72th7_goal_place(work);
    }
    if (work->report == 1) {
        work->plan = 3;
        work->step = 6;
        work->step_time = 0;
        return;
    }
    if (mel72th7_go(work)) {
        work->step = 3;
        work->step_time = 0;
        return;
    }
    work->step_time++;
}

// Straight to the player (running beyond 3000), on the way again (step 2) unless at the goal's zone (in every
// other 32 frames); within 2000, plan 2.
void mel72th7_follow_near(meryl72_work *work)
{
    if (work->report == 1) {
        work->plan = 3;
        work->step = 6;
        work->step_time = 0;
        return;
    }
    if (work->player_dist > 3000) {
        work->run = 1;
    } else {
        work->run = 0;
    }
    mel72th7_goal_player(work);
    if (work->step_time & 0x20) {
        work->zone_now = zone_locate(work->ctrl.map->hzd, &work->ctrl.pos, -1);
        if (zone_relation(work->ctrl.map->hzd, work->zone_now, work->goal_zone) >= 2) {
            work->step = 2;
            work->step_time = 0;
            return;
        }
    }
    if (mel72th7_go_near(work, 2000) > 0) {
        work->plan = 2;
        work->step = 4;
        work->run = 0;
        work->step_time = 0;
        return;
    }
    work->step_time++;
}

// Straight to the goal (within 300), then step 4; after 3600 frames, mode 2.
void mel72th7_near_step(meryl72_work *work)
{
    if (work->report == 1) {
        work->plan = 3;
        work->step = 6;
        work->step_time = 0;
        return;
    }
    if (mel72th7_go_near(work, 300) > 0) {
        work->step = 4;
        work->run = 0;
        work->step_time = 0;
        return;
    }
    if (work->frames > 3600) {
        work->mode = 2;
        work->plan = 2;
        work->step = 4;
        work->step_time = 0;
        work->frames = 0;
        return;
    }
    work->step_time++;
}

// Straight to the player: within 1000, step 7 (the slap); not seeing him, step 2 (go_near never gives below 0).
void mel72th7_hit_near(meryl72_work *work)
{
    int n;

    mel72th7_goal_player(work);
    n = mel72th7_go_near(work, 1000);
    if (n < 0 || work->sight != 2) {
        work->step = 2;
        work->step_time = 0;
        return;
    }
    if (n > 0) {
        printf(mel72th7_stop_text, work->player_dist);
        work->step = 7;
        work->run = 0;
        work->step_time = 0;
        return;
    }
    work->step_time++;
}

// Straight to the goal (within 300), on the way again (step 2) unless at its zone (in every other 32 frames); then
// plan 2.
void mel72th7_place_near(meryl72_work *work)
{
    if (work->report == 1) {
        work->plan = 3;
        work->step = 6;
        work->step_time = 0;
        return;
    }
    if (work->step_time & 0x20) {
        work->zone_now = zone_locate(work->ctrl.map->hzd, &work->ctrl.pos, -1);
        if (zone_relation(work->ctrl.map->hzd, work->zone_now, work->goal_zone) >= 2) {
            work->step = 2;
            work->step_time = 0;
            return;
        }
    }
    if (mel72th7_go_near(work, 300) > 0) {
        work->plan = 2;
        work->step = 4;
        work->run = 0;
        work->step_time = 0;
        return;
    }
    work->step_time++;
}

// Mode 0's plan: the first step, the route, the scene; she cannot be hit meanwhile.
void mel72th7_start_plan(meryl72_work *work)
{
    switch (work->step) {
    case 0:
        mel72th7_intro(work);
        break;
    case 1:
        mel72th7_route(work);
        break;
    case 4:
        mel72th7_scene(work);
        break;
    }
    work->safe_time = 30;
}

void mel72th7_wait_plan(meryl72_work *work)
{
    switch (work->step) {
    case 0:
        mel72th7_wait_voice(work);
        break;
    case 4:
        mel72th7_wait_free(work);
        break;
    }
}

void mel72th7_follow_plan(meryl72_work *work)
{
    switch (work->step) {
    case 2:
        mel72th7_follow(work);
        break;
    case 3:
        mel72th7_follow_near(work);
        break;
    }
}

void mel72th7_place_plan(meryl72_work *work)
{
    switch (work->step) {
    case 2:
        mel72th7_to_place(work);
        break;
    case 3:
        mel72th7_place_near(work);
        break;
    }
}

void mel72th7_route_plan(meryl72_work *work)
{
    switch (work->step) {
    case 1:
        mel72th7_route_2(work);
        break;
    case 2:
        mel72th7_go_step(work);
        break;
    case 3:
        mel72th7_near_step(work);
        break;
    case 4:
        mel72th7_escort(work);
        break;
    case 5:
        mel72th7_stared(work);
        break;
    }
}

// Plan 3 in every mode, after a hit: waiting to be up, after the player, the slap, the scolding.
void mel72th7_hit_plan(meryl72_work *work)
{
    switch (work->step) {
    case 6:
        mel72th7_hit_wait(work);
        break;
    case 2:
        mel72th7_hit_chase(work);
        break;
    case 3:
        mel72th7_hit_near(work);
        break;
    case 7:
        mel72th7_slap(work);
        break;
    case 8:
        mel72th7_scold(work);
        break;
    }
}

void mel72th7_close_plan(meryl72_work *work)
{
    switch (work->step) {
    case 4:
        mel72th7_follow_close(work);
        break;
    case 5:
        mel72th7_stared(work);
        break;
    }
}

void mel72th7_place_wait_plan(meryl72_work *work)
{
    switch (work->step) {
    case 4:
        mel72th7_wait_place(work);
        break;
    case 5:
        mel72th7_stared(work);
        break;
    }
}

void mel72th7_mode_start(meryl72_work *work)
{
    if (work->plan == 0) {
        mel72th7_start_plan(work);
    }
}

void mel72th7_mode_route(meryl72_work *work)
{
    switch (work->plan) {
    case 2:
        mel72th7_route_plan(work);
        break;
    case 3:
        mel72th7_hit_plan(work);
        break;
    }
}

void mel72th7_mode_follow(meryl72_work *work)
{
    switch (work->plan) {
    case 1:
        mel72th7_follow_plan(work);
        break;
    case 2:
        mel72th7_close_plan(work);
        break;
    case 3:
        mel72th7_hit_plan(work);
        break;
    }
}

void mel72th7_mode_place(meryl72_work *work)
{
    switch (work->plan) {
    case 0:
        mel72th7_wait_plan(work);
        break;
    case 1:
        mel72th7_place_plan(work);
        break;
    case 2:
        mel72th7_place_wait_plan(work);
        break;
    case 3:
        mel72th7_hit_plan(work);
        break;
    }
}

// Each frame ('s' 0, from mel72act_think): her orders and goal_dir cleared, the mode's plan and step run, and the
// three places' waits counted down.
void mel72th7_run(meryl72_work *work)
{
    int i;

    work->goal_dir = -1;
    work->orders = 0;
    switch (work->mode) {
    case 0:
        mel72th7_mode_start(work);
        break;
    case 1:
        mel72th7_mode_route(work);
        break;
    case 2:
        mel72th7_mode_follow(work);
        break;
    case 3:
        mel72th7_mode_place(work);
        break;
    }
    for (i = 0; i < 3; i++) {
        work->area_wait[i]--;
        if (work->area_wait[i] < 0) {
            work->area_wait[i] = 0;
        }
    }
}

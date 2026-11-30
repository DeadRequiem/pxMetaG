// The s10a soldiers' thinking (wtthink.c's, cut down): on their route, or alerted (to the player, attacking, to
// their post); the goal and the way there along the map's zones, into other maps by the 'j' option's pairs.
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
#include "gamed.h"
#include "sound.h"
#include "util.h"
#include "zako10.h"
#include "zk10com.h"
#include "zk10act.h"
#include "zk10thnk.h"

extern SVECTOR noise_pos;
// In each stage's data:
extern unsigned short zk10thnk_point_chances[4];    // percent of passes a point's order is kept: 100, 50, 25, 10
extern unsigned short zk10thnk_point_times[8];      // a point's time: 300, 15, 30, 60, 90, 0, 0, 30000
extern int zk10thnk_point_orders[32];   // a point's order, by its code's bits 0-4: the orders' bits
extern char zk10thnk_flash_name[];      // "kirari01"
extern char zk10thnk_route_text[];      // "c_root= %d root %d pat %d n_points = %d \n"
extern char zk10thnk_action_text[];     // "action = 0x%x \n"
extern char zk10thnk_change_text[];     // " Root Change !!\n"

void *eyeflash_new(MATRIX *follow, SVECTOR *pos, int unused, int dy);
int asiato_last(void);

int zk10thnk_go_near(zako10_work *work, int dist);

// The goals: the route's first point, the player's place (zk10com.c's copy), the noise's place (with the
// player's map bits), zk10com.c's target, its post, the route's next point.
void zk10thnk_goal_home(zako10_work *work)
{
    work->goal_zone = work->home_zone;
    work->goal_pos = work->home_pos;
    work->goal_map = work->home_map;
}

void zk10thnk_goal_player(zako10_work *work)
{
    work->goal_zone = zk10com_player_zone;
    work->goal_pos = zk10com_player_pos;
    work->goal_map = zk10com_player_map;
}

void zk10thnk_goal_noise(zako10_work *work)
{
    work->goal_zone = zone_locate(control_list[0]->map->hzd, &noise_pos, -1);
    work->goal_pos = noise_pos;
    work->goal_map = zk10com_player_map;
}

void zk10thnk_goal_target(zako10_work *work)
{
    work->goal_zone = zk10com.target_zone;
    work->goal_pos = zk10com.target_pos;
    work->goal_map = zk10com.target_map;
}

// Its post: the middle of the 'n' option's zone, in its home map.
void zk10thnk_goal_post(zako10_work *work)
{
    hzd_zone *z;
    int zone;

    zone = work->zone;
    z = &work->ctrl.map->hzd->hzm->zones[zone];
    zone |= zone << 8;
    work->goal_zone = zone;
    work->goal_pos.vx = z->x;
    work->goal_pos.vy = z->y;
    work->goal_pos.vz = z->z;
    work->goal_map = work->home_map;
}

// The route's next point (the first after the last).
void zk10thnk_next_point(zako10_work *work)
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

// The plans: each sets the plan and its first step and, for some, the mode and the goal.
void zk10thnk_plan_route(zako10_work *work)
{
    work->mode = 0;
    work->plan = 0;
    work->plan_step = 0;
    work->step_time = 0;
    work->point_skip = 0;
}

void zk10thnk_plan_notice(zako10_work *work)
{
    work->plan = 7;
    work->plan_step = 11;
    work->step_time = 0;
}

void zk10thnk_plan_alert(zako10_work *work)
{
    if (work->zone == 255) {
        work->mode = 1;
        work->plan = 8;
        work->plan_step = 14;
    } else {
        work->mode = 1;
        work->plan = 10;
        work->plan_step = 23;
        zk10thnk_goal_post(work);
    }
    work->step_time = 0;
    work->run = 1;
}

void zk10thnk_plan_target(zako10_work *work)
{
    if (work->zone == 255) {
        zk10thnk_goal_target(work);
    } else {
        zk10thnk_goal_post(work);
    }
    work->mode = 1;
    work->plan = 10;
    work->plan_step = 23;
    work->step_time = 0;
    work->run = 1;
}

// Searching (mode 2, which zk10thnk_run has no case for): plan 13 at its post or with rank_range 7000 up, else
// plan 11 to its post or 12 to zk10com.c's target.
void zk10thnk_plan_search(zako10_work *work)
{
    if (work->zone != 255) {
        if (zone_contains_point(work->ctrl.map->hzd, &work->ctrl.pos, work->zone)) {
            work->mode = 2;
            work->plan = 13;
            work->plan_step = 24;
            work->search_step = 2;
            work->step_time = 0;
            work->run = 0;
            return;
        }
        zk10thnk_goal_post(work);
        work->mode = 2;
        work->plan = 11;
    } else if (work->rank_range >= 7000) {
        work->mode = 2;
        work->plan = 13;
        work->plan_step = 24;
        work->search_step = 2;
        work->step_time = 0;
        work->run = 0;
        return;
    } else {
        zk10thnk_goal_target(work);
        work->mode = 2;
        work->plan = 12;
    }
    work->step_time = 0;
    work->run = 1;
}

// The senses' plans (the senses are off in these stages: open-items.md); plans 1, 2, 4 and 5 have no case in
// zk10thnk_mode_route.
void zk10thnk_plan_hit(zako10_work *work)
{
    work->plan = 4;
    work->plan_step = 4;
    work->step_time = 0;
    work->fB98[2] = 0;
}

void zk10thnk_plan_noise(zako10_work *work)
{
    switch (gamed_noise_level) {
    case 5:
        work->plan = 1;
        work->plan_step = 7;
        break;
    case 200:
    case 255:
        zk10thnk_goal_noise(work);
        zk10com_noise_target();
        work->plan = 7;
        work->plan_step = 12;
        break;
    case 100:
    default:
        zk10thnk_goal_noise(work);
        work->plan = 1;
        work->plan_step = 5;
        work->fB98[0] = 0;
        break;
    }
    work->step_time = 0;
}

void zk10thnk_plan_seen(zako10_work *work)
{
    work->plan = 2;
    work->plan_step = 5;
    work->step_time = 0;
}

void zk10thnk_plan_prints(zako10_work *work)
{
    work->plan = 5;
    work->plan_step = 5;
    work->fB98[4] = asiato_last();
    work->step_time = 0;
}

// Voice 245, then done after 33 frames.
int zk10thnk_pause(zako10_work *work)
{
    int t;

    t = work->step_time;
    if (t == 0) {
        work->voice = 245;
    } else if (t > 32) {
        return 1;
    }
    work->step_time++;
    return 0;
}

// The direction to the next place on the way to the goal, a zone at a time (-1 at it, facing it). For a goal in
// another map, the 'j' pair zones: at this map's it is put at the other map's, and its turn returned.
int zk10thnk_way(zako10_work *work)
{
    hzd_handler *hzd;
    hzd_zone *z;
    SVECTOR *goal_pos;
    SVECTOR d;
    int goal;
    int now;
    int zone;
    int next;
    int there;
    int rel;

    hzd = work->ctrl.map->hzd;
    if (work->goal_map == work->ctrl.map->bits) {
        goal_pos = &work->goal_pos;
        goal = work->goal_zone;
    } else {
        goal_pos = &work->goal_pos;
        zone = zk10com_pair_zone(work->ctrl.map->bits, work->goal_map);
        z = &hzd->hzm->zones[zone];
        work->goal_pos.vx = z->x;
        goal = zone << 8 | zone;
        work->goal_pos.vy = z->y;
        do {
            work->goal_pos.vz = z->z;
        } while (0);
    }
    now = zone_locate(hzd, &work->ctrl.pos, work->zone_now);
    work->zone_now = now;
    rel = zone_relation(hzd, now, work->way_zone);
    if (goal != work->way_goal || rel <= 0) {
        work->way_goal = goal;
        if (zone_relation(hzd, now, goal) < 2) {
            if (work->goal_map == work->ctrl.map->bits) {
                work->way_pos = *goal_pos;
                work->way_zone = goal;
                vec_sub(&work->way_pos, &work->ctrl.pos, &d);
                work->goal_dir = vec_dir(&d);
                return -1;
            }
            there = zk10com_pair_zone(work->goal_map, work->ctrl.map->bits);
            work->ctrl.map = map_from_bits(work->goal_map);
            z = &work->ctrl.map->hzd->hzm->zones[there];
            work->ctrl.pos.vx = z->x;
            work->ctrl.pos.vy = z->y;
            work->ctrl.pos.vz = z->z;
            work->zone_now = -1;
            work->way_goal = -1;
            return work->ctrl.rot.vy;
        }
        next = zone_step(hzd, now, goal, &work->ctrl.pos);
        z = &hzd->hzm->zones[next];
        if (work->rank_range == 4000) {
            work->way_pos.vx = z->x + 250;
            work->way_pos.vy = z->y;
            work->way_pos.vz = z->z + 250;
        } else {
            work->way_pos.vx = z->x;
            work->way_pos.vy = z->y;
            work->way_pos.vz = z->z;
        }
        work->way_pos.vx = z->x;
        work->way_pos.vy = z->y;
        work->way_pos.vz = z->z;
        work->way_zone = (next & 0xFF) | ((next & 0xFF) << 8);
    }
    vec_sub(&work->way_pos, &work->ctrl.pos, &d);
    return vec_dir(&d);
}

// To the goal with the point's order kept for its time.
int zk10thnk_go_ordered(zako10_work *work)
{
    if (work->point_time) {
        work->orders |= work->point_orders;
        work->point_time--;
    }
    return zk10thnk_go_near(work, 350) != 0;
}

// A route point's code: bits 0-4 its order (16 up: kept walking on), 5-7 its time, 8-9 its turn in quarters,
// 10-11 its chance (12: if kept, the next's is not); 1 to stop there.
int zk10thnk_point_code(zako10_work *work)
{
    int code;
    int chance;
    int keep;

    code = work->goal_pos.pad;
    chance = (code & 0x1C00) >> 10;
    keep = rand_below(100) < zk10thnk_point_chances[chance & 3];
    chance &= 4;
    if (!keep || work->point_skip == 1) {
        work->point_time = 0;
        work->point_orders = 0;
        work->point_skip = 0;
        return 0;
    }
    if (chance) {
        work->point_skip = 1;
    }
    work->point_time = zk10thnk_point_times[(code & 0xE0) >> 5];
    work->point_orders = zk10thnk_point_orders[code & 0x1F];
    if (code & 0x10) {
        return 0;
    }
    work->goal_dir = (code & 0x300) << 2;
    return 1;
}

// The point's order kept for its time; done once no sub state runs.
int zk10thnk_point_wait(zako10_work *work)
{
    if (work->point_time == 0) {
        if (!work->sub) {
            return 1;
        }
    } else {
        work->orders |= work->point_orders;
        work->point_time--;
    }
    return 0;
}

// The '!' (sound 83 twice, as zk10act_mark plays it too) and the eye's flash, facing the player (orders
// 0x20), 20 frames.
int zk10thnk_noticed(zako10_work *work)
{
    if (work->step_time == 0) {
        zk10act_mark(work, 0);
        sound_play_at(&work->ctrl.pos, 83);
        eyeflash_new(&work->body.head.objs->parts[6].world, &work->ctrl.pos, (int)zk10thnk_flash_name, 0);
    }
    if (work->step_time < 20) {
        work->orders |= 0x20;
        work->step_time++;
        return 0;
    }
    return 1;
}

// The '!' (sound 83 twice), 21 frames.
int zk10thnk_noticed_noise(zako10_work *work)
{
    if (work->step_time == 0) {
        sound_play_at(&work->ctrl.pos, 83);
        zk10act_mark(work, 0);
    }
    if (work->step_time > 20) {
        return 1;
    }
    work->step_time++;
    return 0;
}

// Walking the way to the goal (the way found again every 32 frames); 1 once there.
int zk10thnk_go(zako10_work *work)
{
    if (!(work->step_time & 0x1F)) {
        work->zone_now = -1;
        work->way_goal = -1;
        zk10thnk_way(work);
    }
    work->goal_dir = zk10thnk_way(work);
    if (work->goal_dir < 0) {
        return 1;
    }
    work->step_time++;
    return 0;
}

// Straight to the goal; 1 within dist in x and z.
int zk10thnk_go_near(zako10_work *work, int dist)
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
    work->step_time++;
    return 0;
}

// To the player's place: -1 out of its map or (every other 16 frames) 2 zones or more from it; 1 within
// 1500.
int zk10thnk_go_player(zako10_work *work)
{
    zk10thnk_goal_player(work);
    if (work->ctrl.map->bits != work->goal_map) {
        return -1;
    }
    if (work->step_time & 0x10) {
        work->zone_now = zone_locate(work->ctrl.map->hzd, &work->ctrl.pos, -1);
        if (zone_relation(work->ctrl.map->hzd, work->zone_now, work->goal_zone) >= 2) {
            return -1;
        }
    }
    return zk10thnk_go_near(work, 1500);
}

// Aiming (orders 0x10000) at the player: one shot (0x40000), 4 frames.
int zk10thnk_shoot(zako10_work *work)
{
    work->orders |= 0x10000;
    if (work->step_time == 0) {
        work->orders |= 0x40000;
    } else if (work->step_time == 4) {
        return 1;
    }
    work->goal_dir = work->player_dir;
    work->step_time++;
    return 0;
}

// The other aim (0x20000) with 0x80000 (an empty state in zk10act.c), 8 frames.
int zk10thnk_aim_b(zako10_work *work)
{
    work->orders |= 0x20000;
    if (work->step_time == 0) {
        work->orders |= 0x80000;
    } else if (work->step_time == 8) {
        return 1;
    }
    work->goal_dir = work->player_dir;
    work->step_time++;
    return 0;
}

// A grenade (0x100000) on frame 30 (zk10act.c's throw state is empty), until the action ends.
int zk10thnk_throw(zako10_work *work)
{
    work->orders |= 0x10000;
    if (work->step_time == 30) {
        work->orders |= 0x100000;
    } else if (work->body.head.action_state) {
        return 1;
    }
    work->goal_dir = work->player_dir;
    work->step_time++;
    return 0;
}

// One shot, until the action ends.
int zk10thnk_shoot_long(zako10_work *work)
{
    work->orders |= 0x10000;
    if (work->step_time == 0) {
        work->orders |= 0x40000;
    } else if (work->body.head.action_state) {
        return 1;
    }
    work->goal_dir = work->player_dir;
    work->step_time++;
    return 0;
}

// Shots on even frames below 10, 20 frames.
int zk10thnk_shoot_2(zako10_work *work)
{
    int t;

    work->orders |= 0x10000;
    t = work->step_time;
    if (t < 10) {
        if (!(t & 1)) {
            work->orders |= 0x40000;
        }
    } else if (t >= 20) {
        return 1;
    }
    work->goal_dir = work->player_dir;
    work->step_time++;
    return 0;
}

// Aiming; never done, so plan 9 stays at this step (22).
int zk10thnk_aim(zako10_work *work)
{
    work->orders |= 0x10000;
    work->goal_dir = work->player_dir;
    work->step_time++;
    return 0;
}

// Plan 6: after the pause, back on its route from the first point (plan 0, running); plan 7 once the alert is 2
// or more.
void zk10thnk_route_back(zako10_work *work)
{
    if (work->plan_step == 3 && zk10thnk_pause(work)) {
        zk10thnk_goal_home(work);
        work->point_at = work->n_points - 1;
        zk10thnk_plan_route(work);
        work->run = 1;
    }
    if (work->alert >= 2) {
        zk10thnk_plan_notice(work);
    }
}

// The 'r' route from the home map's file, printed as read; -1 if it has no points.
int zk10thnk_load_route(zako10_work *work)
{
    map_record *map;
    watcher_route *route;
    watcher_route_point *src;
    int i;

    map = map_from_bits(work->home_map);
    route = (watcher_route *)map->hzd->hzm->entries;
    route += work->route;
    fprintf(1, zk10thnk_route_text, work->next_route, work->route, route, route->n);
    work->n_points = route->n;
    if (work->n_points <= 0) {
        return -1;
    }
    src = route->points;
    for (i = 0; i < work->n_points; i++) {
        work->points[i].vx = src->x;
        work->points[i].vy = src->y;
        work->points[i].vz = src->z;
        work->points[i].pad = src->n;
        src++;
        fprintf(1, zk10thnk_action_text, work->points[i].pad);
    }
    work->home_pos = work->points[0];
    work->home_zone = zone_locate(map->hzd, &work->home_pos, -1);
    return 0;
}

// With next_route unlike zk10com.c's target_seen it takes that value and the same route is read again (both
// stay 0 in these stages: open-items.md).
int zk10thnk_route_change(zako10_work *work)
{
    if (work->next_route != zk10com.target_seen) {
        fprintf(1, zk10thnk_change_text);
        work->next_route = zk10com.target_seen;
        zk10thnk_load_route(work);
        return 1;
    }
    return 0;
}

// Plan 0: from point to point of its route, each point's order kept for its time; then the senses' plans, or
// plan 7 (zk10com.c's target at the player) once the alert is 3 or more.
void zk10thnk_route(zako10_work *work)
{
    int s;

    switch (work->plan_step) {
    case 0:
        if (zk10thnk_go(work)) {
            work->run = 0;
            work->plan = 0;
            work->plan_step = 1;
            zk10thnk_next_point(work);
            work->step_time = 0;
        }
        break;
    case 1:
        if (zk10thnk_go_ordered(work)) {
            if (zk10thnk_route_change(work)) {
                zk10thnk_goal_home(work);
                work->point_at = work->n_points - 1;
                zk10thnk_plan_route(work);
                work->run = 1;
                return;
            }
            if (zk10thnk_point_code(work)) {
                work->plan_step = 2;
            } else {
                zk10thnk_next_point(work);
                work->step_time = 0;
            }
        }
        break;
    case 2:
        if (zk10thnk_point_wait(work)) {
            zk10thnk_next_point(work);
            work->plan_step = 1;
            work->step_time = 0;
        }
        break;
    }
    s = work->senses;
    if (s & 4) {
        zk10thnk_plan_hit(work);
    } else if (s & 2) {
        zk10thnk_plan_seen(work);
    } else if (s & 1) {
        zk10thnk_plan_noise(work);
    } else if (s & 0x10) {
        zk10thnk_plan_prints(work);
    } else if (work->alert >= 3) {
        zk10com_target_player();
        zk10thnk_plan_notice(work);
    }
}

// Plan 7: noticed, the player (step 11) or a noise (12 and 13); then plan 8 or 10, alert 255.
void zk10thnk_notice(zako10_work *work)
{
    switch (work->plan_step) {
    case 11:
        if (zk10thnk_noticed(work)) {
            zk10thnk_plan_alert(work);
            if (zk10com.phase == 0) {
                work->voice = 240;
            } else {
                work->voice = 246;
            }
            work->alert = 255;
        }
        break;
    case 12:
        if (zk10thnk_noticed_noise(work)) {
            work->mode = 1;
            work->plan = 10;
            work->plan_step = 23;
            work->run = 1;
            work->voice = 240;
            work->step_time = 0;
            work->alert = 255;
        }
        break;
    case 13:
        if (zk10thnk_noticed_noise(work)) {
            zk10thnk_plan_alert(work);
            work->voice = 240;
            work->alert = 255;
        }
        break;
    }
}

// Plan 9: the attack steps (only step 22 is reached); on its slot's ticks, plan 8 or 10 away from the player's zone
// beyond rank_range (or unseen, 4000 or less) or unseen out of its post; zk10com.c's target at the player if seen.
void zk10thnk_attack(zako10_work *work)
{
    int n;

    switch (work->plan_step) {
    case 16:
        if (zk10thnk_shoot(work)) {
            work->plan_step = 22;
            work->step_time = 0;
        }
        break;
    case 17:
        if (zk10thnk_aim_b(work)) {
            work->plan_step = 22;
            work->step_time = 0;
        }
        break;
    case 19:
        if (zk10thnk_throw(work)) {
            work->plan_step = 22;
            work->step_time = 0;
        }
        break;
    case 20:
        if (zk10thnk_shoot_long(work)) {
            work->plan_step = 22;
            work->step_time = 0;
        }
        break;
    case 21:
        if (zk10thnk_shoot_2(work)) {
            work->plan_step = 22;
            work->step_time = 0;
        }
        break;
    case 22:
        if ((n = zk10thnk_aim(work))) {
            work->plan_step = n;
            work->step_time = 0;
        }
        break;
    }
    if (zk10com.tick / 4 % 4 == work->slot) {
        if (work->zone == 255) {
            if (work->zone_now != zk10com_player_zone) {
                if (work->rank_range <= 4000) {
                    if (work->rank_range < work->player_dist || work->sight != 2) {
                        zk10thnk_plan_alert(work);
                    }
                } else if (work->rank_range < work->player_dist) {
                    zk10thnk_plan_alert(work);
                }
            }
        } else if (work->sight != 2 && !zone_contains_point(work->ctrl.map->hzd, &work->ctrl.pos, work->zone)) {
            zk10thnk_plan_alert(work);
        }
    }
    if (work->sight == 2) {
        zk10com_target_player();
        work->alert = 255;
    }
}

// Plan 8: to the player's place, then plan 9 (step 22), sooner within rank_range when that is 7000 up or the
// player is seen; zk10com.c's target at the player each frame.
void zk10thnk_to_player(zako10_work *work)
{
    int n;

    switch (work->plan_step) {
    case 14:
        zk10thnk_goal_player(work);
        if (zk10thnk_go(work)) {
            work->plan_step = 15;
            work->step_time = 0;
        }
        break;
    case 15:
        n = zk10thnk_go_player(work);
        if (n < 0) {
            work->plan_step = 14;
            work->step_time = 0;
        } else if (n > 0) {
            work->plan = 9;
            work->plan_step = 22;
            work->step_time = 0;
        }
        break;
    }
    if (work->player_dist < work->rank_range && (work->rank_range >= 7000 || work->sight == 2)) {
        work->plan = 9;
        work->plan_step = 22;
        work->step_time = 0;
    }
    if (work->sight == 2) {
        work->alert = 255;
    }
    zk10com_target_player();
}

// Plan 10: to its goal (its post, or zk10com.c's target), then plan 9; with no post a noise starts plan 7
// (step 13), else being seen starts plan 9.
void zk10thnk_to_post(zako10_work *work)
{
    if (work->plan_step == 23 && zk10thnk_go(work)) {
        work->plan = 9;
        work->plan_step = 22;
        work->step_time = 0;
    }
    if (work->zone == 255 && (work->senses & 1)) {
        zk10com_target_player();
        work->plan = 7;
        work->plan_step = 13;
        work->step_time = 0;
    } else if (work->sight == 2) {
        work->plan = 9;
        work->plan_step = 22;
        work->step_time = 0;
    }
}

// Mode 0: on its route (plans 6, 0 and 7); zk10com.c's alert (a phase) starts plan 10.
void zk10thnk_mode_route(zako10_work *work)
{
    switch (work->plan) {
    case 6:
        zk10thnk_route_back(work);
        break;
    case 0:
        zk10thnk_route(work);
        break;
    case 7:
        work->ctrl.attribute |= 0x1000;
        zk10thnk_notice(work);
        break;
    }
    if (zk10com.phase) {
        zk10thnk_plan_target(work);
    }
}

// Mode 1: alerted (plans 8, 9, 10 and 7); searching once zk10com.c's phase is not 1.
void zk10thnk_mode_alert(zako10_work *work)
{
    switch (work->plan) {
    case 8:
        zk10thnk_to_player(work);
        break;
    case 9:
        zk10thnk_attack(work);
        break;
    case 10:
        zk10thnk_to_post(work);
        break;
    case 7:
        zk10thnk_notice(work);
        break;
    }
    if (zk10com.phase != 1) {
        zk10thnk_plan_search(work);
    }
}

// Each frame from zk10act.c: the mode's plan, which sets goal_dir and the orders; then the alert, 255 once
// zk10com.c has let the soldiers back, else 0 (and the control's attribute 0).
void zk10thnk_run(zako10_work *work)
{
    work->goal_dir = -1;
    work->orders = 0;
    switch (work->mode) {
    case 0:
        work->act.no_walls = 1;
        zk10thnk_mode_route(work);
        break;
    case 1:
        work->act.no_walls = 1;
        zk10thnk_mode_alert(work);
        break;
    }
    if (zk10com_back > 0) {
        work->alert = 255;
    } else {
        work->alert = 0;
        work->ctrl.attribute = 0;
    }
}

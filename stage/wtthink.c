// A guard's thinking: its mode (on its route, alerted, searching), the plan in the mode and the plan's steps, and
// the goal and the way there along the map's zones.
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
#include "util.h"
#include "line.h"
#include "geom.h"
#include "watcher.h"
#include "wtact.h"
#include "command.h"
#include "wtthink.h"

extern int gv_frame_count;
extern int gamed_alert_timer;
extern SVECTOR gamed_player_pos;
extern SVECTOR noise_pos;
// In each stage's data:
extern int wtthink_point_orders[32];    // a route point's order, by its code's bits 0-4: the orders' bits; 31 a
                                        // route change
extern unsigned short wtthink_point_chances[4]; // percent of passes a point's order is kept: 100, 50, 25, 10
extern char wtthink_now_zone[];     // " now zone = %d r_zone=%d\n"
extern char wtthink_err_route[];    // " Err Err Err Not Link Route [%d] to [%d] !!!\n"
extern char wtthink_err_zone[];     // "!!!!!!Err No Zone ID In Gcl !!!!!!!!\n"
extern char wtthink_restricted_zone[]; // " restricted zone = %d \n"
extern char wtthink_before_zone[];  // " before zone = %d \n"
extern char wtthink_flash_name[];   // "kirari01"
extern char wtthink_map_before[];   // "bef map name =%d \n"
extern char wtthink_map_after[];    // "aft map name =%d \n"
extern char wtthink_route_text[];   // " Root Change !!\n"

void asiato_place(int i, SVECTOR *out);
int asiato_follow(hzd_handler *hzd, int last, SVECTOR *pos);
void asiato_clear(void);
int asiato_last(void);
void *eyeflash_new(MATRIX *follow, SVECTOR *pos, int unused, int dy);

int wtthink_go_near(watcher_work *work, int dist);
void wtthink_face_goal(watcher_work *work);

int wtthink_restricted(watcher_work *work, hzd_zone *z)
{
    int i;

    for (i = 0; i < work->n_j; i++) {
        if (z->map_z == work->j[i]) {
            return 1;
        }
    }
    return 0;
}

// The last zone on the way from its own to r_zone before one that is restricted.
int wtthink_last_open(watcher_work *work, int r_zone)
{
    hzd_handler *hzd;
    hzd_zone *z;
    SVECTOR pos;
    int now;
    int next;
    int to;

    hzd = work->ctrl.map->hzd;
    now = zone_locate(hzd, &work->ctrl.pos, -1) & 0xFF;
    z = &hzd->hzm->zones[now];
    pos.vx = z->x;
    pos.vy = z->y;
    pos.vz = z->z;
    to = (r_zone & 0xFF) | ((r_zone & 0xFF) << 8);
    for (;;) {
        printf(wtthink_now_zone, now, r_zone);
        next = zone_step(hzd, (now & 0xFF) | ((now & 0xFF) << 8), to, &pos);
        if (next == now) {
            printf(wtthink_err_route, now, r_zone);
            return now;
        }
        z = &hzd->hzm->zones[next];
        if (wtthink_restricted(work, z)) {
            return now;
        }
        pos.vx = z->x;
        pos.vy = z->y;
        pos.vz = z->z;
        now = next;
    }
}

void wtthink_goal_zone(watcher_work *work, int zone)
{
    hzd_zone *z;
    map_record *map;

    work->goal_zone = zone | zone << 8;
    z = &work->ctrl.map->hzd->hzm->zones[zone];
    work->goal_pos.vx = z->x;
    work->goal_pos.vy = z->y;
    work->goal_pos.vz = z->z;
    if ((map = map_find_zone(1 << z->map_z))) {
        work->goal_map = map->bits;
    } else {
        printf(wtthink_err_zone);
    }
}

void wtthink_goal_home(watcher_work *work)
{
    work->goal_zone = work->home_zone;
    work->goal_pos = work->home_pos;
    work->goal_map = work->home_map;
}

void wtthink_goal_slot(watcher_work *work)
{
    work->goal_zone = command_slot_zones[work->slot];
    work->goal_pos = command_slot_points[work->slot];
    work->goal_map = command_slot_maps[work->slot];
}

// The goal at the noise's zone, or with 'j' the last open zone on the way there.
// Not built: kept as assembly until it matches (open-items.md).
void wtthink_goal_noise(watcher_work *work)
{
    hzd_zone *z;
    map_record *map;
    int zone;

    zone = zone_locate(control_list[0]->map->hzd, &noise_pos, -1) & 0xFF;
    z = &control_list[0]->map->hzd->hzm->zones[zone];
    if (work->n_j && wtthink_restricted(work, z)) {
        printf(wtthink_restricted_zone, zone);
        zone = wtthink_last_open(work, zone);
        printf(wtthink_before_zone, zone);
        wtthink_goal_zone(work, zone);
        return;
    }
    work->goal_zone = zone << 8 | zone;
    work->goal_pos.vx = z->x;
    work->goal_pos.vy = z->y;
    work->goal_pos.vz = z->z;
    if ((map = map_find_zone(1 << z->map_z))) {
        work->goal_map = map->bits;
    } else {
        printf(wtthink_err_zone);
        work->goal_map = command_slot_maps[work->slot];
    }
}

// With 'b' 'Q': a wall between two zones on the floor (y 0), tested 500 up.
int wtthink_wall_between(watcher_work *work, int from, int to)
{
    hzd_handler *hzd;
    hzd_zone *a;
    hzd_zone *b;
    SVECTOR p;
    SVECTOR q;

    if (work->fB79 != 'Q') {
        return 0;
    }
    hzd = work->ctrl.map->hzd;
    a = &hzd->hzm->zones[from];
    b = &hzd->hzm->zones[to];
    if (a->y != 0 || b->y != 0) {
        return 0;
    }
    p.vx = a->x;
    p.vy = a->y + 500;
    p.vz = a->z;
    q.vx = b->x;
    q.vy = b->y + 500;
    q.vz = b->z;
    return line_test(hzd, &p, &q, 8, 2) != 0;
}

// The goal at a zone linked to its own, from one picked by its x: not restricted, in a map in use or its own
// map's, no wall between, and not another guard's; else its own (none_near 1).
// Not built: kept as assembly until it matches (open-items.md).
void wtthink_goal_near(watcher_work *work)
{
    hzd_handler *hzd;
    hzd_zone *home;
    hzd_zone *z;
    map_record *map;
    int links[6];
    int here;
    int zone;
    int n;
    int k;
    int i;

    hzd = work->ctrl.map->hzd;
    i = 0;
    zone = zone_locate(hzd, &work->ctrl.pos, -1) & 0xFF;
    home = &hzd->hzm->zones[zone];
    n = zone_get_links(hzd, zone, links);
    work->none_near = 1;
    here = zone;
    if (n > 0) {
        k = abs(work->ctrl.pos.vx % n);
        for (; i < n; i++) {
            zone = links[k];
            z = &work->ctrl.map->hzd->hzm->zones[zone];
            if (!wtthink_restricted(work, z)) {
                if ((map = map_find_zone(1 << z->map_z))) {
                    if (!map->added && home->map_z != z->map_z) {
                        goto next;
                    }
                    if (wtthink_wall_between(work, here, zone)) {
                        goto next;
                    }
                } else {
                    printf(wtthink_err_zone);
                }
                if (!command_claimed(zone)) {
                    command_claim(work->slot, zone);
                    work->none_near = 0;
                    break;
                }
            }
        next:
            k++;
            if (k >= n) {
                k = 0;
            }
            zone = here;
        }
    } else {
        work->none_near = 0;
    }
    z = &hzd->hzm->zones[zone];
    work->goal_zone = zone << 8 | zone;
    work->goal_pos.vx = z->x;
    work->goal_pos.vy = z->y;
    work->goal_map = command_player_map;
    work->goal_pos.vz = z->z;
}

// The goal at command.c's target, or with 'j' the last open zone before it.
void wtthink_goal_target(watcher_work *work)
{
    int zone;

    if (!work->n_j) {
        work->goal_zone = command.target_zone;
    } else {
        zone = (unsigned char)command.target_zone;
        if (wtthink_restricted(work, &work->ctrl.map->hzd->hzm->zones[zone])) {
            wtthink_goal_zone(work, wtthink_last_open(work, zone));
            return;
        }
        work->goal_zone = command.target_zone;
    }
    work->goal_pos = command.target_pos;
    work->goal_map = command.target_map;
}

// The goal at its post, the 'n' zone.
// Not built: kept as assembly until it matches (open-items.md).
void wtthink_goal_post(watcher_work *work)
{
    hzd_zone *z;
    int zone;

    zone = work->zone;
    work->goal_zone = zone | zone << 8;
    z = &work->ctrl.map->hzd->hzm->zones[zone];
    work->goal_pos.vx = z->x;
    work->goal_pos.vy = z->y;
    work->goal_pos.vz = z->z;
    work->goal_map = work->home_map;
}

void wtthink_next_point(watcher_work *work)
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

void wtthink_goal_print(watcher_work *work)
{
    asiato_place(work->fB9C[4], &work->goal_pos);
    work->goal_zone = zone_locate(work->ctrl.map->hzd, &work->goal_pos, -1);
    work->goal_map = work->ctrl.map->bits;
}

// The plans: each sets the plan, its first step and, for some, the mode.
void wtthink_plan_route(watcher_work *work)
{
    work->mode = 0;
    work->plan = 0;
    work->plan_step = 0;
    work->step_time = 0;
    work->point_skip = 0;
    work->run = 0;
}

void wtthink_plan_notice(watcher_work *work)
{
    work->plan = 7;
    work->plan_step = 14;
    work->step_time = 0;
}

void wtthink_plan_alert(watcher_work *work)
{
    if (work->zone == 255) {
        work->mode = 1;
        work->plan = 8;
        work->plan_step = 19;
    } else {
        work->mode = 1;
        work->plan = 10;
        work->plan_step = 28;
        wtthink_goal_post(work);
    }
    work->step_time = 0;
    work->run = 1;
}

void wtthink_plan_attack(watcher_work *work)
{
    work->mode = 1;
    work->plan = 9;
    work->plan_step = 27;
    work->step_time = 32;
    work->run = 1;
}

void wtthink_plan_target(watcher_work *work)
{
    if (work->zone == 255) {
        wtthink_goal_target(work);
        work->mode = 1;
        if (command.target_seen == 1) {
            work->plan = 8;
            work->plan_step = 18;
        } else {
            work->plan = 10;
            work->plan_step = 29;
        }
    } else {
        wtthink_goal_post(work);
        work->mode = 1;
        work->plan = 10;
        work->plan_step = 28;
    }
    work->step_time = 0;
    work->run = 1;
}

void wtthink_plan_post(watcher_work *work)
{
    work->mode = 1;
    work->plan = 10;
    if (work->zone == 255) {
        work->plan_step = 29;
    } else {
        wtthink_goal_post(work);
        work->plan_step = 28;
    }
    work->step_time = 0;
    work->run = 1;
}

void wtthink_plan_hit(watcher_work *work)
{
    work->plan = 4;
    if ((work->doing & 0x10) && (work->senses & 8)) {
        work->plan_step = 14;
    } else {
        work->plan_step = 4;
    }
    work->step_time = 0;
    work->fB9C[2] = 0;
}

void wtthink_plan_search(watcher_work *work)
{
    command.target_seen = 0;
    if (work->doing & 4) {
        work->mode = 2;
        wtthink_plan_hit(work);
        work->run = 0;
        return;
    }
    if (work->zone != 255) {
        if (zone_contains_point(work->ctrl.map->hzd, &work->ctrl.pos, work->zone)) {
            work->mode = 2;
            work->plan = 13;
            work->plan_step = 34;
            work->search_step = 3;
            work->run = 0;
        } else {
            wtthink_goal_post(work);
            work->mode = 2;
            work->plan = 11;
            work->run = 1;
        }
    } else if (work->rank_range >= 30000) {
        work->mode = 2;
        work->plan = 13;
        work->plan_step = 34;
        work->search_step = 3;
        work->run = 0;
    } else {
        work->mode = 2;
        work->plan = 11;
        work->run = 1;
    }
    work->step_time = 0;
}

void wtthink_plan_noise(watcher_work *work)
{
    switch (gamed_noise_level) {
    case 5:
        work->plan = 1;
        work->plan_step = 8;
        break;
    case 200:
        wtthink_goal_noise(work);
        command_noise_target();
        work->plan = 1;
        if (work->doing & 0x10) {
            work->plan_step = 15;
        } else {
            work->plan_step = 6;
        }
        break;
    case 255:
        wtthink_goal_noise(work);
        command_noise_target();
        work->plan = 7;
        work->plan_step = 16;
        break;
    case 100:
    default:
        wtthink_goal_noise(work);
        work->plan = 1;
        if (work->doing & 0x10) {
            work->plan_step = 14;
        } else {
            work->plan_step = 5;
        }
        work->fB9C[0] = 0;
        break;
    }
    work->step_time = 0;
}

void wtthink_plan_seen(watcher_work *work)
{
    work->plan = 2;
    work->plan_step = 5;
    work->step_time = 0;
}

void wtthink_plan_prints(watcher_work *work)
{
    work->plan = 5;
    work->plan_step = 5;
    work->fB9C[4] = asiato_last();
    work->step_time = 0;
}

// Runs if the goal is 200 or more away by the route table.
void wtthink_pace(watcher_work *work)
{
    hzd_handler *hzd;
    int zone;

    hzd = work->ctrl.map->hzd;
    zone = zone_locate(hzd, &work->ctrl.pos, -1);
    work->zone_now = zone;
    if (zone_route_cost(hzd, zone & 0xFF, work->goal_zone & 0xFF) < 200) {
        work->run = 0;
    } else {
        work->run = 1;
    }
}

// Looking left and right, the order by its slot, for 90 frames.
int wtthink_look_about(watcher_work *work)
{
    int t;
    int n;

    t = work->look_time;
    n = t / 30;
    n += work->slot;
    if (n == 1 || n == 4) {
        work->orders |= 2;
    } else if (n == 2 || n == 5) {
        work->orders |= 1;
    }
    if (t > 90) {
        work->look_time = 0;
        return 1;
    }
    work->look_time++;
    return 0;
}

// Turning about, and back on frame 24.
int wtthink_turn_about(watcher_work *work)
{
    int t;

    t = work->look_time;
    if (t == 0) {
        work->ctrl.turn.vy = (work->ctrl.turn.vy + 2048) & 0xFFF;
    }
    if (t == 24) {
        work->ctrl.turn.vy = (work->ctrl.turn.vy + 2048) & 0xFFF;
    }
    if (t > 30) {
        work->look_time = 0;
        return 1;
    }
    work->look_time++;
    return 0;
}

int wtthink_face_player(watcher_work *work)
{
    work->step_time++;
    work->goal_dir = work->player_dir;
    return 0;
}

int wtthink_pause(watcher_work *work)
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

// The direction to the next place on the way to the goal, a zone at a time (rank bit 0: the first of equal
// ways, to the zone's middle; else the last, 230 beside it); -1 once in the goal's zone, facing the goal.
int wtthink_way(watcher_work *work)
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
        if (zone_contains_point(hzd, &work->ctrl.pos, work->goal_zone & 0xFF)) {
            work->way_pos = work->goal_pos;
            work->way_zone = goal;
            vec_sub(&work->way_pos, &work->ctrl.pos, &d);
            work->goal_dir = vec_dir(&d);
            return -1;
        }
        if (!(work->rank & 1)) {
            next = zone_step_last(hzd, now, goal, &work->ctrl.pos);
            z = &hzd->hzm->zones[next];
            if (gamed_player_pos.vx & 1) {
                work->way_pos.vx = z->x + 230;
            } else {
                work->way_pos.vx = z->x - 230;
            }
            if (gamed_player_pos.vz & 1) {
                work->way_pos.vz = z->z + 230;
            } else {
                work->way_pos.vz = z->z - 230;
            }
            work->way_pos.vy = z->y;
        } else {
            next = zone_step(hzd, now, goal, &work->ctrl.pos);
            z = &hzd->hzm->zones[next];
            work->way_pos.vx = z->x;
            work->way_pos.vy = z->y;
            work->way_pos.vz = z->z;
        }
        work->way_zone = (next & 0xFF) | ((next & 0xFF) << 8);
    }
    vec_sub(&work->way_pos, &work->ctrl.pos, &d);
    return vec_dir(&d);
}

// The 'r' route from the home map's file; -1 if it has no points.
int wtthink_load_route(watcher_work *work)
{
    map_record *map;
    watcher_route *route;
    watcher_route_point *src;
    int i;

    map = map_from_bits(work->home_map);
    route = (watcher_route *)map->hzd->hzm->entries;
    route += work->route;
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
    }
    work->home_pos = work->points[0];
    work->home_zone = zone_locate(map->hzd, &work->home_pos, -1);
    return 0;
}

// A route point's code: bits 0-4 its order (16 up: kept while walking on), 5-7 its time (times[]; 6: always kept),
// 8-9 its direction, 10-11 its chance (12: if kept, the next's is not); order 31 sets route 10-12 + 8 x 8-9; 1: stop.
// Not built: kept as assembly until it matches (open-items.md).
int wtthink_point_code(watcher_work *work)
{
    int code;
    int chance;
    int order;
    int time;
    int dir;

loop:
    code = work->goal_pos.pad;
    chance = (code & 0x1C00) >> 10;
    order = code & 0x1F;
    time = (code & 0xE0) >> 5;
    dir = (code & 0x300) >> 8;
    if (wtthink_point_orders[order] == 31) {
        work->next_route = chance + dir * 8;
        return 0;
    }
    if (time != 6) {
        if (wtthink_point_chances[chance & 3] <= gv_frame_count % 100 || work->point_skip == 1) {
            work->point_skip = 0;
            wtthink_next_point(work);
            if (wtthink_go_near(work, 350)) {
                goto loop;
            }
            return 0;
        }
        if (chance & 4) {
            work->point_skip = 1;
        }
    }
    work->point_time = work->times[time];
    work->point_orders = wtthink_point_orders[order];
    if (command_flags & 1) {
        if (work->point_orders == 0x80 || work->point_orders == 0x200 || work->point_orders == 0x400 ||
            work->point_orders == 0x800) {
            work->point_orders = 0;
            if (work->point_time == 450) {
                work->point_time = 90;
            }
        }
    }
    if (order == 0 && time == 0) {
        work->point_time = 0;
        work->goal_dir = work->ctrl.rot.vy;
        wtthink_next_point(work);
        return 0;
    }
    if ((order & 0x10) && order != 31) {
        wtthink_next_point(work);
        return 0;
    }
    work->goal_dir = work->dirs[dir];
    return 1;
}

int wtthink_message_came(watcher_work *work)
{
    message *m;
    int n;

    n = (signed char)work->ctrl.n_messages;
    m = work->ctrl.messages;
    for (; n > 0; n--, m++) {
        if (m->data[0] == work->point_skip) {
            return 1;
        }
    }
    return 0;
}

// The point's order kept for its time; with 32001, until a message.
int wtthink_point_wait(watcher_work *work)
{
    if (work->point_time == 32001) {
        if (wtthink_message_came(work)) {
            work->point_skip = 0;
            work->point_time = 0;
            return 1;
        }
        work->orders |= work->point_orders;
        return 0;
    }
    if (work->point_time == 0) {
        return 1;
    }
    work->orders |= work->point_orders;
    work->point_time--;
    return 0;
}

// The steps: each returns 1 when done, else counts a frame in step_time.

// The '!' and the eye's flash, facing the player, 20 frames.
int wtthink_noticed(watcher_work *work)
{
    int t;

    t = work->step_time;
    if (t == 0) {
        wtact_mark(work, 0);
        eyeflash_new(&work->body.head.objs->parts[6].world, &work->ctrl.pos, (int)wtthink_flash_name, 0);
        command_vibrate_time = 10;
    }
    if (t < 20) {
        work->orders |= 0x20;
        work->step_time++;
        return 0;
    }
    return 1;
}

// The '!' facing the goal, 21 frames.
int wtthink_noticed_noise(watcher_work *work)
{
    if (work->step_time == 0) {
        wtact_mark(work, 0);
        wtthink_face_goal(work);
        command_vibrate_time = 10;
    }
    if (work->step_time > 20) {
        return 1;
    }
    work->step_time++;
    return 0;
}

// Off screen while walking: put ahead, 1000 up, in a zone on the way to the goal (zone_route_reach_hidden, within
// 200) whose middle is not on screen either.
int wtthink_warp(watcher_work *work)
{
    control *ctrl;
    hzd_zone *z;
    SVECTOR v;
    map_record *map;
    int now;
    int zone;

    if (work->body.head.objs->on_screen != 0) {
        return 0;
    }
    if (!(work->doing & 0x100)) {
        return 0;
    }
    ctrl = &work->ctrl;
    now = work->zone_now & 0xFF;
    zone = zone_route_reach_hidden(work->ctrl.map->hzd, work->goal_zone & 0xFF, now, 200);
    if (zone == now) {
        return 0;
    }
    z = &ctrl->map->hzd->hzm->zones[zone];
    v.vx = z->x;
    v.vy = z->y;
    v.vz = z->z;
    geom_mark_visible(&v, 1);
    if (v.pad == 1) {
        return 0;
    }
    ctrl->pos.vx = z->x;
    ctrl->pos.vy = z->y + 1000;
    ctrl->pos.vz = z->z;
    printf(wtthink_map_before, ctrl->map->bits);
    if ((map = map_find_zone(1 << z->map_z))) {
        ctrl->map = map;
    } else {
        printf(wtthink_err_zone);
    }
    printf(wtthink_map_after, ctrl->map->bits);
    return 1;
}

// Walking the way to the goal (the way found again every 32 frames); 1 once there.
int wtthink_go(watcher_work *work)
{
    if (!(work->step_time & 0x1F)) {
        work->zone_now = -1;
        work->way_goal = -1;
        wtthink_way(work);
    }
    work->goal_dir = wtthink_way(work);
    if (work->goal_dir < 0) {
        return 1;
    }
    work->step_time++;
    return 0;
}

int wtthink_go_warp(watcher_work *work)
{
    if (wtthink_warp(work)) {
        return 1;
    }
    if (!(work->step_time & 0x1F)) {
        work->zone_now = -1;
        work->way_goal = -1;
        wtthink_way(work);
    }
    work->goal_dir = wtthink_way(work);
    if (work->goal_dir < 0) {
        return 1;
    }
    work->step_time++;
    return 0;
}

// Straight to the goal; 1 within dist in x and z.
int wtthink_go_near(watcher_work *work, int dist)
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

int wtthink_dir_to(SVECTOR *from, SVECTOR *to)
{
    SVECTOR d;

    vec_sub(to, from, &d);
    return vec_dir(&d);
}

void wtthink_face_goal(watcher_work *work)
{
    work->goal_dir = wtthink_dir_to(&work->ctrl.pos, &work->goal_pos);
}

// Each test returns 0, so for dist above 0 it is never 1.
int wtthink_near(SVECTOR *a, SVECTOR *b, int dist)
{
    int x;
    int z;

    x = a->vx - b->vx;
    z = a->vz - b->vz;
    if (x > -dist || x < dist || z > -dist || z < dist) {
        return 0;
    }
    return 1;
}

int wtthink_follow_print(watcher_work *work)
{
    int n;

    n = asiato_follow(work->ctrl.map->hzd, work->fB9C[4], &work->ctrl.pos);
    if (n >= 0) {
        work->fB9C[4] = n;
        return 1;
    }
    work->fB9C[4] = -1;
    return 0;
}

int wtthink_route_change(watcher_work *work)
{
    if (work->next_route != work->route) {
        fprintf(1, wtthink_route_text);
        work->route = work->next_route;
        wtthink_load_route(work);
        return 1;
    }
    return 0;
}

// Kicking a box (one guard at a time, command_flags 0x2000), for 300 frames or until the state ends.
int wtthink_kick_box(watcher_work *work)
{
    if (work->step_time == 0) {
        if (command_flags & 0x2000) {
            work->plan_step = 13;
            return 0;
        }
        command_flags |= 0x2000;
        work->goal_dir = work->player_dir;
    }
    if (work->step_time == 63 && !(work->senses & 0x10) && command.phase == 0) {
        work->voice = 140;
    }
    if (work->state_done) {
        return 1;
    }
    if (work->step_time <= 300) {
        work->orders |= 0x400000;
        work->step_time++;
        return 0;
    }
    return 1;
}

// Posed near (orders 4) while another guard kicks a box.
int wtthink_box_wait(watcher_work *work)
{
    if (!(command_flags & 0x2000)) {
        return 1;
    }
    work->orders |= 4;
    work->step_time++;
    return 0;
}

int wtthink_look_about_2(watcher_work *work)
{
    int t;
    int n;

    t = work->look_time;
    if (t == 0 && work->rank == 0) {
        work->voice = 132;
    }
    n = t / 30;
    n += work->slot;
    if (n == 1 || n == 4) {
        work->orders |= 2;
    } else if (n == 2 || n == 5) {
        work->orders |= 1;
    }
    if (t > 90) {
        work->look_time = 0;
        return 1;
    }
    work->look_time++;
    return 0;
}

// To the goal with the point's order kept for its time.
int wtthink_go_ordered(watcher_work *work)
{
    if (work->point_time) {
        work->orders |= work->point_orders;
        work->point_time--;
    }
    return wtthink_go_near(work, 350) != 0;
}

int wtthink_wait_90(watcher_work *work)
{
    if (work->step_time == 0) {
        work->orders |= 0x1000;
    } else if (work->step_time > 90 || work->state_done) {
        return 1;
    }
    work->step_time++;
    return 0;
}

// A noise: a '?' (fB9C[0] the noises heard), facing the player.
int wtthink_huh(watcher_work *work)
{
    if (work->doing & 0x80) {
        work->orders |= 0x800000;
    }
    if (work->step_time == 0) {
        if (!command.phase) {
            if (work->fB9C[0] < 2) {
                work->voice = 136;
            }
            if (work->fB9C[0] < 4) {
                wtact_mark(work, 4);
            }
            if (!(work->doing & 0x80)) {
                work->goal_dir = work->player_dir;
            }
        } else {
            if (work->fB9C[0]) {
                return 1;
            }
            work->voice = 149;
            wtact_mark(work, 4);
            work->goal_dir = work->player_dir;
        }
    } else {
        work->goal_dir = -1;
    }
    switch (work->fB9C[0]) {
    case 0:
        if (work->step_time > 15) {
            if (!command.phase && !(work->doing & 0x80)) {
                work->voice = 241;
            }
            return 1;
        }
        break;
    case 1:
    case 2:
        if (work->step_time > 47) {
            return 1;
        }
        break;
    case 3:
        return 1;
    }
    work->step_time++;
    return 0;
}

int wtthink_glance(watcher_work *work)
{
    if (work->step_time == 0) {
        work->goal_dir = work->player_dir;
    }
    if (work->step_time > 14) {
        return 1;
    }
    work->step_time++;
    return 0;
}

// Turning to the noise with a '?', 31 frames from the last noise.
int wtthink_face_noise(watcher_work *work)
{
    SVECTOR d;

    vec_sub(&noise_pos, &work->ctrl.pos, &d);
    work->goal_dir = vec_dir(&d);
    work->orders |= 0x2000000;
    if (work->step_time == 0) {
        wtact_mark(work, 4);
    }
    if (work->step_time > 30) {
        return 1;
    }
    if (work->senses & 1) {
        work->step_time = 1;
    } else {
        work->step_time++;
    }
    return 0;
}

int wtthink_seen_mark(watcher_work *work)
{
    if (work->step_time == 0) {
        if (command.phase == 0) {
            work->voice = 136;
        } else {
            work->voice = 150;
        }
        wtact_mark(work, 5);
        work->goal_dir = work->player_dir;
    } else {
        work->goal_dir = -1;
    }
    if (work->step_time > 15) {
        return 1;
    }
    work->step_time++;
    return 0;
}

int wtthink_hit_wait(watcher_work *work)
{
    if (work->step_time >= 3 && (work->doing & 1)) {
        return 1;
    }
    work->step_time++;
    return 0;
}

int wtthink_hit_look(watcher_work *work)
{
    if (work->step_time == 0) {
        work->goal_dir = work->player_dir;
    }
    if (work->step_time == 30) {
        work->voice = 136;
        wtact_mark(work, 5);
    }
    if (work->step_time >= 30 && wtthink_look_about(work)) {
        return 1;
    }
    work->step_time++;
    return 0;
}

int wtthink_print_mark(watcher_work *work)
{
    if (work->step_time == 0) {
        work->voice = 136;
        wtact_mark(work, 4);
        work->goal_dir = work->player_dir;
    } else {
        work->goal_dir = -1;
    }
    if (work->step_time > 15) {
        if (command.phase == 0) {
            work->voice = 243;
        }
        return 1;
    }
    work->step_time++;
    return 0;
}

int wtthink_noise_look(watcher_work *work)
{
    if (work->step_time == 20) {
        wtact_mark(work, 5);
        if (command.phase == 0) {
            work->voice = 244;
        } else {
            work->voice = 132;
        }
    }
    if (wtthink_look_about(work)) {
        return 1;
    }
    work->step_time++;
    return 0;
}

int wtthink_print_look(watcher_work *work)
{
    if (work->step_time == 20) {
        wtact_mark(work, 5);
        work->voice = 244;
    }
    if (wtthink_look_about(work)) {
        return 1;
    }
    work->step_time++;
    return 0;
}

int wtthink_seen_look(watcher_work *work)
{
    work->orders |= 4;
    if (work->step_time == 20) {
        wtact_mark(work, 5);
        if (command.phase == 0) {
            work->voice = 242;
        }
    }
    if (work->step_time > 120) {
        return 1;
    }
    work->step_time++;
    return 0;
}

// To its slot's place: -1 if not in the goal's map, or (every other 16 frames) 2 or more zones from it.
int wtthink_go_slot(watcher_work *work)
{
    wtthink_goal_slot(work);
    if (!(work->ctrl.map->bits & work->goal_map)) {
        return -1;
    }
    if (work->step_time & 0x10) {
        work->zone_now = zone_locate(work->ctrl.map->hzd, &work->ctrl.pos, -1);
        if (zone_relation(work->ctrl.map->hzd, work->zone_now, work->goal_zone) >= 2) {
            return -1;
        }
    }
    return wtthink_go_near(work, 1500);
}

// Aiming (orders 0x10000) and shooting (0x40000) on even frames below 9, 12 frames from a random start.
int wtthink_shoot(watcher_work *work)
{
    int t;

    work->orders |= 0x10000;
    t = work->step_time;
    if (t == 0) {
        work->step_time = rand_below(8);
    }
    if (t < 9 && !(t & 1)) {
        work->orders |= 0x40000;
    }
    if (t >= 12) {
        return 1;
    }
    work->goal_dir = work->player_dir;
    work->step_time++;
    return 0;
}

// A grenade (0x100000) on frame 30; none with 'b' 'G'.
int wtthink_throw(watcher_work *work)
{
    work->orders |= 0x10000;
    if (work->fB79 == 'G') {
        return 1;
    }
    if (work->step_time == 30) {
        work->orders |= 0x100000;
        if (work->doing & 1) {
            work->voice = 131;
        }
    } else if (work->state_done || work->step_time > 150) {
        return 1;
    }
    work->goal_dir = work->player_dir;
    work->step_time++;
    return 0;
}

int wtthink_punch(watcher_work *work)
{
    work->orders |= 0x10000;
    if (work->step_time == 0) {
        work->orders |= 0x200000;
    } else if (work->body.head.action_state || work->step_time > 30) {
        return 1;
    }
    work->goal_dir = work->player_dir;
    work->step_time++;
    return 0;
}

int wtthink_shoot_2(watcher_work *work)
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

// Aiming at the player, then the next attack step: 24 a grenade, 21 or 26 shots, 25 a blow within 1000.
int wtthink_attack_choice(watcher_work *work)
{
    int zone;

    work->orders |= 0x10000;
    work->goal_dir = work->player_dir;
    zone = work->zone;
    if (zone == 255) {
        if (work->step_time == 16) {
            work->step_time += rand_below(14);
        }
        if (work->step_time > 32) {
            if (!work->rank && work->alert == 255 && (gamed_flags & 0x40000002) && !work->sight) {
                return 24;
            }
            if (work->player_dist < command_shoot_range && work->sight == 2) {
                if (work->player_dist < 1000 && !(gamed_flags & 0x1060)) {
                    return 25;
                }
                return 21;
            }
        }
    } else {
        if (work->player_dist < command_shoot_range && work->sight == 2 && (work->step_time & 1)) {
            if (work->player_dist < 1000 && !(gamed_flags & 0x1060)) {
                return 25;
            }
            return 26;
        }
        if (work->step_time > 32 && !work->rank && work->alert == 255 && (gamed_flags & 0x40000002) &&
            !work->sight) {
            return 24;
        }
    }
    work->step_time++;
    return 0;
}

int wtthink_search_slot(watcher_work *work)
{
    switch (work->search_step) {
    case 3:
        if (wtthink_look_about(work)) {
            work->search_step = 1;
            work->step_time = 0;
            wtthink_goal_slot(work);
        }
        work->step_time++;
        break;
    case 1:
        if (wtthink_go(work)) {
            work->search_step = 3;
            work->step_time = 0;
        }
        break;
    }
    return 0;
}

int wtthink_search_near(watcher_work *work)
{
    switch (work->search_step) {
    case 0:
        if (wtthink_look_about_2(work)) {
            work->search_step = 2;
            wtthink_goal_near(work);
            work->step_time = 0;
        }
        break;
    case 3:
        if (wtthink_look_about(work)) {
            work->search_step = 2;
            wtthink_goal_near(work);
            work->step_time = 0;
        }
        work->step_time++;
        break;
    case 2:
        if (wtthink_go_near(work, 250)) {
            wtthink_goal_near(work);
            work->step_time = 0;
        }
        break;
    }
    return 0;
}

// Plan 6: back to its route after searching.
void wtthink_route_back(watcher_work *work)
{
    int s;

    if (work->plan_step == 3 && wtthink_pause(work)) {
        wtthink_goal_home(work);
        work->point_at = work->n_points;
        wtthink_plan_route(work);
        work->run = 1;
    }
    s = work->senses;
    if (s & 4) {
        wtthink_plan_hit(work);
    } else if (s & 1) {
        wtthink_plan_noise(work);
    } else if (work->alert >= 2) {
        wtthink_plan_notice(work);
    }
}

// Plan 0: from point to point of its route, each point's order kept for its time.
void wtthink_route(watcher_work *work)
{
    int s;

    switch (work->plan_step) {
    case 0:
        if (wtthink_go(work)) {
            work->run = 0;
            work->plan_step = 1;
            work->step_time = 0;
            work->point_at--;
            wtthink_next_point(work);
            work->point_time = 0;
        }
        break;
    case 1:
        if (wtthink_go_ordered(work)) {
            if (wtthink_route_change(work)) {
                wtthink_goal_home(work);
                work->point_at = work->n_points;
                wtthink_plan_route(work);
                break;
            }
            if (wtthink_point_code(work)) {
                work->plan_step = 2;
                if (angle_dist(work->goal_dir, work->ctrl.rot.vy) < 128) {
                    work->goal_dir = -1;
                }
            }
            work->step_time = 0;
            return;
        }
        if (work->senses & 0x40) {
            wtthink_plan_seen(work);
            work->plan_step = 12;
            return;
        }
        break;
    case 2:
        if (wtthink_point_wait(work)) {
            if (wtthink_route_change(work)) {
                wtthink_goal_home(work);
                work->point_at = work->n_points;
                wtthink_plan_route(work);
                break;
            }
            wtthink_next_point(work);
            if (wtthink_go_near(work, 350)) {
                if (!wtthink_point_code(work)) {
                    if (wtthink_route_change(work)) {
                        wtthink_goal_home(work);
                        work->point_at = work->n_points;
                        wtthink_plan_route(work);
                        break;
                    }
                } else {
                    if (angle_dist(work->goal_dir, work->ctrl.rot.vy) < 128) {
                        work->goal_dir = -1;
                    }
                    work->step_time = 0;
                    break;
                }
            }
            work->plan_step = 1;
            work->step_time = 0;
        }
        break;
    }
    if (wtthink_route_change(work)) {
        wtthink_goal_home(work);
        work->point_at = work->n_points;
        wtthink_plan_route(work);
    }
    s = work->senses;
    if (s & 4) {
        wtthink_plan_hit(work);
    } else if (s & 2) {
        wtthink_plan_seen(work);
    } else if (s & 1) {
        wtthink_plan_noise(work);
    } else if (s & 0x10) {
        wtthink_plan_prints(work);
    } else if (work->alert >= 3) {
        command_target_player();
        wtthink_plan_notice(work);
    }
}

// Plan 3.
void wtthink_none(watcher_work *work)
{
}

// After a plan: back to its route if command.c's alert is off, else searching.
static __inline__ void wtthink_resume(watcher_work *work)
{
    if (!command.phase) {
        work->point_at--;
        wtthink_next_point(work);
        wtthink_plan_route(work);
        wtthink_pace(work);
    } else {
        wtthink_plan_search(work);
    }
}

// Plan 4: hit.
void wtthink_hit(watcher_work *work)
{
    switch (work->plan_step) {
    case 14:
        if (wtthink_wait_90(work)) {
            work->plan_step = 5;
            work->step_time = 0;
        }
        break;
    case 4:
        if (wtthink_hit_wait(work)) {
            work->plan_step = 5;
            work->step_time = 0;
        }
        break;
    case 5:
        if (wtthink_hit_look(work)) {
            wtthink_resume(work);
        }
        if ((work->senses & 1) && (gamed_noise_level == 200 || gamed_noise_level == 255)) {
            wtthink_goal_noise(work);
            command_noise_target();
            work->plan = 7;
            work->plan_step = 16;
            work->step_time = 0;
            return;
        }
        if (work->senses & 2) {
            wtthink_plan_seen(work);
            return;
        }
        break;
    }
    if ((work->senses & 4) && !(work->senses & 8)) {
        wtthink_plan_hit(work);
        return;
    }
    if (work->alert >= 2) {
        wtthink_plan_notice(work);
    }
}

// Plan 2: the player seen (not alerted).
void wtthink_seen(watcher_work *work)
{
    int s;

    switch (work->plan_step) {
    case 5:
        if (wtthink_seen_mark(work)) {
            wtthink_goal_slot(work);
            work->plan_step = 9;
            work->step_time = 0;
            if (command.phase == 0) {
                work->run = 0;
            } else {
                work->run = 1;
            }
        }
        break;
    case 9:
        if (wtthink_go(work)) {
            work->plan_step = 10;
            work->step_time = 0;
        }
        if (wtthink_near(&work->goal_pos, &work->ctrl.pos, 1500)) {
            work->plan_step = 11;
            work->step_time = 0;
        }
        if (work->player_dist < 1500 && ((signed char)work->senses & 0x80)) {
            if ((work->senses & 0x10) || work->mode == 2) {
                work->plan_step = 12;
            } else {
                work->plan_step = 11;
            }
            work->step_time = 0;
        }
        break;
    case 10:
        if (wtthink_go_near(work, 1500)) {
            work->goal_dir = work->player_dir;
            s = work->senses;
            if ((s & 0x10) || work->mode == 2) {
                if (s & 0x80) {
                    work->plan_step = 12;
                } else {
                    work->plan_step = 11;
                }
            } else {
                work->plan_step = 11;
            }
            work->step_time = 0;
        }
        break;
    case 11:
        if (wtthink_seen_look(work)) {
            wtthink_resume(work);
        }
        break;
    case 12:
        if (wtthink_kick_box(work)) {
            wtthink_resume(work);
        }
        break;
    case 13:
        if (wtthink_box_wait(work)) {
            wtthink_resume(work);
        }
        break;
    }
    if (work->alert >= 2 || (work->senses & 2)) {
        wtthink_plan_notice(work);
        return;
    }
    if (work->senses & 4) {
        wtthink_plan_hit(work);
        return;
    }
    if (work->senses & 1) {
        switch (gamed_noise_level) {
        case 255:
            wtthink_goal_noise(work);
            command_noise_target();
            work->plan = 7;
            work->plan_step = 16;
            break;
        case 100:
        default:
            wtthink_plan_notice(work);
            break;
        }
        work->step_time = 0;
    }
}

// Plan 1: a noise heard (not alerted).
void wtthink_noise(watcher_work *work)
{
    int s;

    switch (work->plan_step) {
    case 15:
        if (wtthink_wait_90(work)) {
            work->plan_step = 6;
            work->step_time = 0;
        }
        break;
    case 6:
        if (wtthink_glance(work)) {
            wtthink_goal_noise(work);
            command_noise_target();
            work->plan = 7;
            work->plan_step = 16;
        }
        break;
    case 14:
        if (wtthink_wait_90(work)) {
            work->plan_step = 5;
            work->step_time = 0;
        }
        break;
    case 5:
        if (wtthink_huh(work)) {
            if (work->doing & 0x80) {
                work->plan = 0;
                work->plan_step = 2;
                work->step_time = 0;
            } else {
                work->fB9C[0]++;
                work->plan_step = 9;
                if (!command.phase && work->fB9C[0] < 2) {
                    work->run = 0;
                } else {
                    work->run = 1;
                }
                work->step_time = 0;
            }
        }
        break;
    case 9:
        if (wtthink_go(work)) {
            work->plan_step = 11;
            work->step_time = 0;
        }
        if (work->step_time > 32 && (work->senses & 1) && work->fB9C[0] < 3) {
            wtthink_goal_noise(work);
            work->plan_step = 5;
            work->step_time = 0;
        }
        break;
    case 11:
        if (wtthink_noise_look(work)) {
            wtthink_resume(work);
        }
        break;
    case 8:
        if (wtthink_face_noise(work)) {
            wtthink_resume(work);
        }
        break;
    }
    if (work->alert >= 3) {
        wtthink_plan_notice(work);
        return;
    }
    s = work->senses;
    if (s & 2) {
        wtthink_plan_seen(work);
    } else if (s & 0x10) {
        wtthink_plan_prints(work);
    } else if (s & 4) {
        wtthink_plan_hit(work);
    } else if ((s & 1) && (gamed_noise_level == 200 || gamed_noise_level == 255)) {
        wtthink_goal_noise(work);
        command_noise_target();
        work->plan = 7;
        work->plan_step = 16;
        work->step_time = 0;
    }
}

// Plan 5: following footprints, 12 at most.
void wtthink_prints(watcher_work *work)
{
    int s;

    switch (work->plan_step) {
    case 5:
        if (wtthink_print_mark(work)) {
            wtthink_goal_print(work);
            work->plan_step = 10;
            work->prints_followed = 0;
            work->run = 0;
            work->step_time = 0;
        }
        break;
    case 10:
        work->orders |= 4;
        if (wtthink_go_near(work, 500)) {
            if (wtthink_follow_print(work)) {
                wtthink_goal_print(work);
                if (++work->prints_followed == 12) {
                    work->plan_step = 32;
                } else {
                    work->goal_dir = work->ctrl.turn.vy;
                }
                work->step_time = 0;
            } else {
                work->plan_step = 11;
                asiato_clear();
                work->step_time = 0;
            }
        }
        break;
    case 32:
        if (wtthink_turn_about(work)) {
            work->plan_step = 10;
            work->prints_followed = 0;
            work->step_time = 0;
        }
        break;
    case 11:
        if (wtthink_print_look(work)) {
            wtthink_resume(work);
        }
        break;
    }
    if (work->alert >= 2) {
        wtthink_plan_notice(work);
    } else {
        s = work->senses;
        if (s & 2) {
            wtthink_plan_seen(work);
            return;
        }
        if (s & 4) {
            wtthink_plan_hit(work);
        } else if (s & 1) {
            wtthink_plan_noise(work);
        } else {
            return;
        }
    }
    asiato_clear();
}

// Plan 7: the player or a loud noise noticed.
void wtthink_notice(watcher_work *work)
{
    switch (work->plan_step) {
    case 14:
        if (wtthink_noticed(work)) {
            wtthink_plan_attack(work);
            if (command.phase == 0) {
                work->voice = 240;
            } else {
                work->voice = 246;
            }
            work->alert = 255;
            command_target_player();
        }
        break;
    case 16:
        if (wtthink_noticed_noise(work)) {
            if (command_loud_count < 2) {
                wtthink_plan_post(work);
            } else {
                command_target_player();
                wtthink_plan_target(work);
            }
            work->alert = 255;
        }
        break;
    case 17:
        command_target_player();
        wtthink_plan_alert(work);
        work->voice = 246;
        work->alert = 255;
        break;
    }
}

// Plan 9: attacking. On its slot's frames, away from its place, it goes back (plan_alert) once the player is out
// of range or sight.
void wtthink_attack(watcher_work *work)
{
    int n;

    switch (work->plan_step) {
    case 21:
        if (wtthink_shoot(work)) {
            work->plan_step = 27;
            work->step_time = 0;
        }
        break;
    case 24:
        if (wtthink_throw(work)) {
            work->plan_step = 27;
            work->step_time = 0;
        }
        break;
    case 25:
        if (wtthink_punch(work)) {
            work->plan_step = 27;
            work->step_time = 0;
        }
        break;
    case 26:
        if (wtthink_shoot_2(work)) {
            work->plan_step = 27;
            work->step_time = 0;
        }
        break;
    case 27:
        if ((n = wtthink_attack_choice(work))) {
            work->plan_step = n;
            work->step_time = 0;
        }
        break;
    }
    if (gv_frame_count / 4 % 4 == work->slot) {
        if (work->zone == 255) {
            if (work->zone_now != command_slot_zones[work->slot]) {
                if (work->rank_range <= 3500) {
                    if (work->rank_range + 1000 < work->player_dist || work->sight != 2) {
                        wtthink_plan_alert(work);
                    }
                } else if (work->rank_range < work->player_dist) {
                    wtthink_plan_alert(work);
                }
            }
        } else if (work->sight != 2 && work->alert != 255 &&
                   !zone_contains_point(work->ctrl.map->hzd, &work->ctrl.pos, work->zone)) {
            wtthink_plan_alert(work);
        }
    }
    if (work->sight == 2) {
        command_target_player();
        work->alert = 255;
    }
}

// Plan 8: to its slot's place.
void wtthink_to_slot(watcher_work *work)
{
    int n;

    switch (work->plan_step) {
    case 18:
        wtthink_goal_slot(work);
        if (wtthink_go_warp(work)) {
            work->plan_step = 19;
            work->step_time = 0;
        }
        break;
    case 19:
        wtthink_goal_slot(work);
        if (wtthink_go(work)) {
            work->plan_step = 20;
            work->step_time = 0;
        }
        break;
    case 20:
        n = wtthink_go_slot(work);
        if (n < 0) {
            work->plan_step = 19;
            work->step_time = 0;
        } else if (n > 0) {
            wtthink_plan_attack(work);
        }
        break;
    }
    if (work->player_dist < work->rank_range && (work->rank_range >= 4000 || work->sight == 2)) {
        wtthink_plan_attack(work);
    }
    if (work->sight == 2) {
        work->alert = 255;
    }
    command_target_player();
}

// Plan 10: to its post, or with no post to command.c's target.
void wtthink_to_post(watcher_work *work)
{
    switch (work->plan_step) {
    case 29:
        if (wtthink_go_warp(work)) {
            work->plan_step = 28;
            work->step_time = 0;
        }
        break;
    case 28:
        if (work->zone != 255 && (work->goal_zone & 0xFF) != work->zone) {
            wtthink_goal_post(work);
        }
        if (wtthink_go(work)) {
            if (command.target_seen == 1 || work->zone != 255) {
                wtthink_plan_attack(work);
            } else {
                work->plan_step = 30;
                work->step_time = 0;
            }
        }
        break;
    case 30:
        if (command.target_seen == 1) {
            wtthink_plan_attack(work);
            return;
        }
        break;
    }
    if (work->zone == 255 || command.target_seen != 1) {
        if (work->sight == 2) {
            if (command.target_seen == 1) {
                work->goal_dir = work->player_dir;
                wtthink_plan_attack(work);
            } else {
                work->plan = 7;
                work->plan_step = 17;
                work->step_time = 0;
            }
        }
    } else if (work->sight == 2) {
        work->goal_dir = work->player_dir;
        wtthink_plan_attack(work);
    }
}

// Plan 11 (searching): to its post or command.c's target, then plan 13.
void wtthink_search_go(watcher_work *work)
{
    if (wtthink_go(work)) {
        work->plan = 13;
        work->plan_step = 34;
        work->search_step = 3;
        work->run = 0;
        work->step_time = 0;
    }
    if (work->alert >= 2) {
        wtthink_plan_notice(work);
    }
    if (work->senses & 2) {
        wtthink_plan_seen(work);
    }
    if (work->senses & 1) {
        wtthink_plan_noise(work);
    }
    if (work->senses & 0x10) {
        wtthink_plan_prints(work);
        work->run = 0;
    } else if (work->senses & 4) {
        wtthink_plan_hit(work);
        work->run = 0;
    }
}

// Plan 12 (searching): to its slot's place until near the player, or the alert's count is low.
void wtthink_search_slot_go(watcher_work *work)
{
    wtthink_goal_slot(work);
    if (wtthink_go(work) || work->player_dist < work->rank_range + 500 || gamed_alert_timer < 150) {
        work->plan = 13;
        work->plan_step = 34;
        work->search_step = 0;
        work->run = 0;
        work->step_time = 0;
    }
    if (work->alert >= 2) {
        wtthink_plan_notice(work);
    }
    if (work->senses & 2) {
        wtthink_plan_seen(work);
    }
    if (work->senses & 1) {
        wtthink_plan_noise(work);
    }
    if (work->senses & 0x10) {
        wtthink_plan_prints(work);
        work->run = 0;
    } else if (work->senses & 4) {
        wtthink_plan_hit(work);
        work->run = 0;
    }
}

// Plan 13 (searching): looking about near its place.
void wtthink_search(watcher_work *work)
{
    int s;

    switch (work->plan_step) {
    case 32:
        wtthink_face_player(work);
        break;
    case 33:
        wtthink_search_slot(work);
        break;
    case 34:
        wtthink_search_near(work);
        break;
    }
    if (work->alert >= 2) {
        wtthink_plan_notice(work);
    }
    s = work->senses;
    if (s & 2) {
        wtthink_plan_seen(work);
    } else if (s & 1) {
        wtthink_plan_noise(work);
    } else if (s & 0x10) {
        wtthink_plan_prints(work);
    } else if (s & 4) {
        wtthink_plan_hit(work);
    }
}

// Mode 0: on its route; command.c's alert ends it.
void wtthink_mode_route(watcher_work *work)
{
    switch (work->plan) {
    case 6:
        wtthink_route_back(work);
        break;
    case 0:
        wtthink_route(work);
        break;
    case 1:
        work->ctrl.attribute |= 0x1000;
        wtthink_noise(work);
        break;
    case 2:
        work->ctrl.attribute |= 0x1000;
        wtthink_seen(work);
        break;
    case 3:
        work->ctrl.attribute |= 0x1000;
        wtthink_none(work);
        break;
    case 4:
        work->ctrl.attribute |= 0x1000;
        wtthink_hit(work);
        break;
    case 5:
        work->ctrl.attribute |= 0x1000;
        wtthink_prints(work);
        break;
    case 7:
        work->ctrl.attribute |= 0x1000;
        wtthink_notice(work);
        break;
    }
    if (command.phase) {
        if (work->plan == 7) {
            work->mode = 1;
        } else {
            wtthink_plan_target(work);
        }
    }
}

// Mode 1: alerted; searching once command.c's alert is over.
void wtthink_mode_alert(watcher_work *work)
{
    switch (work->plan) {
    case 8:
        wtthink_to_slot(work);
        break;
    case 9:
        wtthink_attack(work);
        break;
    case 10:
        wtthink_to_post(work);
        break;
    case 7:
        wtthink_notice(work);
        break;
    }
    if (command.phase != 1) {
        wtthink_plan_search(work);
    }
}

// Mode 2: searching; alerted again with command.c's alert, back to the route (plan 6) once it is over.
void wtthink_mode_search(watcher_work *work)
{
    switch (work->plan) {
    case 11:
        wtthink_search_go(work);
        break;
    case 12:
        wtthink_search_slot_go(work);
        break;
    case 13:
        wtthink_search(work);
        break;
    case 5:
        wtthink_prints(work);
        break;
    case 1:
        wtthink_noise(work);
        break;
    case 2:
        wtthink_seen(work);
        break;
    case 4:
        wtthink_hit(work);
        break;
    case 7:
        wtthink_notice(work);
        break;
    }
    if (command.phase == 1) {
        wtthink_plan_target(work);
    }
    if (command.phase == 0) {
        work->mode = 0;
        if (work->plan != 7 && work->plan != 4 &&
            (work->plan != 2 || (work->plan_step != 12 && work->plan_step != 13))) {
            if (work->plan == 5) {
                asiato_clear();
            }
            work->plan = 6;
            work->plan_step = 3;
            work->step_time = 0;
        }
    }
}

// Each frame from wtact.c: the mode's plan, which sets goal_dir and the orders.
void wtthink_run(watcher_work *work)
{
    work->goal_dir = -1;
    work->ctrl.attribute = 13;
    work->orders = 0;
    switch (work->mode) {
    case 0:
        work->act.no_walls = 1;
        wtthink_mode_route(work);
        break;
    case 1:
        work->act.no_walls = 1;
        wtthink_mode_alert(work);
        break;
    case 2:
        work->act.no_walls = 1;
        wtthink_mode_search(work);
        break;
    }
}

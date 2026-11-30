// A walk to a point through a collision file's zones (0x800626B8-0x800629F0): the player's script walks and
// stage code's walkers keep a walk_route and turn their control along it each frame.

#include "sdk.h"
#include "control.h"
#include "util.h"
#include "hzd.h"
#include "walk.h"

extern SVECTOR zero_vector;
extern int gamed_player_zone;
extern SVECTOR gamed_player_pos;

void walk_init(walk_route *route, hzd_handler *hzd, SVECTOR *pos)
{
    route->zone = zone_locate(hzd, pos, -1);
    route->to_zone = -1;
    route->planned = -1;
    route->next = route->zone;
    route->next_pos = zero_vector;
    route->to = zero_vector;
}

void walk_set_to(walk_route *route, hzd_handler *hzd, SVECTOR *pos)
{
    route->to_zone = zone_locate(hzd, pos, -1);
    route->to = *pos;
    route->planned = -1;
}

void walk_to_player(walk_route *route)
{
    route->to_zone = gamed_player_zone;
    route->to = gamed_player_pos;
}

// In x and z.
int walk_distance(walk_route *route, SVECTOR *pos)
{
    SVECTOR v;
    SVECTOR d;

    v = *pos;
    v.vy = route->to.vy;
    vec_sub(&route->to, &v, &d);
    return vec_length(&d);
}

int walk_near(walk_route *route, SVECTOR *pos, int dist)
{
    return walk_distance(route, pos) < dist;
}

// Turns the control towards the next zone on the way (worked out again when the point moved to another zone or
// the walker left the way), or straight to the point once its zone is the walker's or next to it (then -1).
int walk_step(walk_route *route, control *ctrl)
{
    hzd_handler *hzd;
    hzd_zone *z;
    SVECTOR *pos;
    SVECTOR d;
    int zone, planned, to, next, r;

    hzd = ctrl->map->hzd;
    zone = route->zone;
    planned = route->planned;
    to = route->to_zone;
    pos = &ctrl->pos;
    r = zone_relation(hzd, zone, route->next);
    if (to != planned || r <= 0) {
        route->planned = to;
        if (zone_relation(hzd, zone, to) < 2) {
            route->next_pos = route->to;
            route->next = to;
            vec_sub(&route->to, &ctrl->pos, &d);
            ctrl->turn.vy = vec_dir(&d);
            return -1;
        }
        next = zone_step(hzd, zone, to, &ctrl->pos);
        z = &hzd->hzm->zones[next];
        route->next_pos.vx = z->x;
        route->next_pos.vy = z->y;
        route->next_pos.vz = z->z;
        next &= 0xFF;
        route->next = next | (next << 8);
    }
    vec_sub(&route->next_pos, pos, &d);
    ctrl->turn.vy = vec_dir(&d);
    return 0;
}

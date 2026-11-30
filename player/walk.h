// walk.c: a walk to a point through a collision file's zones. The zones are zone addresses (zone_locate).
#ifndef WALK_H
#define WALK_H

#include "sdk.h"
#include "control.h"
#include "hzd.h"

typedef struct {
    int zone;                           // where the walker is, kept by its owner
    int to_zone;                        // the point's
    int planned;                        // to_zone when the way was last worked out; -1 to work it out again
    int next;                           // the zone address the walker heads for
    SVECTOR next_pos;                   // its centre, or the point itself once the point is near
    SVECTOR to;                         // the point
} walk_route;

void walk_init(walk_route *route, hzd_handler *hzd, SVECTOR *pos);
void walk_set_to(walk_route *route, hzd_handler *hzd, SVECTOR *pos);
void walk_to_player(walk_route *route);
int walk_distance(walk_route *route, SVECTOR *pos);
int walk_near(walk_route *route, SVECTOR *pos, int dist);
int walk_step(walk_route *route, control *ctrl);

#endif

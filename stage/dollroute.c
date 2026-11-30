// The doll's route (doll.c's figure): walking from point to point of its route, each point's action, wait and way
// to face, its voices and procs; and the looking about of its other mode.
#include "sdk.h"
#include "actor.h"
#include "message.h"
#include "control.h"
#include "hzd.h"
#include "gcl.h"
#include "strctrl.h"
#include "jimctrl.h"
#include "util.h"
#include "doll.h"

extern SVECTOR zero_vector;
// In each stage's data:
extern char dollroute_voice_text[];     // " %d = %d \n"
extern char dollroute_voice_point[];    // " doll voice[%d]\n"
extern char dollroute_proc_point[];     // " doll proc[%d]\n"
extern int dollroute_orders[32];        // point action n's orders: 1 to 13 bit n - 1; 15 walks onto the point, 29
                                        // switches the walk

// The goal set back to its route's first point.
void dollroute_back(doll_work *work)
{
    work->goal_zone = work->home_zone;
    work->goal_pos = work->home_pos;
    work->goal_map = work->home_map;
}

// On to the route's next point; a point of action 31 ends it.
void dollroute_next(doll_work *work)
{
    int i;
    int n;

    i = work->point + 1;
    if (i >= work->n_points) {
        i = 0;
    }
    work->point = i;
    work->goal_pos = work->points[i];
    work->goal_zone = zone_locate(work->ctrl.map->hzd, &work->goal_pos, -1);
    n = work->goal_pos.pad;
    work->goal_map = work->home_map;
    if ((n & 0x1F) == 31) {
        GV_DestroyActor(&work->head);
    }
}

// 1 within r of the goal in x and z; else 0, with the way to it set.
int dollroute_reached(doll_work *work, int r)
{
    SVECTOR d;
    int dx;
    int dz;

    dx = work->goal_pos.vx - work->ctrl.pos.vx;
    d.vx = dx;
    dz = work->goal_pos.vz - work->ctrl.pos.vz;
    d.vz = dz;
    if (-r < dx && dx < r && -r < dz && dz < r) {
        return 1;
    }
    work->dir = vec_dir(&d);
    work->count++;
    return 0;
}

// 1 when this frame's step would pass the goal (put on it); else 0, walking towards it, or only turning while it
// faces more than 64 away.
int dollroute_step(doll_work *work)
{
    SVECTOR d;
    SVECTOR pos;
    SVECTOR to;
    SVECTOR next;
    control *ctrl;
    int dir;
    int dist;
    int dx;
    int dz;
    int r;

    ctrl = &work->ctrl;
    pos = work->ctrl.pos;
    pos.vy = 0;
    to = work->goal_pos;
    to.vy = 0;
    dx = to.vx - pos.vx;
    d.vx = dx;
    dz = to.vz - pos.vz;
    d.vz = dz;
    dir = vec_dir(&d);
    r = 250;
    if (-r < dx && dx < r && -r < dz && dz < r) {
        dist = vec_distance(&pos, &to);
        vec_add(&pos, &work->ctrl.step, &next);
        if (dist < vec_distance(&next, &pos)) {
            work->ctrl.pos = work->goal_pos;
            work->ctrl.step = zero_vector;
            return 1;
        }
    }
    if (angle_dist(dir, ctrl->rot.vy) >= 65) {
        ctrl->turn.vy = dir;
    } else {
        work->dir = dir;
    }
    work->count++;
    return 0;
}

int dollroute_hook(doll_work *work)
{
    return 0;
}

// Point action 16 to 25: the next voice ('s', read as eight) streamed, or the stream started.
void dollroute_voice(doll_work *work, int n)
{
    n -= 16;
    printf(dollroute_voice_text, n, work->voices[n]);
    if (strctrl_status() == -1) {
        VoxStream(work->voices[++work->voice], 0);
    } else {
        strctrl_start();
    }
}

// Point action 30: the 'a' option's proc n, if any.
void dollroute_proc(doll_work *work, int n)
{
    if (work->procs[n] >= 0) {
        GCL_ExecProc(work->procs[n], 0);
    }
}

// 1 if a message brought the code waited for.
int dollroute_message(doll_work *work)
{
    message *msg;
    int n;

    n = (signed char)(work->ctrl.n_messages = message_receive(work->ctrl.name, &work->ctrl.messages));
    msg = work->ctrl.messages;
    for (; n > 0; n--, msg++) {
        if (msg->data[0] == work->wait_code) {
            return 1;
        }
    }
    return 0;
}

// The point reached: its wait, its voice or proc (then on to the next point), or its orders and the way to face;
// 1 if it has orders.
int dollroute_point(doll_work *work)
{
    int pad;
    int n;
    int d;
    int code;

    for (;;) {
        pad = work->goal_pos.pad;
        work->wait = work->times[(pad & 0xE0) >> 5];
        n = pad & 0x1F;
        d = (pad & 0x300) >> 8;
        code = (pad & 0xFC00) >> 10;
        if (work->wait == 32001) {
            work->wait_code = code;
        } else if (work->wait == 32000) {
            work->wait_code = code;
            work->fE44 = 0;
            work->fE40 = 0;
        }
        if ((unsigned int)(n - 16) < 10) {
            printf(dollroute_voice_point, n);
            dollroute_voice(work, n);
        } else if (n == 30) {
            printf(dollroute_proc_point, code);
            dollroute_proc(work, code);
        } else {
            break;
        }
        work->wait = 0;
        work->dir = work->ctrl.rot.vy;
        dollroute_next(work);
        if (!dollroute_reached(work, 350)) {
            return 0;
        }
    }
    work->point_orders = dollroute_orders[n];
    if (work->point_orders == 29) {
        if (work->alt_walk_on == 0) {
            work->alt_walk_on = 1;
        } else {
            work->alt_walk_on = 0;
        }
        work->wait = 0;
        dollroute_next(work);
        return 0;
    }
    if (work->point_orders == 0 && work->wait == 31000) {
        work->wait = 0;
        work->dir = work->ctrl.rot.vy;
        dollroute_next(work);
        return 0;
    }
    if (work->point_orders == 15) {
        work->wait = 0;
        work->dir = work->ctrl.rot.vy;
        return 0;
    }
    work->dir = work->dirs[d];
    return 1;
}

// The point's wait: 32001 a message with its code, 31000 its action's end, 32000 the voice's end (or its text's
// count), else frames; 1 when over, else 0 and its orders kept.
int dollroute_wait(doll_work *work)
{
    int t;

    t = work->wait;
    if (t == 32001) {
        if (dollroute_message(work)) {
            work->wait_code = 0;
            work->wait = 0;
            return 1;
        }
        work->orders |= work->point_orders;
        return 0;
    }
    if (t == 31000) {
        if (work->action_done) {
            work->wait = 0;
            return 1;
        }
        work->orders |= work->point_orders;
        return 0;
    }
    if (t == 32000) {
        if (work->wait_code == 0 ? strctrl_status() == -1
                                 : work->text_counts[work->wait_code - 1] <= jimctrl_text_count() ||
                                       strctrl_status() == -1) {
            work->wait = 0;
            return 1;
        }
        work->orders |= work->point_orders;
        return 0;
    }
    if (t > 0) {
        work->orders |= work->point_orders;
        work->wait--;
        return 0;
    }
    return 1;
}

// Phase 0: what is left of the wait counted down with its orders kept; 1 once within 350 of the goal.
int dollroute_count(doll_work *work)
{
    if (work->wait > 0) {
        work->orders |= work->point_orders;
        work->wait--;
    }
    return dollroute_reached(work, 350) != 0;
}

// Phase 1: 1 once on the goal.
int dollroute_go(doll_work *work)
{
    if (dollroute_step(work)) {
        return 1;
    }
    work->count++;
    return 0;
}

void dollroute_tick(doll_work *work)
{
    work->count++;
}

// Phase 4: 16 frames facing the player (order bit 0), with bit 1 at frames 0, 3 and 6; then phase 3.
void dollroute_look(doll_work *work)
{
    int c;

    c = work->count;
    if (c >= 16) {
        work->phase = 3;
        work->count = 0;
        return;
    }
    if (c == 0 || c == 3 || c == 6) {
        work->orders |= 2;
    }
    work->orders |= 1;
    work->dir = work->player_dir;
    work->count++;
}

// Mode 0: along its route, by phase.
void dollroute_walk(doll_work *work)
{
    switch (work->phase) {
    case 0:
        if (!dollroute_count(work)) {
            return;
        }
        if (dollroute_hook(work)) {
            dollroute_back(work);
            work->point = work->n_points - 1;
            return;
        }
        if (dollroute_point(work)) {
            work->orders |= work->point_orders;
            if (work->dir >= 0) {
                work->ctrl.turn.vy = work->dir;
            }
            work->phase = 2;
        } else if (work->point_orders == 15) {
            work->phase = 1;
        }
        work->count = 0;
        break;
    case 1:
        if (!dollroute_go(work)) {
            return;
        }
        dollroute_next(work);
        if (!dollroute_reached(work, 350)) {
            work->phase = 0;
        } else if (dollroute_point(work)) {
            work->orders |= work->point_orders;
            if (work->dir >= 0) {
                work->ctrl.turn.vy = work->dir;
            }
            work->phase = 2;
        } else if (work->point_orders != 15) {
            work->phase = 0;
        }
        work->count = 0;
        break;
    case 2:
        if (!dollroute_wait(work)) {
            return;
        }
        dollroute_next(work);
        if (!dollroute_reached(work, 350)) {
            work->phase = 0;
        } else if (dollroute_point(work)) {
            work->orders |= work->point_orders;
            if (work->dir >= 0) {
                work->ctrl.turn.vy = work->dir;
                work->dir = -1;
            }
        } else if (work->point_orders == 15) {
            work->phase = 1;
        } else {
            work->phase = 0;
        }
        work->count = 0;
        break;
    }
}

// Mode 1, by phase.
void dollroute_other(doll_work *work)
{
    switch (work->phase) {
    case 3:
        dollroute_tick(work);
        break;
    case 4:
        dollroute_look(work);
        break;
    }
}

void dollroute_mode(doll_work *work)
{
    switch (work->mode) {
    case 0:
        dollroute_walk(work);
        break;
    case 1:
        dollroute_other(work);
        break;
    }
}

// Each frame: its orders and the way to walk worked out again; the next voice streamed once one ends ('b').
void dollroute_think(doll_work *work)
{
    work->dir = -1;
    work->orders = 0;
    if (work->route_off == 0) {
        dollroute_mode(work);
    }
    work->frames++;
    if (work->voice_chain && strctrl_status() == -1 && work->voices[work->voice + 1]) {
        VoxStream(work->voices[++work->voice], 0x40000000);
    }
}

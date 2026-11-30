// A moving object (d01a, s01a): "rift" or "m13_crane" by 'n', on a route of the 'r' option's points with the 'x'
// option's action at each (a shake, facing the next point, waits of 12, 32 or 120 frames); it falls to the floor.
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "control.h"
#include "object.h"
#include "target.h"
#include "light.h"
#include "gcl.h"
#include "util.h"
#include "error.h"

// A point of the 'r' option.
typedef struct {
    short x;
    short z;
} object_point;

// 656 bytes.
typedef struct {
    actor head;
    control ctrl;
    gm_object_full body;
    target *target;                     // class 24, larger for kind 1
    MATRIX light[2];
    char unknown_1C4[0x1E4 - 0x1C4];
    int n_points;
    object_point points[16];
    short actions[16];                  // the 'x' option's, one for each point
    char unknown_248[0x254 - 0x248];
    int f254;                           // 0 or 1: it moves
    int mode;                           // 0 going to the point, 1 its action
    int action;
    int timer;
    int dir;                            // its turn
    int speed;
    int at;                             // the point it goes to
    int f270;                           // -1 at first
    object_point goal;                  // the point, or 500 short of it (action 1), 1250 past it (action 2)
    char unknown_278[0x27C - 0x278];
    short f27C;
    short f27E;
    char unknown_280[0x284 - 0x280];
    short goal_dir;                     // the step's direction this frame, -1 none
    char unknown_286[0x28C - 0x286];
    int kind;                           // the 'n' option: 0 'A' (or none), 2 'K', 1 any other
} object_work;

extern int command_fE2C;
extern SVECTOR zero_vector;
extern SVECTOR object_size_wide;        // kind 1's
extern SVECTOR object_size;
extern char object_file[];              // "object.c"
extern char object_err_root[];          // "OBJECT:no ROOT\n"
extern char object_err_action[];        // "OBJECT:no ACTION\n"
extern char object_err_actions[];       // "node action set err!!\n"
extern char object_rot_text[];          // "rot.vx=%d, rot.vy=%d, rot.vz=%d \n"
extern unsigned char object_lift_model[]; // "rift"
extern unsigned char object_crane_model[]; // "m13_crane"

// The direction to the goal, or -1 within near of it on x and z.
int object_dir_to(object_work *work, int near)
{
    SVECTOR v;
    int dx;
    int dz;

    dx = work->goal.x - work->ctrl.pos.vx;
    dz = work->goal.z - work->ctrl.pos.vz;
    if (-near < dx && dx < near && -near < dz && dz < near) {
        return -1;
    }
    v.vx = dx;
    v.vz = dz;
    return vec_dir(&v);
}

int object_parse_points(unsigned char *p, object_point *out)
{
    int n;

    n = 0;
    while ((p = parse_next())) {
        out->x = parse_int(p);
        out->z = parse_int(parse_next());
        out++;
        n++;
    }
    return n;
}

int object_parse_shorts(unsigned char *p, short *out)
{
    int n;

    n = 0;
    while ((p = parse_next())) {
        *out++ = parse_int(p);
        n++;
    }
    return n;
}

// The turn and step from dir, goal_dir and speed; falling 16 a frame until it stands.
void object_set_step(object_work *work)
{
    SVECTOR v;

    if (work->dir >= 0) {
        work->ctrl.turn.vy = work->dir;
    }
    if (work->goal_dir >= 0) {
        vec_from_dir(work->goal_dir, work->speed, &v);
        work->ctrl.step.vx = v.vx;
        work->ctrl.step.vz = v.vz;
    } else {
        work->ctrl.step.vx = 0;
        work->ctrl.step.vz = 0;
    }
    work->ctrl.height = 20;
    work->ctrl.step.vy -= 16;
    if (work->ctrl.step.vy < 0 && work->ctrl.level_hit) {
        work->ctrl.step.vy = 0;
    }
}

// The next point as the goal: for action 1, 500 short of it; for action 2, 1250 past it.
void object_next_point(object_work *work)
{
    SVECTOR v;
    int i;

    i = work->at + 1;
    if (i >= work->n_points) {
        i = 0;
    }
    work->at = i;
    work->goal = work->points[i];
    if (work->actions[i] == 1) {
        v.vx = work->ctrl.pos.vx - work->goal.x;
        v.vy = 0;
        v.vz = work->ctrl.pos.vz - work->goal.z;
        vec_from_dir(vec_dir(&v), 500, &v);
    } else if (work->actions[i] == 2) {
        v.vx = work->goal.x - work->ctrl.pos.vx;
        v.vy = 0;
        v.vz = work->goal.z - work->ctrl.pos.vz;
        vec_from_dir(vec_dir(&v), 1250, &v);
    } else {
        return;
    }
    work->goal.x += v.vx;
    work->goal.z += v.vz;
}

// Towards the goal at 32 (the next point first, at the start); 1 once within 32 of it.
int object_go(object_work *work)
{
    int dir;

    if (work->timer == 0) {
        object_next_point(work);
    }
    dir = object_dir_to(work, 32);
    if (dir < 0) {
        return 1;
    }
    work->goal_dir = dir;
    work->speed = 32;
    work->timer++;
    return 0;
}

// Four frames of shaking (a step back and forth by turns), then still; 1 at frame 32.
int object_shake(object_work *work)
{
    int dir;

    dir = -1;
    work->speed = 0;
    if (work->timer < 4) {
        if (work->timer & 1) {
            dir = work->dir;
        } else {
            dir = work->dir + 2048;
            if (dir > 4096) {
                dir = work->dir - 2048;
            }
        }
        work->speed = 32;
    } else if (work->timer >= 32) {
        return 1;
    }
    work->goal_dir = dir;
    work->timer++;
    return 0;
}

// Turning 16 a frame towards the next point; 1 once within 16.
int object_face_next(object_work *work)
{
    SVECTOR v;
    int i;
    int dir;

    i = work->at + 1;
    work->goal_dir = -1;
    work->speed = 0;
    if (i >= work->n_points) {
        i = 0;
    }
    v.vx = work->points[i].x - work->ctrl.pos.vx;
    v.vy = 0;
    v.vz = work->points[i].z - work->ctrl.pos.vz;
    dir = vec_dir(&v);
    if (angle_dist(work->dir, dir) < 16) {
        return 1;
    }
    if (angle_diff_signed(work->dir, dir) > 0) {
        work->goal_dir = work->dir + 16;
        if (work->goal_dir >= 4096) {
            work->goal_dir -= 4096;
        }
    } else {
        work->goal_dir = work->dir - 16;
        if (work->goal_dir < 0) {
            work->goal_dir += 4096;
        }
    }
    work->speed = 32;
    work->dir = work->goal_dir;
    work->timer++;
    return 0;
}

int object_wait(object_work *work)
{
    return --work->timer <= 0;
}

int object_walk(object_work *work)
{
    if (work->action < 6) {
        if (work->action >= 0 && object_go(work)) {
            return 1;
        }
    }
    work->timer++;
    return 0;
}

// The point's action: 0 a shake, then a 120-frame wait; 1 facing the next point; 2 a shake, then 1; 3 to 5 a
// wait.
int object_do_action(object_work *work)
{
    switch (work->action) {
    case 0:
        if (object_shake(work)) {
            work->action = 5;
        }
        break;
    case 1:
        if (object_face_next(work)) {
            return 1;
        }
        break;
    case 2:
        if (object_shake(work)) {
            work->action = 1;
            work->timer = 0;
        }
        break;
    case 3:
        work->action = 6;
        work->timer = 12;
        break;
    case 4:
        work->action = 6;
        work->timer = 32;
        break;
    case 5:
        work->action = 6;
        work->timer = 120;
        break;
    case 6:
        if (object_wait(work)) {
            return 1;
        }
        break;
    }
    return 0;
}

void object_move(object_work *work)
{
    switch (work->mode) {
    case 0:
        if (object_walk(work)) {
            work->mode = 1;
            work->action = work->actions[work->at];
            work->timer = 0;
        }
        break;
    case 1:
        if (object_do_action(work)) {
            work->mode = 0;
            work->action = work->actions[work->at];
            work->timer = 0;
        }
        break;
    }
}

void object_think(object_work *work)
{
    work->goal_dir = -1;
    work->f27C = 0;
    work->f27E = 0;
    switch (work->f254) {
    case 0:
        object_move(work);
        break;
    case 1:
        object_move(work);
        break;
    }
}

// Kind 1 is held at 10000 high while command_fE2C has bit 0.
void object_actor_act(object_work *work)
{
    target *t;

    object_think(work);
    object_set_step(work);
    if (work->kind == 1 && (command_fE2C & 1)) {
        work->ctrl.pos.vy = 10000;
        work->ctrl.step.vy = 0;
    }
    GM_ActControl(&work->ctrl);
    object_act(&work->body.head);
    DG_GetLightMatrix2(&work->ctrl.pos, work->light);
    t = work->target;
    if (t->damaged & 8) {
        t->damaged &= ~8;
    }
    GM_MoveTarget(t, &work->ctrl.pos);
}

void object_set_target(object_work *work)
{
    target *t;

    t = target_alloc();
    work->target = t;
    if (!t) {
        assertion_failed(object_file, 484);
    }
    if (work->kind == 1) {
        target_set(t, 24, 0, &object_size_wide);
    } else {
        target_set(t, 24, 0, &object_size);
    }
    t->hit_flags = 1;
}

// The route: 'r' (points) and 'x' (an action for each; either missing stops the game), from the first point.
int object_init_route(object_work *work, int name, int map)
{
    unsigned char *p;

    object_set_target(work);
    p = GCL_GetOption('r');
    if (!p) {
        printf(object_err_root);
        *(int *)1 = 0;
    }
    work->n_points = object_parse_points(p, work->points);
    work->ctrl.pos.vy = 4000;
    work->ctrl.pos.vx = work->points[0].x;
    work->ctrl.pos.vz = work->points[0].z;
    p = GCL_GetOption('x');
    if (!p) {
        printf(object_err_action);
        *(int *)1 = 0;
    }
    if (work->n_points != object_parse_shorts(p, work->actions)) {
        printf(object_err_actions);
    }
    work->f254 = 0;
    work->mode = 0;
    work->timer = 0;
    work->speed = 0;
    work->at = 0;
    work->f270 = -1;
    work->dir = work->ctrl.rot.vy;
    work->action = work->actions[0];
    return 0;
}

// The control ('p', 'd'), the model by 'n' ('A' or none "rift", 'K' "m13_crane", else "rift").
int object_init_body(object_work *work, int map)
{
    control *ctrl;
    gm_object_full *body;
    unsigned char *p;
    unsigned char kind;

    ctrl = &work->ctrl;
    if (InitControl(ctrl, 0, map) < 0) {
        return -1;
    }
    GM_ConfigControlString(ctrl, GCL_GetOption('p'), GCL_GetOption('d'));
    GM_ConfigControlHazard(ctrl, -1, -1, -1);
    work->ctrl.step = zero_vector;
    fprintf(0, object_rot_text, work->ctrl.rot.vx, work->ctrl.rot.vy, work->ctrl.rot.vz);
    kind = 'A';
    p = GCL_GetOption('n');
    body = &work->body;
    if (p) {
        kind = parse_int(p);
    }
    if (kind == 'A') {
        p = object_lift_model;
        work->kind = 0;
    } else if (kind == 'K') {
        p = object_crane_model;
        work->kind = 2;
    } else {
        p = object_lift_model;
        work->kind = 1;
    }
    GM_InitObject(body, name_code(p), 813, 0);
    GM_ConfigObjectJoint(&body->head);
    GM_ConfigObjectLight(&body->head, work->light);
    GM_ConfigObjectStep(&body->head, &work->ctrl.step);
    return 0;
}

void object_actor_die(object_work *work)
{
    control_free(&work->ctrl);
    GM_FreeObject(&work->body.head);
    GM_FreeTarget(work->target);
}

void *object_actor_new(int name, int map)
{
    object_work *work;

    work = actor_new(4, sizeof(object_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)object_actor_act, (actor_routine)object_actor_die,
                           object_file);
        if (object_init_body(work, map) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        object_init_route(work, name, map);
    }
    return work;
}

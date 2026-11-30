// A guard from the script: the body "ippanhei" with the "enemy" motions and a FAMAS, its targets, shadow, glow and
// route; its behaviour is in the guards' other files, its slot in command.c's list.
#include "sdk.h"
#include "actor.h"
#include "mem.h"
#include "cache.h"
#include "message.h"
#include "dg.h"
#include "opack.h"
#include "control.h"
#include "object.h"
#include "motion.h"
#include "target.h"
#include "homing.h"
#include "hzd.h"
#include "light.h"
#include "shadow.h"
#include "gcl.h"
#include "watcher.h"
#include "wtact.h"

extern int GM_GameStatus;
extern int GM_CurrentMap;
extern int map_shown;
extern short D_800B9F7A;
// In each stage's data:
extern unsigned short watcher_times[8];     // 450, 15, 30, 60, 90, 0, 32001, 30000
extern SVECTOR watcher_body_size;           // 300, 1000, 300
extern SVECTOR watcher_body_push;
extern SVECTOR watcher_f904_size;           // 800, 500, 800
extern SVECTOR watcher_f904_push;           // 100, 0, 0
extern SVECTOR watcher_f94C_size;           // 300, 800, 300
extern SVECTOR watcher_f94C_push;
extern SVECTOR watcher_no_point;            // 30000, 30000, 30000
extern int watcher_slot_ranges[8];          // command_rank_ranges' values; this file has its own copy
extern char watcher_err_times[];            // "Err Err Err  Set time Over\n"
extern char watcher_err_dirs[];             // "Err Err Err  Set Dir Over\n"
extern char watcher_err_work[];             // "Err not enough work !!\n"
extern char watcher_err_points[];           // "watchar.c : action point Err\n"
extern char watcher_file[];                 // "watcher.c"

int target_hit_class80(target *self);
int GM_ConfigMotionControl(gm_object *obj, motion_ctrl *m, int name, motion_joint *a_joints, motion_joint *b_joints,
                           control *ctrl, SVECTOR *rots);
int GM_ConfigMotionAdjust(gm_object *obj, SVECTOR *adjust);
void *glight_new(MATRIX *follow, int **on);
// Messages 0x430F (a zone from data[2..4], and next_route), 0xF1BD (out of play), 0x1DC4 (back), 0xEF15 and 0x566D
// (drops_on off and on); words not found. Returns 1 at a 0x430F, the rest of the messages left.
int watcher_messages(watcher_work *work)
{
    message *msg;
    control *ctrl;
    SVECTOR v;
    int n;

    ctrl = &work->ctrl;
    n = (signed char)(work->ctrl.n_messages = message_receive(work->ctrl.name, &work->ctrl.messages));
    msg = work->ctrl.messages;
    for (; n > 0; n--, msg++) {
        switch (msg->data[0]) {
        case 0x430F:
            work->next_route = msg->data[1];
            v.vx = msg->data[2];
            v.vy = msg->data[3];
            v.vz = msg->data[4];
            if (v.vy < 30000) {
                work->zone = zone_locate(work->ctrl.map->hzd, &v, -1);
            } else {
                work->zone = 255;
            }
            return 1;
        case 0xF1BD:
            work->homing->flag = 0;
            work->alert = 0;
            GM_ConfigControlAttribute(&work->ctrl, 0);
            work->shown = 0;
            work->body_target->class = 1;
            work->out = 1;
            work->doing = 0x10000000;
            break;
        case 0x1DC4:
            if (command.guards[work->slot].state == 2) {
                work->shown = 1;
            }
            GM_ConfigControlAttribute(ctrl, 13);
            work->out = 0;
            work->doing = 0;
            break;
        case 0xEF15:
            work->drops_on = 0;
            break;
        case 0x566D:
            work->drops_on = 1;
            break;
        }
    }
    return 0;
}

// Out of play as by message 0xF1BD, once GM_GameStatus has 0x200.
void watcher_check_out(watcher_work *work)
{
    if ((GM_GameStatus & 0x200) && !work->out) {
        work->homing->flag = 0;
        work->alert = 0;
        GM_ConfigControlAttribute(&work->ctrl, 0);
        work->shown = 0;
        work->body_target->class = 1;
        work->out = 1;
        work->doing = 0x10000000;
    }
}

void watcher_listen(watcher_work *work)
{
    watcher_messages(work);
    watcher_check_out(work);
}

// The object's model, its 16 parts and their polygons, from another loaded model file.
void watcher_set_model(dg_obj *objs, dg_kmd *kmd)
{
    dg_part *part;
    int i;

    opack_free_obj(objs, 0);
    opack_free_obj(objs, 1);
    objs->model = (dg_model *)kmd;
    part = objs->parts;
    for (i = 0; i < 16; i++) {
        part->model = &kmd->parts[i];
        part->polys = kmd->parts[i].n_polys;
        part++;
    }
}

void watcher_show(watcher_work *work)
{
    if (work->shown) {
        if (work->y == 1) {
            if ((GM_GameStatus & 0x50) || D_800B9F7A) {
                if (work->model_own_on != 1) {
                    work->model_own_on = 1;
                    watcher_set_model(work->body.head.objs, work->model_own);
                }
            } else if (work->model_own_on) {
                work->model_own_on = 0;
                watcher_set_model(work->body.head.objs, work->model_y);
            }
        }
        work->body.head.objs->flags &= ~0x80;
        work->weapon.head.objs->flags &= ~0x80;
        *work->shadow_visible = 1;
        if (work->ctrl.map->bits & map_shown) {
            *work->glight_on = 1;
        } else {
            *work->glight_on = 0;
        }
    } else {
        work->body.head.objs->flags |= 0x80;
        work->weapon.head.objs->flags |= 0x80;
        *work->shadow_visible = 0;
        *work->glight_on = 0;
    }
}

void watcher_act(watcher_work *work)
{
    VECTOR scale;
    control *ctrl;
    target *t;

    ctrl = &work->ctrl;
    if (GM_CheckMessage(work, work->ctrl.name, 0x3223)) {        // "kill"
        GV_DestroyActor(&work->head);
        return;
    }
    watcher_listen(work);
    if (!work->out) {
        wtact_take_push(work);
        GM_ActControl(ctrl);
        object_act(&work->body.head);
        object_act(&work->weapon.head);
        DG_GetLightMatrix2(&ctrl->pos, work->light);
        wtact_think(work);
        t = work->body_target;
        GM_MoveTarget(t, &ctrl->pos);
        GM_PushTarget(t);
        if ((t->class & 0x80) && ((t = &work->f94C)->class & 0x80)) {
            if (t->damaged & 0x80) {
                t->damaged &= ~0x80;
            }
            GM_MoveTarget(t, &ctrl->pos);
            target_hit_class80(t);
        }
    }
    watcher_show(work);
    scale.vx = scale.vz = work->scale;
    scale.vy = work->scale_y;
    ScaleMatrix(&work->body.head.objs->world, &scale);
}

void watcher_init_targets(watcher_work *work)
{
    target *t;
    target *t2;
    int life;
    int f;

    t = work->body_target;
    life = work->life;
    f = work->fB84;
    target_set(t, 159, 2, &watcher_body_size);
    target_set_weapon(t, 1, -1, life, f, &watcher_body_push);
    target_set_attack(t, -1, f, 0, 0);
    GM_SetC4Target(t, (int)&work->body.head.objs->parts[1].world);
    t2 = &work->f904;
    target_set(t2, 4, 1, &watcher_f904_size);
    target_set_weapon(t2, 7, 5, 0, 3, &watcher_f904_push);
    t2 = &work->f94C;
    target_set(t2, 128, 2, &watcher_f94C_size);
    target_set_weapon(t2, 7, 5, 0, 0, &watcher_f94C_push);
}

void watcher_init_state(watcher_work *work)
{
    mem_clear((char *)&work->act, sizeof(watcher_act_info));
    work->act.radius = 450;
    work->act.f00 = 0;
    work->act.no_walls = 1;
    work->state = 0;
    work->sub = 0;
    work->time = 0;
    work->sub_time = 0;
}

// 'p' and 'd' the place and turn; 'y' 1 the second model.
int watcher_init_body(watcher_work *work, int name, int map)
{
    SVECTOR parts;
    control *ctrl;
    gm_object *body;
    gm_object *weapon;
    unsigned char *p;
    int i;

    ctrl = &work->ctrl;
    if (InitControl(ctrl, name, map) < 0) {
        return -1;
    }
    GM_ConfigControlString(ctrl, GCL_GetOption('p'), GCL_GetOption('d'));
    GM_ConfigControlAttribute(ctrl, 13);
    GM_ConfigControlInterp(ctrl, 4);
    work->ctrl.wall_mask = 2;
    GM_ConfigControlTrapCheck(ctrl);
    work->ctrl.radius = -1;
    body = &work->body.head;
    GM_InitObject(&work->body, 0x96B6, 813, 0xA8A1);           // "ippanhei", "enemy"
    GM_ConfigObjectJoint(body);
    GM_ConfigMotionControl(body, &work->m, 0xA8A1, work->a_joints, work->b_joints, ctrl, work->rots);
    GM_ConfigObjectLight(body, work->light);
    weapon = &work->weapon.head;
    work->y = 0;
    if ((p = GCL_GetOption('y'))) {
        work->y = parse_int(p);
    }
    if (work->y == 1) {
        work->model_own = (dg_kmd *)work->body.head.objs->model;
        work->model_y = GV_GetCache(cache_id(0xD7E3, 'k'));
        work->model_own_on = 1;
    }
    work->homing = GM_SetHomingTarget(&work->body.head.objs->parts[6].world, ctrl);
    GM_InitObject((gm_object_full *)weapon, 0x4725, 109, 0);    // "famas"
    GM_ConfigObjectLight(weapon, work->light);
    GM_ConfigObjectRoot(weapon, body, 4);
    for (i = 7; i >= 0; i--) {
        work->tasks[i] = 0;
    }
    parts.vx = 0;
    parts.vy = 6;
    parts.vz = 12;
    parts.pad = 15;
    work->shadow = NewHumanShadow2(ctrl, body, parts, &work->shadow_visible);
    work->glight = glight_new(&body->objs->parts[4].world, &work->glight_on);
    wtact_queue_add(work, 0);
    watcher_init_state(work);
    return 0;
}

void watcher_free(watcher_work *work)
{
    GM_ResetHomingTarget(work->homing);
    control_free(&work->ctrl);
    GM_FreeObject(&work->body.head);
    GM_FreeObject(&work->weapon.head);
    GM_FreeTarget(work->body_target);
    actor_destroy_listed(work->glight);
    actor_destroy_listed(work->shadow);
}

void watcher_die(watcher_work *work)
{
    watcher_free(work);
}

// The 'r' route's points from the map's file.
int watcher_route_points(watcher_work *work)
{
    watcher_route *route;
    watcher_route_point *src;
    int i;

    route = (watcher_route *)work->ctrl.map->hzd->hzm->entries;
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
    return 0;
}

int watcher_parse_bytes(unsigned char *p, unsigned char *out)
{
    int n;

    n = 0;
    while ((p = parse_next())) {
        *out++ = parse_int(p);
        n++;
    }
    return n;
}

int watcher_parse_shorts(unsigned char *p, short *out)
{
    int n;

    n = 0;
    while ((p = parse_next())) {
        *out++ = parse_int(p);
        n++;
    }
    return n;
}

int watcher_parse_ints(unsigned char *p, int *out)
{
    int n;

    n = 0;
    while ((p = parse_next())) {
        *out++ = parse_int(p);
        n++;
    }
    return n;
}

// 't' four times after the first, 'i' four directions.
int watcher_init_times(watcher_work *work)
{
    unsigned char *p;
    int i;
    int d;

    for (i = 0; i < 8; i++) {
        work->times[i] = watcher_times[i];
    }
    if ((p = GCL_GetOption('t'))) {
        if (watcher_parse_ints(p, &work->times[1]) >= 5) {
            printf(watcher_err_times);
            return -1;
        }
    }
    for (i = 3, d = 3072; d >= 0; i--, d -= 1024) {
        work->dirs[i] = d;
    }
    if ((p = GCL_GetOption('i'))) {
        if (watcher_parse_shorts(p, work->dirs) >= 5) {
            printf(watcher_err_dirs);
            return -1;
        }
    }
    return 0;
}

int watcher_init_j(watcher_work *work)
{
    unsigned char *p;
    int n;

    work->n_j = 0;
    if ((p = GCL_GetOption('j'))) {
        n = watcher_parse_bytes(p, work->j);
        if (n >= 8) {
            printf(watcher_err_times);
            return -1;
        }
        work->n_j = n;
    }
    return 0;
}

// 'r' the route, 'l' the life (192), 'f' (10), 'b' (65), 'h', 'g' (255), 'e' a proc for the end, 'n' a zone's point,
// 'a' (65; 83 'S'), 's' added to the scale, 'c'.
void watcher_init(watcher_work *work, int name, int map)
{
    SVECTOR v;
    unsigned char *p;
    int i;

    watcher_init_body(work, name, map);
    work->slot = command_slot_new(work);
    if (work->slot < 0) {
        printf(watcher_err_work);
    }
    watcher_init_times(work);
    work->route = 0;
    if ((p = GCL_GetOption('r'))) {
        work->route = parse_int(p);
    }
    work->life = 192;
    if ((p = GCL_GetOption('l'))) {
        work->life = parse_int(p);
    }
    work->fB84 = 10;
    if ((p = GCL_GetOption('f'))) {
        work->fB84 = parse_int(p);
    }
    work->fB79 = 65;
    if ((p = GCL_GetOption('b'))) {
        work->fB79 = parse_int(p);
    }
    work->drop_kind = 0;
    work->drop_count = 0;
    if ((p = GCL_GetOption('h'))) {
        work->drop_kind = parse_int(p);
    }
    if (work->drop_kind == 3) {
        if ((p = parse_next())) {
            work->drop_count = parse_int(p);
        }
    }
    work->resets_left = 255;
    if ((p = GCL_GetOption('g'))) {
        work->resets_left = parse_int(p);
    }
    if (work->fB79 == 90) {
        work->resets_left = 0;
    }
    watcher_init_j(work);
    if (GCL_GetOption('e')) {
        work->proc = parse_int(parse_next());
    } else {
        work->proc = -1;
    }
    work->rank_range = watcher_slot_ranges[work->slot];
    work->rank = work->slot;
    work->zone = 255;
    if ((p = GCL_GetOption('n'))) {
        parse_vector(p, (short *)&v);
        if (v.vy < 30000) {
            work->zone = zone_locate(work->ctrl.map->hzd, &v, -1);
        } else {
            work->zone = 255;
        }
    }
    work->fB7A = 65;
    if ((p = GCL_GetOption('a'))) {
        work->fB7A = parse_int(p);
    }
    if (work->fB7A == 83) {
        wtact_queue_add(work, 1);
    }
    work->scale = 4096;
    if ((p = GCL_GetOption('s'))) {
        work->scale += parse_int(p);
    }
    work->drops_on = 1;
    work->scale_y = work->scale;
    if (watcher_route_points(work) < 0) {
        fprintf(1, watcher_err_points);
    }
    if ((work->body_target = target_alloc())) {
        watcher_init_targets(work);
    }
    work->mode = 0;
    work->plan = 0;
    work->plan_step = 0;
    work->search_step = 0;
    work->step_time = 0;
    work->look_time = 0;
    work->prints_followed = 0;
    work->mark_time = 0;
    work->mark = 0;
    work->fB64 = 0;
    work->mosaic = 0;
    work->point_at = 0;
    work->none_near = 0;
    work->doing = 0;
    work->goal_pos = work->points[0];
    work->goal_zone = zone_locate(work->ctrl.map->hzd, &work->goal_pos, -1);
    work->alert = 0;
    work->shown = 1;
    work->f9E6 = 0;
    work->view_dir = 0;
    work->view_width = 512;
    work->last_sight = 0;
    work->voice = 0;
    work->point_time = 0;
    work->goal_map = GM_CurrentMap;
    work->view_range = command_range;
    work->seen_at = watcher_no_point;
    work->grenade = 0;
    work->not_counted = 0;
    work->out = 0;
    work->fC2E = 1;
    work->ctrl.pos = work->points[0];
    work->next_route = work->route;
    work->fB7F = work->zone;
    for (i = 0; i < 5; i++) {
        work->fB9C[i] = 0;
    }
    work->senses_on = 7;
    work->senses_kept = 0;
    work->fB9C[4] = -1;
    if (GCL_GetOption('c')) {
        work->senses_on |= 0x10;
    }
    GM_ConfigControlRadarparam(&work->ctrl, 0, 512, command_range, 0);
    work->home_pos = work->points[0];
    work->home_map = GM_CurrentMap;
    work->way_goal = work->way_zone = work->home_zone = zone_locate(work->ctrl.map->hzd, &work->ctrl.pos, -1);
    work->way_pos = work->home_pos;
}

void *watcher_new(int name, int map)
{
    watcher_work *work;

    work = actor_new(4, sizeof(watcher_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)watcher_act, (actor_routine)watcher_die, watcher_file);
        watcher_init(work, name, map);
    }
    return work;
}

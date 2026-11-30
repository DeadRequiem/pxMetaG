// Meryl as a companion (s07c, s09a): the guards' body code (watcher.c's; an error text says "watchar.c") with
// "meryl" and her Desert Eagle, her life on a bar and her place in dog_point; her behaviour is mel72act.c's.
#include "sdk.h"
#include "actor.h"
#include "mem.h"
#include "message.h"
#include "dg.h"
#include "control.h"
#include "object.h"
#include "motion.h"
#include "target.h"
#include "homing.h"
#include "hzd.h"
#include "light.h"
#include "shadow.h"
#include "camera.h"
#include "approach.h"
#include "menuman.h"
#include "demoplay.h"
#include "gcl.h"
#include "util.h"
#include "watcher.h"
#include "meryl72.h"
#include "mel72act.h"
#include "doglink.h"

extern int GM_CurrentMap;
extern int GM_GameStatus;
extern int gamed_player_zone;
extern int map_shown;
extern SVECTOR gamed_player_pos;
extern SVECTOR zero_vector;
extern SVECTOR dog_point;               // (dog.c's name) her place, each frame
extern menu_bar meryl72_bar;            // "MERYL"
extern SVECTOR meryl72_body_size;       // {300, 1500, 300}
extern SVECTOR meryl72_body_push;
extern SVECTOR meryl72_f8F4_size;       // {100, 300, 100}
extern SVECTOR meryl72_f8F4_push;       // {100, 0, 0}
extern demo_camera meryl72_camera_saved;
extern unsigned char meryl72_route_change[];    // "ruto henkou" (route change), in EUC-JP
extern unsigned char meryl72_motion_07a[];      // "mel_07a"
extern unsigned char meryl72_motion_09a[];      // "mel_09a"
extern unsigned char meryl72_model[];           // "meryl"
extern unsigned char meryl72_weapon_model[];    // "desert"
extern char meryl72_type_text[];        // " type=0x%x\n"
extern char meryl72_rotate_text[];      // " rotate x=%d y=%d z=%d\n"
extern char meryl72_track_text[];       // " track=%d\n"
extern char meryl72_route_text[];       // "c_root= %d pat %d n_points = %d \n"
extern char meryl72_action_text[];      // "action= 0x%x \n"
extern char meryl72_err_sounds[];       // "Err Err Err Sound Buff Over !!\n"
extern char meryl72_zone_text[];        // " defence zone=%d "
extern char meryl72_err_routes[];       // "Err Err Err Change Root Num Over !!\n"
extern char meryl72_life_text[];        // "Meryl life = %d \n"
extern char meryl72_err_zones[];        // "Err Err Err Change Defend Num Over !!\n"
extern char meryl72_err_points[];       // "watchar.c : action point Err\n"
extern char meryl72_file[];             // "meryl72.c"

int GM_ConfigMotionControl(gm_object *obj, motion_ctrl *m, int name, motion_joint *a_joints, motion_joint *b_joints,
                           control *ctrl, SVECTOR *rots);
void camera_set_callback(int i, void (*func)(void));
void meryl72_camera_track(void);

// The player's zone, place and maps, kept while the player is inside one zone.
void meryl72_note_player(meryl72_work *work)
{
    int pz;
    int a;
    int b;

    pz = gamed_player_zone;
    a = pz & 0xFF;
    b = (pz >> 8) & 0xFF;
    if (a == b && a != 255) {
        work->player_zone = pz;
        work->player_pos = gamed_player_pos;
        work->player_map = map_shown;
    }
}

// Message "ruto henkou" (route change): the route and a zone's point from its data. Returns 1 at one.
int meryl72_messages(meryl72_work *work)
{
    message *msg;
    SVECTOR v;
    int n;

    n = (signed char)(work->ctrl.n_messages = message_receive(work->ctrl.name, &work->ctrl.messages));
    msg = work->ctrl.messages;
    for (; n > 0; n--, msg++) {
        if (msg->data[0] == name_code(meryl72_route_change)) {
            work->route = msg->data[1];
            v.vx = msg->data[2];
            v.vy = msg->data[3];
            v.vz = msg->data[4];
            if (v.vy < 30000) {
                work->zones[0] = zone_locate(work->ctrl.map->hzd, &v, -1);
            } else {
                work->zones[0] = 255;
            }
            return 1;
        }
    }
    return 0;
}

// Her life from her target, on the bar (the shown part falling 4 a frame); above half the player's most, 150
// frames after a hit, GM_GameStatus loses 0x8000.
void meryl72_life(meryl72_work *work)
{
    if (work->life != work->body_target->life) {
        work->life = work->body_target->life;
        work->hit_time = 150;
    }
    if (work->life < 0) {
        work->life = 0;
    }
    if (work->life < work->life_shown) {
        work->life_shown -= 4;
    }
    menu_bar_below(28, work->life_shown, work->life, var_link[12], &meryl72_bar);
    if (work->hit_time > 0) {
        work->hit_time--;
    } else if (var_link[12] / 2 < work->life) {
        GM_GameStatus &= ~0x8000;
    }
}

// Each frame unless message 0x3223 ("kill") ends her.
void meryl72_act(meryl72_work *work)
{
    control *ctrl;
    target *t;

    ctrl = &work->ctrl;
    if (GM_CheckMessage(work, work->ctrl.name, 0x3223)) {
        GV_DestroyActor(&work->head);
        return;
    }
    mel72act_take_push(work);
    GM_ActControl(ctrl);
    object_act(&work->body.head);
    object_act(&work->weapon.head);
    DG_GetLightMatrix2(&ctrl->pos, work->light);
    meryl72_note_player(work);
    meryl72_messages(work);
    mel72act_think(work);
    t = work->body_target;
    GM_MoveTarget(t, &ctrl->pos);
    GM_PushTarget(t);
    meryl72_life(work);
    work->frames++;
    dog_point = work->ctrl.pos;
}

void meryl72_init_targets(meryl72_work *work)
{
    target *t;
    target *t2;
    int life;
    int f;

    t = work->body_target;
    life = work->life;
    f = work->fB08;
    target_set(t, 158, 2, &meryl72_body_size);
    target_set_weapon(t, 1, -1, life, f, &meryl72_body_push);
    target_set_attack(t, -1, f, 0, 0);
    GM_SetC4Target(t, (int)&work->body.head.objs->parts[1].world);
    t2 = &work->f8F4;
    target_set(t2, 132, 1, &meryl72_f8F4_size);
    target_set_weapon(t2, 7, 5, 0, 0, &meryl72_f8F4_push);
}

void meryl72_init_state(meryl72_work *work)
{
    mem_clear((char *)&work->act, sizeof(meryl72_act_info));
    work->act.radius = 450;
    work->act.f00 = 0;
    work->act.no_walls = 1;
    work->state = 0;
    work->sub = 0;
    work->time = 0;
    work->sub_time = 0;
}

// 'p' and 'd' the place and turn.
int meryl72_init_body(meryl72_work *work, int name, int map)
{
    SVECTOR parts;
    control *ctrl;
    gm_object *body;
    gm_object *weapon;
    int motion;

    ctrl = &work->ctrl;
    if (InitControl(ctrl, name, map) < 0) {
        return -1;
    }
    GM_ConfigControlString(ctrl, GCL_GetOption('p'), GCL_GetOption('d'));
    GM_ConfigControlAttribute(ctrl, 13);
    GM_ConfigControlInterp(ctrl, 4);
    work->ctrl.wall_mask = 2;
    GM_ConfigControlTrapCheck(ctrl);
    body = &work->body.head;
    weapon = &work->weapon.head;
    if (work->s == 0) {
        motion = name_code(meryl72_motion_07a);
    } else {
        motion = name_code(meryl72_motion_09a);
    }
    GM_InitObject((gm_object_full *)body, name_code(meryl72_model), 813, motion);
    GM_ConfigObjectJoint(body);
    GM_ConfigMotionControl(body, &work->m, motion, work->a_joints, work->b_joints, ctrl, work->rots);
    GM_ConfigObjectLight(body, work->light);
    work->homing = GM_SetHomingTarget(&work->body.head.objs->parts[6].world, ctrl);
    GM_InitObject((gm_object_full *)weapon, name_code(meryl72_weapon_model), 109, 0);
    GM_ConfigObjectLight(weapon, work->light);
    GM_ConfigObjectRoot(weapon, body, 4);
    parts.vx = 0;
    parts.vy = 6;
    parts.vz = 12;
    parts.pad = 15;
    work->shadow = NewHumanShadow2(ctrl, body, parts, &work->shadow_visible);
    mel72act_queue_add(work, 2);
    if (work->s) {
        mel72act_queue_add(work, 4);
    }
    meryl72_init_state(work);
    return 0;
}

void meryl72_free(meryl72_work *work)
{
    script_args args;
    int vals[4];

    GM_ResetHomingTarget(work->homing);
    control_free(&work->ctrl);
    GM_FreeObject(&work->body.head);
    GM_FreeObject(&work->weapon.head);
    GM_FreeTarget(work->body_target);
    GV_DestroyActor(work->shadow);
    if (work->end_proc >= 0) {
        args.argc = 1;
        args.argv = vals;
        vals[0] = work->body_target->life;
        GCL_ForceExecProc(work->end_proc, &args);
    }
}

// The view shown printed; the view followed kept, then its turn's x 480, interp and shake 2, frames 0, flag 2 set.
void meryl72_camera_set(void)
{
    printf(meryl72_type_text, camera_final.held);
    printf(meryl72_rotate_text, camera_final.v.rot.vx, camera_final.v.rot.vy, camera_final.v.rot.vz);
    printf(meryl72_track_text, camera_final.v.len);
    meryl72_camera_saved = *(demo_camera *)&camera_cam;
    camera_cam.rot.vx = 480;
    camera_cam.interp = 2;
    camera_cam.shake = 2;
    camera_cam.frames = 0;
    camera_cam.flags |= 2;
}

// The view followed put back.
void meryl72_camera_back(void)
{
    *(demo_camera *)&camera_cam = meryl72_camera_saved;
}

// Camera callback 1: the view's distance an eighth of the way to 4000 each frame.
void meryl72_camera_track(void)
{
    camera_cam.len = approach_eighth(camera_cam.len, 4000);
    printf(meryl72_track_text, camera_cam.len);
}

void meryl72_die(meryl72_work *work)
{
    meryl72_free(work);
}

// The route's points from the map's file.
int meryl72_route_points(meryl72_work *work)
{
    watcher_route *route;
    watcher_route_point *src;
    int i;

    route = (watcher_route *)work->ctrl.map->hzd->hzm->entries;
    route += work->routes[work->route_at];
    fprintf(1, meryl72_route_text, work->route_at, route, route->n);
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
        fprintf(1, meryl72_action_text, work->points[i].pad);
    }
    return 0;
}

int meryl72_parse_bytes(unsigned char *p, unsigned char *out)
{
    int n;

    n = 0;
    while ((p = parse_next())) {
        *out++ = parse_int(p);
        n++;
    }
    return n;
}

int meryl72_parse_ints(unsigned char *p, int *out)
{
    int n;

    n = 0;
    while ((p = parse_next())) {
        *out++ = parse_int(p);
        n++;
    }
    return n;
}

int meryl72_init_sounds(meryl72_work *work)
{
    unsigned char *p;

    if ((p = GCL_GetOption('v'))) {
        if (meryl72_parse_ints(p, work->sounds) >= 26) {
            fprintf(0, meryl72_err_sounds);
            return -1;
        }
    }
    return 0;
}

// Each value's number, then its point's zone (255 if its y is 30000 or more), into out.
int meryl72_parse_zones(meryl72_work *work, unsigned char *opt, unsigned char *out)
{
    SVECTOR v;
    unsigned char *p;
    int n;

    n = 0;
    while ((p = parse_next())) {
        *out = parse_int(p);
        parse_vector(p, (short *)&v);
        if (v.vy < 30000) {
            *out = zone_locate(work->ctrl.map->hzd, &v, -1);
        } else {
            *out = 255;
        }
        printf(meryl72_zone_text, *out);
        out++;
        n++;
    }
    return n;
}

int meryl72_init_a(meryl72_work *work)
{
    unsigned char *p;
    int i;

    for (i = 0; i < 6; i++) {
        work->procs[i] = -1;
    }
    i = 0;
    p = GCL_GetOption('a');
    while (p) {
        if (i >= 6) {
            return -1;
        }
        work->procs[i] = parse_int(p);
        p = parse_next();
        i++;
    }
    return i;
}

// 's' and 'c', the body, 'v', 'a', 'r' (up to 3 routes), 'l', 'f', 'b', 'n' (up to 3 zones), 'a' again, the route,
// 'e', 'z', the targets; at her route's first point (with 'c' its fourth).
int meryl72_init(meryl72_work *work, int name, int map)
{
    unsigned char *p;
    int i;

    work->s = 0;
    if ((p = GCL_GetOption('s'))) {
        work->s = parse_int(p);
    }
    work->c = 0;
    if ((p = GCL_GetOption('c'))) {
        work->c = parse_int(p);
    }
    if (meryl72_init_body(work, name, map)) {
        return -1;
    }
    if (meryl72_init_sounds(work) < 0) {
        return -1;
    }
    if (meryl72_init_a(work) < 0) {
        return -1;
    }
    work->slot = 0;
    work->routes[0] = 0;
    work->route_at = 0;
    if ((p = GCL_GetOption('r'))) {
        if (meryl72_parse_bytes(p, (unsigned char *)work->routes) >= 4) {
            fprintf(0, meryl72_err_routes);
        }
    }
    work->fB58 = 2000;
    work->route = work->routes[0];
    work->life = var_link[12];
    if ((p = GCL_GetOption('l'))) {
        work->life = parse_int(p);
    }
    if (work->life < 32) {
        work->life = 512;
    }
    work->life_shown = work->life;
    printf(meryl72_life_text, work->life_shown);
    work->fB08 = 20;
    if ((p = GCL_GetOption('f'))) {
        work->fB08 = parse_int(p);
    }
    work->fAF9 = 65;
    if ((p = GCL_GetOption('b'))) {
        work->fAF9 = parse_int(p);
    }
    work->zones[work->route_at] = 255;
    if ((p = GCL_GetOption('n'))) {
        if (meryl72_parse_zones(work, p, work->zones) >= 4) {
            fprintf(0, meryl72_err_zones);
        }
    }
    work->fAFA = 65;
    if ((p = GCL_GetOption('a'))) {
        work->fAFA = parse_int(p);
    }
    work->fB0A = 1;
    if (meryl72_route_points(work) < 0) {
        fprintf(1, meryl72_err_points);
    }
    if (GCL_GetOption('e')) {
        work->end_proc = parse_int(parse_next());
    } else {
        work->end_proc = -1;
    }
    if (GCL_GetOption('z')) {
        work->z_proc = parse_int(parse_next());
    } else {
        work->z_proc = -1;
    }
    if ((work->body_target = target_alloc())) {
        meryl72_init_targets(work);
    }
    camera_set_callback(1, meryl72_camera_track);
    work->mode = 0;
    work->plan = 0;
    work->step = 0;
    work->unknown_AC2 = 0;
    work->step_time = 0;
    work->point_at = 0;
    work->goal_pos = work->points[0];
    work->goal_zone = zone_locate(work->ctrl.map->hzd, &work->goal_pos, -1);
    work->view_width = 2048;
    work->alert = 0;
    work->view_dir = 0;
    work->view_range = 4000;
    work->fADC = 0;
    work->fAD8 = 0;
    work->goal_map = GM_CurrentMap;
    work->fB28 = zero_vector;
    work->grenade = 0;
    work->fB98 = 0;
    work->stare = 0;
    work->stare_voice = 0;
    work->blush = 0;
    if (work->c) {
        work->ctrl.pos = work->points[3];
    } else {
        work->ctrl.pos = work->points[0];
    }
    work->area_wait[2] = 0;
    work->area_wait[1] = 0;
    work->area_wait[0] = 0;
    work->safe_time = 0;
    work->hit_time = 0;
    for (i = 0; i < 8; i++) {           // through senses and senses_on (open-items.md)
        work->fB1C[i] = 0;
    }
    work->senses_on = 23;
    work->fB1C[4] = -1;
    GM_ConfigControlRadarparam(&work->ctrl, 0, 4000, 2048, 0);
    work->home_pos = work->points[0];
    work->home_map = GM_CurrentMap;
    work->way_goal = work->way_zone = work->home_zone = zone_locate(work->ctrl.map->hzd, &work->ctrl.pos, -1);
    work->way_pos = work->home_pos;
    work->frames = 0;
    work->scene = 0;
    doglink_none();
    doglink_clear();
    return 0;
}

void *meryl72_new(int name, int map)
{
    meryl72_work *work;

    work = actor_new(4, sizeof(meryl72_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)meryl72_act, (actor_routine)meryl72_die, meryl72_file);
        if (meryl72_init(work, name, map) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}

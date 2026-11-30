// A soldier of s10a and s10ar from the script: watcher.c's guard ("ippanhei" with the "enemy" motions and a FAMAS)
// made out of play and hidden until zk10com.c lets it in; its behaviour is in the soldiers' other code.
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
#include "zako10.h"
#include "zk10com.h"
#include "zk10act.h"

extern int GM_GameStatus;
extern int GM_CurrentMap;
extern int map_shown;
extern short D_800B9F7A;
// In each stage's data:
extern unsigned short zako10_times[8];      // 300, 15, 30, 60, 90, 0, 32001, 30000
extern SVECTOR zako10_body_size;            // 300, 1500, 300
extern SVECTOR zako10_body_push;            // 0, 0, 0
extern SVECTOR zako10_f904_size;            // 800, 500, 800
extern SVECTOR zako10_f904_push;            // 100, 0, 0
extern SVECTOR zako10_f94C_size;            // 300, 800, 300
extern SVECTOR zako10_f94C_push;            // 0, 0, 0
extern SVECTOR zako10_no_point;             // 30000, 30000, 30000
extern int zako10_slot_ranges[8];           // 4000, 4000, 7000, then 8000
extern char zako10_err_times[];             // "Err Err Err  Set time Over\n"
extern char zako10_err_dirs[];              // "Err Err Err  Set Dir Over\n"
extern char zako10_err_work[];              // "Err not enough work !!\n"
extern char zako10_y_text[];                // " low[pory=%d]\n"
extern char zako10_err_points[];            // "watchar.c : action point Err\n"
extern char zako10_file[];                  // "zako10.c"
extern int zk10com_range;                   // the view range, beside zk10com.c's rank ranges in the data

int target_hit_class80(target *self);
int GM_ConfigMotionControl(gm_object *obj, motion_ctrl *m, int name, motion_joint *a_joints, motion_joint *b_joints,
                           control *ctrl, SVECTOR *rots);
int GM_ConfigMotionAdjust(gm_object *obj, SVECTOR *adjust);
void *glight_new(MATRIX *follow, int **on);

// Units of no file yet:

int ReadNodes(zako10_work *work);
void SetVisible(zako10_work *work);

// Back in play once zk10com.c has let the soldiers back (its message 1).
void zako10_check_back(zako10_work *work)
{
    if (work->out && zk10com_back > 0) {
        work->shown = 1;
        GM_ConfigControlAttribute(&work->ctrl, 13);
        work->out = 0;
        work->doing = 0;
    }
}

// The object's model, its 16 parts and their polygons, from another loaded model file.
void zako10_set_model(dg_obj *objs, dg_kmd *kmd)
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

void SetVisible(zako10_work *work)
{
    if (work->shown) {
        if (work->y == 1) {
            if ((GM_GameStatus & 0x50) || D_800B9F7A) {
                if (work->model_own_on != 1) {
                    work->model_own_on = 1;
                    zako10_set_model(work->body.head.objs, work->model_own);
                }
            } else if (work->model_own_on) {
                work->model_own_on = 0;
                zako10_set_model(work->body.head.objs, work->model_y);
            }
        }
        work->body.head.objs->flags &= ~0x80;
        work->weapon.head.objs->flags &= ~0x80;
        *work->shadow_visible = 1;
        *work->glight_on = 1;
    } else {
        work->body.head.objs->flags |= 0x80;
        work->weapon.head.objs->flags |= 0x80;
        *work->shadow_visible = 0;
        *work->glight_on = 0;
    }
}

void zako10_act(zako10_work *work)
{
    VECTOR scale;
    control *ctrl;
    target *t;

    ctrl = &work->ctrl;
    if (GM_CheckMessage(work, work->ctrl.name, 0x3223)) {        // "kill"
        GV_DestroyActor(&work->head);
        return;
    }
    zako10_check_back(work);
    if (!work->out) {
        zk10act_take_push(work);
        GM_ActControl(ctrl);
        object_act(&work->body.head);
        object_act(&work->weapon.head);
        DG_GetLightMatrix2(&ctrl->pos, work->light);
        zk10act_think(work);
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
        scale.vx = scale.vy = scale.vz = work->scale;
        ScaleMatrix(&work->body.head.objs->world, &scale);
    }
    SetVisible(work);
}

void zako10_init_targets(zako10_work *work)
{
    target *t;
    target *t2;
    int life;
    int f;

    t = work->body_target;
    life = work->life;
    f = work->fB80;
    target_set(t, 159, 2, &zako10_body_size);
    target_set_weapon(t, 1, -1, life, f, &zako10_body_push);
    target_set_attack(t, -1, f, 0, 0);
    GM_SetC4Target(t, (int)&work->body.head.objs->parts[1].world);
    t2 = &work->f904;
    target_set(t2, 4, 1, &zako10_f904_size);
    target_set_weapon(t2, 7, 5, 0, 3, &zako10_f904_push);
    t2 = &work->f94C;
    target_set(t2, 128, 2, &zako10_f94C_size);
    target_set_weapon(t2, 7, 5, 0, 0, &zako10_f94C_push);
}

void zako10_init_state(zako10_work *work)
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
int zako10_init_body(zako10_work *work, int name, int map)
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
    for (i = 0; i < 0; i++) {           // clears none of the tasks
        work->tasks[i] = 0;
    }
    parts.vx = 0;
    parts.vy = 6;
    parts.vz = 12;
    parts.pad = 15;
    work->shadow = NewHumanShadow2(ctrl, body, parts, &work->shadow_visible);
    work->glight = glight_new(&body->objs->parts[4].world, &work->glight_on);
    zk10act_queue_add(work, 0);
    zako10_init_state(work);
    return 0;
}

void zako10_free(zako10_work *work)
{
    zk10com_slot_free(work->slot);
    control_free(&work->ctrl);
    GM_FreeObject(&work->body.head);
    GM_FreeObject(&work->weapon.head);
    GM_FreeTarget(work->body_target);
    GV_DestroyActor(work->glight);
    GV_DestroyActor(work->shadow);
    GM_ResetHomingTarget(work->homing);
}

void zako10_die(zako10_work *work)
{
    zako10_free(work);
}

// The 'r' route's points from the map's file.
int ReadNodes(zako10_work *work)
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

int zako10_parse_shorts(unsigned char *p, short *out)
{
    int n;

    n = 0;
    while ((p = parse_next())) {
        *out++ = parse_int(p);
        n++;
    }
    return n;
}

int zako10_parse_ints(unsigned char *p, int *out)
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
int zako10_init_times(zako10_work *work)
{
    unsigned char *p;
    int i;
    int d;

    for (i = 0; i < 8; i++) {
        work->times[i] = zako10_times[i];
    }
    if ((p = GCL_GetOption('t'))) {
        if (zako10_parse_ints(p, &work->times[1]) >= 5) {
            printf(zako10_err_times);
            return -1;
        }
    }
    for (i = 3, d = 3072; d >= 0; i--, d -= 1024) {
        work->dirs[i] = d;
    }
    if ((p = GCL_GetOption('i'))) {
        if (zako10_parse_shorts(p, work->dirs) >= 5) {
            printf(zako10_err_dirs);
            return -1;
        }
    }
    return 0;
}

// 'r' the route, 'l' the life (192), 'f' (7), 'b' (65), 'g' (255), 'n' a zone, 'a' (65; 83 'S'), 's' added to the
// scale. Made out of play.
void zako10_init(zako10_work *work, int name, int map)
{
    unsigned char *p;
    int i;

    zako10_init_body(work, name, map);
    work->slot = zk10com_slot_new(work);
    if (work->slot < 0) {
        printf(zako10_err_work);
    }
    zako10_init_times(work);
    work->route = 0;
    if ((p = GCL_GetOption('r'))) {
        work->route = parse_int(p);
    }
    work->life = 192;
    if ((p = GCL_GetOption('l'))) {
        work->life = parse_int(p);
    }
    work->fB80 = 7;
    if ((p = GCL_GetOption('f'))) {
        work->fB80 = parse_int(p);
    }
    work->fB75 = 65;
    if ((p = GCL_GetOption('b'))) {
        work->fB75 = parse_int(p);
    }
    printf(zako10_y_text, work->y);
    work->resets_left = 255;
    if ((p = GCL_GetOption('g'))) {
        work->resets_left = parse_int(p);
    }
    if (work->fB75 == 90) {
        work->resets_left = 0;
    }
    work->rank_range = zako10_slot_ranges[work->slot];
    work->rank = work->slot;
    work->zone = 255;
    if ((p = GCL_GetOption('n'))) {
        work->zone = parse_int(p);
    }
    work->fB76 = 65;
    if ((p = GCL_GetOption('a'))) {
        work->fB76 = parse_int(p);
    }
    if (work->fB76 == 83) {
        zk10act_queue_add(work, 1);
    }
    work->scale = 4096;
    if ((p = GCL_GetOption('s'))) {
        work->scale += parse_int(p);
    }
    work->drops_on = 1;
    if (ReadNodes(work) < 0) {
        fprintf(1, zako10_err_points);
    }
    if ((work->body_target = target_alloc())) {
        zako10_init_targets(work);
    }
    work->mode = 0;
    work->plan = 0;
    work->plan_step = 0;
    work->search_step = 0;
    work->step_time = 0;
    work->look_time = 0;
    work->prints_followed = 0;
    work->mark_time = 0;
    work->point_at = 0;
    work->none_near = 0;
    work->doing = 0;
    work->goal_pos = work->points[0];
    work->goal_zone = zone_locate(work->ctrl.map->hzd, &work->goal_pos, -1);
    work->alert = 0;
    work->shown = 1;
    work->view_dir = 0;
    work->view_width = 512;
    work->last_sight = 0;
    work->voice = 0;
    work->point_time = 0;
    work->goal_map = GM_CurrentMap;
    work->view_range = zk10com_range;
    work->seen_at = zako10_no_point;
    work->grenade = 0;
    work->ctrl.pos = work->points[0];
    work->next_route = 0;
    work->fB7B = work->zone;
    for (i = 0; i < 8; i++) {           // through senses and senses_on (open-items.md)
        work->fB98[i] = 0;
    }
    work->senses_on = 0;
    work->fB98[4] = -1;
    GM_ConfigControlRadarparam(&work->ctrl, 0, 512, zk10com_range, 0);
    work->home_pos = work->points[0];
    work->home_map = GM_CurrentMap;
    work->way_goal = work->way_zone = work->home_zone = zone_locate(work->ctrl.map->hzd, &work->ctrl.pos, -1);
    work->way_pos = work->home_pos;
    work->homing->flag = 0;
    work->alert = 0;
    GM_ConfigControlAttribute(&work->ctrl, 0);
    work->shown = 0;
    work->body_target->class = 1;
    work->out = 1;
    work->doing = 0x10000000;
}

void *zako10_new(int name, int map)
{
    zako10_work *work;

    work = actor_new(4, sizeof(zako10_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)zako10_act, (actor_routine)zako10_die, zako10_file);
        zako10_init(work, name, map);
    }
    return work;
}

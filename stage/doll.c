// Scripted figure: a model with its motion walked along the map's routes, with its shadow, sounds and voices and a
// model in its hand (the FAMAS with its glow); its think code is in dollthnk.c, its route in dollroute.c.
#include "sdk.h"
#include "actor.h"
#include "message.h"
#include "control.h"
#include "object.h"
#include "motion.h"
#include "hzd.h"
#include "light.h"
#include "gcl.h"
#include "asiato2.h"
#include "doll.h"

extern int GM_CurrentMap;
// In each stage's data:
extern char doll_file[];                    // "doll.c"
extern short doll_times[8];                 // 31000, 15, 30, 60, 90, 32000, 32001, 30000
extern char doll_err_routes[];              // "Err Err Err Change Root Num Over !!\n"
extern char doll_err_sounds[];              // "Err Err Err Sound Buff Over !!\n"
extern char doll_err_voices[];              // "Max Voice Over!! \n"
extern char doll_err_times[];               // "Err Err Err  Set time Over\n"
extern char doll_err_dirs[];                // "Err Err Err  Set Dir Over\n"
extern char doll_se_text[];                 // " motion[%d] flam[%d] se[%d] "
extern char doll_se_text2[];                // " mode[%d] foot[%d]\n"
extern char doll_err_se[];                  // "Err Err Err  Set SE Over\n"
extern char doll_act_text[];                // "doll act=%d \n"
extern char doll_err_points[];              // "demodoll.c : action point Err\n"

void *shadow_new(control *ctrl, gm_object *body, SVECTOR parts);
void *glight_new(MATRIX *follow, int **on);
int GM_ConfigMotionControl(gm_object *obj, motion_ctrl *m, int name, motion_joint *a_joints, motion_joint *b_joints,
                           control *ctrl, SVECTOR *rots);
int GM_ConfigMotionAdjust(gm_object *obj, SVECTOR *adjust);

void doll_messages(doll_work *work)
{
    message *msg;
    int n;

    n = (signed char)(work->ctrl.n_messages = message_receive(work->ctrl.name, &work->ctrl.messages));
    msg = work->ctrl.messages;
    for (; n > 0; n--) {
        switch (msg->data[0]) {
        case 0x2761:
            work->sounds_on = 1;
            break;
        case 0xED7F:
            work->sounds_on = 0;
            break;
        }
        msg++;
    }
}

void doll_act(doll_work *work)
{
    control *ctrl;

    ctrl = &work->ctrl;
    if (!GM_CheckMessage(work, work->ctrl.name, 0x3223)) {      // "kill"
        doll_messages(work);
        GM_ActControl(ctrl);
        object_act(&work->body.head);
        dollthnk_think(work);
        DG_GetLightMatrix2(&ctrl->pos, work->light);
        if (!GM_CheckMessage(work, work->ctrl.name, 0x3223)) {
            return;
        }
    }
    GV_DestroyActor(&work->head);
}

// The route's points from the map's file.
int doll_route_points(doll_work *work)
{
    doll_route *route;
    doll_route_point *src;
    int i;

    route = (doll_route *)work->ctrl.map->hzd->hzm->entries;
    route += work->routes[work->route_at];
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

int doll_parse_bytes(unsigned char *p, unsigned char *out)
{
    int n;

    n = 0;
    while ((p = parse_next())) {
        *out++ = parse_int(p);
        n++;
    }
    return n;
}

int doll_parse_shorts(unsigned char *p, short *out)
{
    int n;

    n = 0;
    while ((p = parse_next())) {
        *out++ = parse_int(p);
        n++;
    }
    return n;
}

int doll_parse_ints(unsigned char *p, int *out)
{
    int n;

    n = 0;
    while ((p = parse_next())) {
        *out++ = parse_int(p);
        n++;
    }
    return n;
}

int doll_init_routes(doll_work *work)
{
    unsigned char *p;

    work->routes[0] = 0;
    work->route_at = 0;
    if ((p = GCL_GetOption('r'))) {
        if (doll_parse_bytes(p, work->routes) >= 4) {
            fprintf(0, doll_err_routes);
            return -1;
        }
    }
    return 0;
}

int doll_init_sounds(doll_work *work)
{
    unsigned char *p;
    int i;

    for (i = 4; i >= 0; i--) {
        work->sounds[i] = 0;
    }
    if ((p = GCL_GetOption('s'))) {
        if (doll_parse_ints(p, work->sounds) >= 5) {
            fprintf(0, doll_err_sounds);
            return -1;
        }
    }
    return 0;
}

// 'm' the model, 'o' the motion, 'c' the control's kind, 'p' and 'd' its place and turn, 'g' (1) the body's kind,
// 's' the voices, 'b', 'w' the model in its hand.
int doll_init_body(doll_work *work, int name, int map)
{
    SVECTOR parts;
    unsigned char *p;
    control *ctrl;
    gm_object *body;
    int model, motion;
    int c, attr;
    int g;
    int i;
    int w;

    work->flags = 0;
    if (!(p = GCL_GetOption('m'))) {
        return -1;
    }
    model = parse_int(p);
    if (!(p = GCL_GetOption('o'))) {
        return -1;
    }
    motion = parse_int(p);
    if ((p = GCL_GetOption('c'))) {
        c = parse_int(p);
    } else {
        c = 0;
    }
    switch (c) {
    case 0:
        attr = 0;
        break;
    case 1:
        attr = 4096;
        break;
    case 2:
        attr = 16;
        break;
    default:
        attr = -1;
        break;
    }
    ctrl = &work->ctrl;
    if (InitControl(ctrl, name, map) < 0) {
        return -1;
    }
    GM_ConfigControlString(ctrl, GCL_GetOption('p'), GCL_GetOption('d'));
    if (attr >= 0) {
        GM_ConfigControlAttribute(ctrl, attr | 5);
    }
    work->ctrl.radius = -1;
    GM_ConfigControlInterp(ctrl, 4);
    GM_ConfigControlTrapCheck(ctrl);
    work->ctrl.wall_mask = 1;
    work->flags |= 1;
    body = &work->body.head;
    if (!(p = GCL_GetOption('g'))) {
        g = 1;
    } else {
        g = parse_int(p);
    }
    if (g) {
        GM_InitObject((gm_object_full *)body, model, 813, motion);
    } else {
        GM_InitObject((gm_object_full *)body, model, 45, motion);
    }
    GM_ConfigObjectJoint(body);
    GM_ConfigMotionControl(body, &work->m, motion, work->a_joints, work->b_joints, ctrl, work->rots);
    body->objs->root_rot = 0;
    GM_ConfigObjectLight(body, work->light);
    work->flags |= 2;
    GM_ConfigMotionAdjust(&work->body.head, work->adjust);
    work->voice = -1;
    if ((p = GCL_GetOption('s'))) {
        work->voices[0] = parse_int(p);
        i = 1;
        while ((p = parse_next())) {
            if (i >= 8) {
                printf(doll_err_voices);
                return -1;
            }
            work->voices[i++] = parse_int(p);
        }
    } else {
        for (i = 7; i >= 0; i--) {
            work->voices[i] = 0;
        }
    }
    work->voice_chain = 1;
    if ((p = GCL_GetOption('b'))) {
        work->voice_chain = parse_int(p);
    }
    parts.vx = 0;
    parts.vy = 6;
    parts.vz = 12;
    parts.pad = 15;
    work->shadow = shadow_new(ctrl, body, parts);
    if (!work->shadow) {
        return -1;
    }
    work->flags |= 4;
    if (!(p = GCL_GetOption('w'))) {
        return 0;
    }
    w = parse_int(p);
    GM_InitObject((gm_object_full *)&work->weapon, w, 109, 0);
    GM_ConfigObjectLight(&work->weapon, work->light);
    GM_ConfigObjectRoot(&work->weapon, body, 4);
    work->flags |= 8;
    if (w == 0x4725) {                  // "famas"
        work->glight = glight_new(&body->objs->parts[4].world, 0);
        if (!work->glight) {
            return -1;
        }
        work->flags |= 0x10;
    }
    return 0;
}

// 'f' four times after the first, 'v' four directions.
int doll_init_times(doll_work *work)
{
    unsigned char *p;
    int i;
    int d;

    for (i = 0; i < 8; i++) {
        work->times[i] = doll_times[i];
    }
    if ((p = GCL_GetOption('f'))) {
        if (doll_parse_shorts(p, &work->times[1]) >= 5) {
            printf(doll_err_times);
            return -1;
        }
    }
    for (i = 3, d = 3072; d >= 0; i--, d -= 1024) {
        work->dirs[i] = d;
    }
    if ((p = GCL_GetOption('v'))) {
        if (doll_parse_shorts(p, work->dirs) >= 5) {
            printf(doll_err_dirs);
            return -1;
        }
    }
    return 0;
}

// Each 'x' vector: the motion, the frame, and the sound (bits 0-7), its mode (8-9) and foot (10-11).
int doll_parse_se(unsigned char *p, doll_work *work)
{
    SVECTOR v;
    doll_se *e;

    while ((p = parse_next())) {
        parse_vector(p, (short *)&v);
        e = &work->se[v.vx];            // not checked against se's 12 (open-items.md)
        if (e->n >= 4) {
            return -1;
        }
        e->items[e->n].frame = v.vy;
        e->items[e->n].se = v.vz & 0xFF;
        e->items[e->n].mode = (v.vz >> 8) & 3;
        e->items[e->n].foot = (v.vz >> 10) & 3;
        printf(doll_se_text, v.vx, v.vy, e->items[e->n].se);
        printf(doll_se_text2, e->items[e->n].mode, e->items[e->n].foot);
        e->n++;
    }
    return 0;
}

int doll_init_a(doll_work *work)
{
    unsigned char *p;
    int i;

    for (i = 0; i < 8; i++) {
        work->procs[i] = -1;
    }
    i = 0;
    p = GCL_GetOption('a');
    while (p) {
        if (i >= 8) {
            return -1;
        }
        work->procs[i] = parse_int(p);
        p = parse_next();
        i++;
    }
    return i;
}

int doll_init_n(doll_work *work)
{
    unsigned char *p;
    int i;

    for (i = 0; i < 16; i++) {
        work->text_counts[i] = 0;
    }
    i = 0;
    p = GCL_GetOption('n');
    while (p) {
        if (i >= 16) {
            return -1;
        }
        work->text_counts[i] = parse_int(p);
        p = parse_next();
        i++;
    }
    return i;
}

int doll_init_se(doll_work *work)
{
    unsigned char *p;
    int i;
    int r;

    for (i = 11; i >= 0; i--) {
        work->se[i].n = 0;
    }
    if ((p = GCL_GetOption('x'))) {
        if ((r = doll_parse_se(p, work)) < 0) {
            printf(doll_err_se);
            return -1;
        }
        return r;
    }
    return 0;
}

void doll_die(doll_work *work)
{
    if (work->flags & 1) {
        control_free(&work->ctrl);
    }
    if (work->flags & 2) {
        GM_FreeObject(&work->body.head);
    }
    if (work->flags & 8) {
        GM_FreeObject(&work->weapon);
    }
    if (work->flags & 4) {
        actor_destroy_listed(work->shadow);
    }
    if (work->flags & 0x10) {
        actor_destroy_listed(work->glight);
    }
    if (work->flags & 0x20) {
        actor_destroy_listed(work->footprints);
    }
    if (work->proc >= 0) {
        if (work->exec_proc) {
            GCL_ExecProc(work->proc, 0);
        } else {
            GCL_ForceExecProc(work->proc, 0);
        }
    }
}

// The first point's action (1 to 15, as the body's action + 1), or none.
void doll_set_action(doll_work *work)
{
    int act;

    act = work->points[0].pad & 0x1F;
    printf(doll_act_text, act);
    if (act >= 1 && act <= 15) {
        GM_ConfigObjectAction(&work->body.head, act + 1, 0, 0);
        work->action = act + 1;
        work->point_orders = act;
        work->wait = 1;
        dollthnk_order(work);
    } else {
        GM_ConfigObjectAction(&work->body.head, 0, 0, 0);
    }
    work->ctrl.height = work->body.head.height;
}

int doll_init(doll_work *work, int name, int map)
{
    unsigned char *p;

    if (doll_init_body(work, name, map) < 0) {
        return -1;
    }
    doll_init_sounds(work);
    if (doll_init_routes(work) < 0) {
        return -1;
    }
    if (doll_route_points(work) < 0) {
        fprintf(1, doll_err_points);
        return -1;
    }
    if (doll_init_times(work) < 0) {
        return -1;
    }
    if (doll_init_se(work) < 0) {
        return -1;
    }
    if (doll_init_a(work) < 0) {
        return -1;
    }
    if (doll_init_n(work) < 0) {
        return -1;
    }
    if (GCL_GetOption('e')) {
        work->proc = parse_int(parse_next());
    } else {
        work->proc = -1;
    }
    work->exec_proc = 0;
    if (GCL_GetOption('z')) {
        work->exec_proc = parse_int(parse_next());
    }
    if ((p = GCL_GetOption('k'))) {
        work->head_part = parse_int(p);
    } else {
        work->head_part = 6;
    }
    if ((p = GCL_GetOption('h'))) {
        work->smoke = parse_int(p);
    } else {
        work->smoke = 0;
    }
    if ((p = GCL_GetOption('i'))) {
        work->alt_walk = parse_int(p);
    } else {
        work->alt_walk = -1;
    }
    if ((p = GCL_GetOption('j'))) {
        work->flags |= 0x20;
        work->footprints = asiato2_new(&work->ctrl, &work->body.head, parse_int(p), (int *)&work->foot);
    }
    work->foot = 0;
    work->sounds_on = 1;
    work->fE44 = 0;
    work->fE40 = 0;
    work->alt_walk_on = 0;
    work->route_off = 0;
    work->mode = 0;
    work->phase = 0;
    work->point = 0;
    work->goal_pos = work->points[0];
    work->goal_zone = zone_locate(work->ctrl.map->hzd, &work->goal_pos, -1);
    work->goal_map = GM_CurrentMap;
    work->ctrl.pos = work->points[0];
    work->home_pos = work->points[0];
    work->home_map = GM_CurrentMap;
    work->way_goal = work->way_zone = work->home_zone = zone_locate(work->ctrl.map->hzd, &work->ctrl.pos, -1);
    work->way_pos = work->home_pos;
    work->ctrl.turn.vy = work->ctrl.rot.vy = work->dirs[(work->home_pos.pad & 0x300) >> 8];
    doll_set_action(work);
    return 0;
}

void *doll_new(int name, int map)
{
    doll_work *work;

    work = actor_new(4, sizeof(doll_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)doll_act, (actor_routine)doll_die, doll_file);
        if (doll_init(work, name, map) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}

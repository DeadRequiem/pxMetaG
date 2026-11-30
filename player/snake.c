// The player's actor (0x8005CE24-0x8005DF90): its frame, its clean-up and its maker (chara 0x21CA in chara_table).
// The frame runs the pad, the motion, the control and the floor found, then the state (snake_frame), the body's
// target and the camera's eye. The maker reads the script's options: 'p' place, 'd' turn, 'm' model, 'o' motion,
// 'l' and 'r' the aim's range and limit, 't' the view's pitch limits, 'e' a procedure run when it dies.

#include "sdk.h"
#include "actor.h"
#include "control.h"
#include "object.h"
#include "gamed.h"
#include "gcl.h"
#include "geom.h"
#include "floor.h"
#include "util.h"
#include "approach.h"
#include "camera.h"
#include "motion.h"
#include "target.h"
#include "pad.h"
#include "light.h"
#include "chanl.h"
#include "prim.h"
#include "dg.h"
#include "error.h"
#include "text.h"
#include "trapcmd.h"
#include "snake.h"
#include "shadow.h"
#include "bakudan.h"
#include "jirai.h"
#include "rmissile.h"

// A record of bakudan_list or jirai_list: one pointer clears both.
typedef struct {
    int f0;
    int f4;
    int f8;
    int fC;
} snake_list16;

extern int player_action_frame;
extern int gamed_player_move_routine;   // a routine (snake_work *) or 0; returning nonzero skips the control's step
extern int gamed_player_place_routine;  // a routine (snake_work *) or 0; returning nonzero skips placing the body
extern int player_shadow_off;
extern gm_object *player_object;        // the player's object while it lives
extern short snake_stance_test_y[];
extern int gamed_player_zone;
extern SVECTOR gamed_player_pos;
extern control *gamed_player_control;
extern SVECTOR zero_vector;
extern unsigned short item_kinds[];
extern unsigned short weapon_kinds[];
extern snake_actions snake_weapon_actions[];
extern void *snake_stance_states[];              // the state each stance starts in
extern control *tenage_ctrls[16];
extern int tenage_set_off;
extern int tenage_count;
extern target *sgtrect3_target;
extern unsigned char snake_names_used[64];
extern int tabako_smoke;
extern int GM_CurrentMap;

snake_work *snake_actor;
hzd_floor *snake_floor_hits[2];               // the floor and the ceiling found (floor_hit_recs)
int snake_floor_n;
short snake_pitch_max;                       // the view's pitch limits ('t')
short snake_pitch_min;
int snake_place_rec;
SVECTOR *snake_slide_wall;

void snake_weapon_change(snake_work *work, int notify);
void snake_item_change(snake_work *work, int notify);
void snake_view_reset(snake_work *work);
void snake_crawlspace_on(snake_work *work);
int snake_stance_action(snake_work *work, int n);
int GM_ConfigMotionControl(gm_object *obj, motion_ctrl *m, int name, motion_joint *a_joints, motion_joint *b_joints,
                           control *ctrl, SVECTOR *rots);
void snake_do_events(snake_work *work);
void snake_stop_when_dead(snake_work *work);
void snake_frame(snake_work *work);
int GM_PushTarget(target *self);

// Whether the pad has a button held or let go this frame.
static __inline__ int snake_pad_used(pad_state *p)
{
    return p->status | p->release;
}

// A fall's step slowing to nothing; flag 0x800000 ends on landing.
static __inline__ void snake_fall_step(snake_work *work)
{
    SVECTOR v;

    v = work->fA64;
    approach_eighth_v(&v.vx, &zero_vector.vx, 3);
    if (vec_length(&v) >= 9) {
        work->fA64 = v;
    }
    work->ctrl.step.vx = work->fA64.vx;
    work->ctrl.step.vz = work->fA64.vz;
    if (work->ctrl.level_hit & 1) {
        snake_flags_clear(work, 0x800000);
    }
}

// 1 while flag 0x40000 holds the player still after the script's events.
static __inline__ int snake_held(snake_work *work)
{
    if (snake_flags_test(work, 0x40000)) {
        snake_take_messages(work);
        snake_do_events(work);
        if (snake_flags_test(work, 0x40000)) {
            player_action_frame = 0;
            geom_place(&work->ctrl.pos, &work->ctrl.rot);
            geom_read_matrix(&work->body.head.objs->world);
            return 1;
        }
    }
    return 0;
}

// With status bit 0x10000000 the last pad used drives the player (status 0x8000000 while it is the second).
void snake_actor_act(snake_work *work)
{
    target *t;
    int h;
    int floor;
    SVECTOR pos;
    SVECTOR eye;

    if (snake_held(work)) {
        return;
    }
    if (snake_status_test(0x10000000)) {
        if (snake_pad_used(&pads[1])) {
            snake_status_set(0x8000000);
            work->pad = &pads[1];
        } else if (snake_pad_used(&pads[0])) {
            snake_status_clear(0x8000000);
            work->pad = &pads[0];
        }
    } else {
        work->pad = &pads[0];
    }
    t = work->body_target;
    if (t->damaged & 8) {
        vec_add(&t->push, &work->ctrl.step, &work->ctrl.step);
        t->damaged &= ~8;
        t->push = zero_vector;
    }
    h = work->body.head.height;
    object_act_motion(&work->body.head);
    if (snake_flags_test(work, 0x800000) && !snake_flags_test(work, 0x8000000)) {
        snake_fall_step(work);
    }
    if (snake_flags_test(work, 0x2000000)) {
        work->ctrl.step.vz = 0;
        work->ctrl.step.vx = 0;
    }
    floor = work->ctrl.floor;
    work->ctrl.fixed_y = snake_stance_test_y[work->fA22] + floor;
    if ((work->ctrl.skip & 8) && work->f798 < 750) {
        work->ctrl.fixed_y = work->ctrl.pos.vy;
    }
    if (work->fA22 != 0 && h >= 500) {
        work->ctrl.height = 496;
    }
    snake_update_life(work);
    snake_stop_when_dead(work);
    snake_take_messages(work);
    if (gamed_player_move_routine == 0 || !((int (*)(snake_work *))gamed_player_move_routine)(work)) {
        GM_ActControl(&work->ctrl);
    }
    snake_floor_hits[1] = 0;
    snake_floor_hits[0] = 0;
    snake_floor_n = 0;
    if (work->ctrl.radius != -2) {
        floor_hit_recs(snake_floor_hits);
        if (snake_floor_hits[0]) {
            snake_floor_n = snake_floor_hits[0]->v[3].n;
        }
    }
    // A drop of 250 or more without a floor of kind 2 under it starts a fall.
    if (floor - work->ctrl.floor >= 250 && !snake_flags_test(work, 0x8000000) &&
        (snake_floor_hits[0] == 0 || snake_floor_hits[0]->box.h0 == 2)) {
        snake_flags_set(work, 0x800000);
        work->fA64 = work->ctrl.step;
        work->fA64.vy = 0;
    }
    if (gamed_player_move_routine) {
        snake_update_life(work);
    }
    if (work->ctrl.radius == -2) {
        work->ctrl.pos.vy += work->body.head.height - h;
        geom_place(&work->ctrl.pos, &work->ctrl.rot);
    }
    if (gamed_player_place_routine == 0 || !((int (*)(snake_work *))gamed_player_place_routine)(work)) {
        snake_update_life(work);
        object_place(&work->body.head);
    }
    if (gamed_player_place_routine) {
        snake_update_life(work);
    }
    snake_flags_clear(work, 0x1000000);
    DG_GetLightMatrix2(&work->ctrl.pos, work->light);
    *work->shadow_visible = !player_shadow_off;
    GM_MoveTarget(work->body_target, &work->ctrl.pos);
    eye = work->ctrl.pos;
    if (!snake_flags_test(work, 2048)) {
        eye.vy = work->body.head.objs->parts[6].world.t[1];
    }
    if (work->fA22 == 2) {
        eye.vy += 320;
    }
    work->fA5C = eye;
    camera_subject.rot2 = work->ctrl.rot;
    camera_subject.rot2.vy &= 0xFFF;
    snake_frame(work);
    {
        target *bt;

        bt = work->body_target;
        bt->hit_push = work->ctrl.step;
        GM_PushTarget(bt);
    }
    if (camera_cam.mode) {
        approach_quarter_v(&camera_subject.v.eye.vx, &work->fA5C.vx, 3);
    } else {
        camera_subject.v.eye = eye;
    }
    pos = work->ctrl.pos;
    gamed_player_pos = pos;
    if (snake_flags_test(work, 0x8000)) {
        gamed_player_pos = work->fA5C;
        GM_MoveTarget(work->body_target, &work->fA5C);
    }
    floor = work->ctrl.floor;
    pos.vy = floor;
    work->zone = zone_locate(work->ctrl.map->hzd, &pos, work->zone);
    gamed_player_zone = work->zone;
    if (snake_status_test(2)) {
        if (camera_subject.v.eye.vy < floor + 150) {
            camera_subject.v.eye.vy = floor + 150;
        } else if (camera_subject.v.eye.vy > floor + 250) {
            camera_subject.v.eye.vy = floor + 250;
        }
    }
    snake_status_clear(16384);
    if (snake_status_test(3)) {
        snake_status_set(16384);
    }
}

// The stance is kept in var_link[16] for the next player made.
void snake_actor_die(snake_work *work)
{
    dg_prim *prim;

    control_free(&work->ctrl);
    GM_FreeObject(&work->body.head);
    GM_FreeTarget(work->body_target);
    prim = work->f928;
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
    var_link[16] = work->fA22;
    if (work->shadow) {
        actor_destroy_listed(work->shadow);
    }
    if (work->weapon_actor) {
        actor_destroy_listed(work->weapon_actor);
    }
    if (work->item_actor) {
        actor_destroy_listed(work->item_actor);
    }
    if (gamed_player_control == &work->ctrl) {
        gamed_player_control = 0;
    }
    if (player_object == &work->body.head) {
        player_object = 0;
    }
}

// prim_make, the primitive queued in its channel and shown in the current maps.
static __inline__ dg_prim *snake_get_prim(int flags, int n, int chanl, SVECTOR *v, void *extra)
{
    dg_prim *prim;

    prim = prim_make(flags, n, chanl, v, extra);
    if (prim) {
        chanl_queue_prim(prim);
        prim->groups = GM_CurrentMap;
    }
    return prim;
}

// f928: two textured squares under the player (texture 2267), its points at f92C.
static __inline__ int snake_make_prim(snake_work *work)
{
    dg_prim *prim;
    dg_texture *tex;
    POLY_GT4 *pk;
    int i;
    int j;
    SVECTOR *v;

    v = work->f92C;
    prim = snake_get_prim(22, 2, 0, v, 0);
    if (!prim) {
        return -1;
    }
    tex = text_get(2267);
    work->f924 = tex;
    if (!tex) {
        return -1;
    }
    prim->ot_offset = 500;
    for (i = 0; i < 2; i++) {
        pk = (POLY_GT4 *)prim->packs[i];
        for (j = 0; j < 2; j++, pk++) {
            *(unsigned long *)&pk->r0 = 0;
            *(unsigned long *)&pk->r1 = 0x808080;
            *(unsigned long *)&pk->r2 = 0;
            *(unsigned long *)&pk->r3 = 0x808080;
            setlen(pk, 12);
            setcode(pk, 0x3E);
            pk->tpage = tex->tpage;
            pk->clut = tex->clut;
        }
    }
    v[0].vx = v[2].vx = -100;
    v[0].vy = v[1].vy = v[2].vy = v[3].vy = -300;
    v[0].vz = v[2].vz = 300;
    v[1].vx = -800;
    v[1].vz = 2000;
    v[3].vx = 800;
    v[3].vz = 2000;
    prim->flags |= 0x100;
    work->f928 = prim;
    return 0;
}

// The first action in the stance found; 4 when it starts holding a weapon or item with item 2..4.
static __inline__ int snake_start_action(snake_work *work)
{
    int action;

    action = snake_stance_action(work, work->fA22);
    if ((work->item_kind & 1) || (work->weapon_kind & 0x20)) {
        if ((unsigned int)(work->item - 2) < 3) {
            action = 4;
        }
    } else {
        snake_set_state(work, snake_stance_states[work->fA22]);
    }
    return action;
}

// Stance 3 in var_link[16] (left by the last player) starts lying with the state snake_state_crawlspace_lie.
static __inline__ int snake_init(snake_work *work, int name, int map)
{
    control *ctrl;
    gm_object_full *body;
    int model;
    int action;
    target *t;
    dg_texture *tex;
    POLY_FT4 *pk;
    int i;
    unsigned char u;
    unsigned char v;
    snake_list16 *list;
    unsigned char *p;
    SVECTOR ind;
    SVECTOR size;
    SVECTOR *ps;
    unsigned char *opt;

    ctrl = &work->ctrl;
    if (InitControl(ctrl, name, map) < 0) {
        return -1;
    }
    opt = GCL_GetOption('p');
    GM_ConfigControlString(ctrl, opt, GCL_GetOption('d'));
    GM_ConfigControlHazard(ctrl, 0, 450, 450);
    ctrl->wall_mask = 1;
    GM_ConfigControlAttribute(ctrl, 1);
    GM_ConfigControlTrapCheck(ctrl);
    model = 0x992D;
    body = &work->body;
    if (GCL_GetOption('m')) {
        model = parse_int(parse_next());
    }
    GM_InitObject(body, model, 813, 0x992D);
    GM_ConfigObjectJoint(&body->head);
    GM_ConfigMotionControl(&body->head, &work->m, 0x992D, work->a_joints, work->b_joints, ctrl, work->rots);
    GM_ConfigObjectLight(&body->head, work->light);
    gamed_player_control = ctrl;
    gamed_player_pos = ctrl->pos;
    player_object = &body->head;
    snake_view_reset(work);
    if (snake_make_prim(work) < 0) {
        return -1;
    }
    work->fA22 = var_link[16];
    if (work->fA22 == 3) {
        if ((item_kinds[var_link[15]] & 2) || (unsigned short)(var_link[15] - 2) < 3) {
            var_link[15] = -1;
        }
        if (weapon_kinds[var_link[14]] & 0x200) {
            var_link[14] = -1;
        }
    }
    work->zone = -1;
    work->weapon = -2;
    snake_weapon_change(work, 0);
    work->item = -1;
    snake_item_change(work, 0);
    work->actions = (unsigned char **)&snake_weapon_actions[var_link[14]];
    work->fA24 = 450;
    work->fA40 = work->ctrl.pos;
    work->fA5C = work->ctrl.pos;
    camera_subject.v.eye = work->fA5C;
    if (GCL_GetOption('o')) {
        work->motion = parse_int(parse_next());
    }
    work->f890 = 6000;
    if (GCL_GetOption('l')) {
        work->f890 = parse_int(parse_next());
    }
    work->f892 = 512;
    if (GCL_GetOption('r')) {
        work->f892 = parse_int(parse_next());
    }
    snake_pitch_min = -1023;
    snake_pitch_max = 1023;
    if (GCL_GetOption('t')) {
        snake_pitch_min = parse_int(parse_next());
        snake_pitch_max = parse_int(parse_next());
    }
    work->fA6C = -1;
    if (GCL_GetOption('e')) {
        work->fA6C = parse_int(parse_next());
    }
    if (work->fA22 == 3) {
        work->fA22 = 2;
        snake_status_set(66);
        work->body.head.objs->flags |= 0x80;
        snake_crawlspace_on(work);
        snake_set_state(work, snake_state_crawlspace_lie);
        camera_cam.mode = 2;
        action = snake_stance_action(work, 2);
    } else {
        action = snake_start_action(work);
    }
    GM_ConfigObjectAction(&work->body.head, action, 0, 0);
    object_act_motion(&work->body.head);
    work->pad = pads;
    work->ctrl.height = work->f798 = work->body.head.height;
    size.vx = 300;
    size.vy = 650;
    size.vz = 300;
    ps = &size;
    t = target_alloc();
    work->body_target = t;
    if (!t) {
        assertion_failed("snake.c", 551);
    }
    target_set(t, 159, 1, ps);
    target_set_weapon(t, 1, -1, var_link[11], 0, &zero_vector);
    target_set_attack(t, 0, 0, &work->f8F0, &work->f8F8);
    GM_MoveTarget(t, &work->ctrl.pos);
    work->life = var_link[11];
    // f94C: the two buffers' copies of a 48x12 image at (255, 164), texture 0xB05C.
    tex = text_get(0xB05C);
    if (!tex) {
        assertion_failed("snake.c", 572);
    }
    u = tex->u;
    v = tex->v;
    for (i = 0, pk = work->f94C; i < 2; i++, pk++) {
        setlen(pk, 9);
        setcode(pk, 0x2E);
        setRGB0(pk, 128, 128, 128);
        pk->x0 = 255;
        pk->y0 = 164;
        pk->x1 = 303;
        pk->y1 = 164;
        pk->x2 = 255;
        pk->y2 = 176;
        pk->x3 = 303;
        pk->y3 = 176;
        pk->u0 = u;
        pk->v0 = v;
        pk->u1 = u + 48;
        pk->v1 = v;
        pk->u2 = u;
        pk->v2 = v + 12;
        pk->u3 = u + 48;
        pk->v3 = v + 12;
        pk->tpage = tex->tpage;
        pk->clut = tex->clut;
    }
    ind.vx = 0;
    ind.vy = 6;
    ind.vz = 12;
    ind.pad = 15;
    work->shadow = NewHumanShadow2(ctrl, &body->head, ind, &work->shadow_visible);
    if (!work->shadow) {
        assertion_failed("snake.c", 635);
    }
    // Reset for the new player; most of these belong to the weapons' code (0x8006B-0x8006E).
    player_shadow_off = 0;
    snake_place_rec = 0;
    {
        int n;

        for (n = 15; n >= 0; n--) {
            tenage_ctrls[n] = 0;
        }
    }
    tenage_set_off = 0;
    tenage_count = 0;
    {
        int n;

        for (list = (snake_list16 *)bakudan_list, n = 0; n < 16; n++, list++) {
            list->f0 = 6;
            list->f4 = 0;
        }
    }
    bakudan_set_off = 0;
    bakudan_count = 0;
    {
        int n;

        for (list = (snake_list16 *)jirai_list, n = 0; n < 8; n++, list++) {
            list->f0 = 5;
            list->f4 = 0;
        }
    }
    jirai_firing = 0;
    jirai_set_off = 0;
    jirai_count = 0;
    rmissile.guided = 0;
    rmissile.on = 0;
    rmissile.lose = 0;
    sgtrect3_target = 0;
    {
        int n;

        for (n = 63, p = &snake_names_used[63]; n >= 0; n--) {
            *p-- = 0;
        }
    }
    tabako_smoke = 0;
    snake_slide_wall = 0;
    if (model == 30355) {
        snake_flags_set(work, 0x10000000);
    }
    return 0;
}

void *snake_actor_new(int name, int map, unsigned char *args, int x)
{
    snake_work *work;

    work = (snake_work *)actor_new(5, sizeof(snake_work));
    if (!work) {
        return 0;
    }
    actor_set_routines(&work->head, (actor_routine)snake_actor_act, (actor_routine)snake_actor_die, "snake.c");
    if (snake_init(work, name, map) < 0) {
        GV_DestroyActor(&work->head);
        return 0;
    }
    snake_actor = work;
    return &work->head;
}

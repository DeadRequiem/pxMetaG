// The player in d18a and s18a: an older, smaller Snake actor (as snake.c), its states in snake18st.c. Named
// "Snake" in katakana it is player 1 on the first pad, with model 'm' or "sne_nude"; else player 2, "ippanhei".
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "prim.h"
#include "chanl.h"
#include "control.h"
#include "hzd.h"
#include "object.h"
#include "motion.h"
#include "target.h"
#include "pad.h"
#include "light.h"
#include "geom.h"
#include "camera.h"
#include "gamed.h"
#include "gcl.h"
#include "util.h"
#include "snake.h"
#include "shadow.h"
#include "snake18.h"

extern gm_object *player_object;
extern SVECTOR zero_vector;
extern int gamed_player_zone;
extern SVECTOR gamed_player_pos;
extern short gamed_weapon_changed;
// In each stage's data:
extern char snake18_first_text[];       // "first\n"
extern char snake18_second_text[];      // "second\n"
extern short snake18_stance_y[];        // 750, 250, 250: kept this far above the floor, by stance
extern unsigned char snake18_texture[]; // "lsight"
extern snake_actions snake18_actions[]; // by weapon
extern SVECTOR snake18_size;            // 300, 750, 300
extern unsigned char snake18_name[];    // "Snake" in katakana
extern unsigned char snake18_model[];   // "sne_nude"
extern unsigned char snake18_model2[];  // "ippanhei"
extern unsigned char snake18_motion[];  // "sne_18vs", among the strings before this file's
extern unsigned char snake18_motion_b[];        // the same string (open-items.md)
extern char snake18_file[];             // "snake18.c"

int GM_ConfigMotionControl(gm_object *obj, motion_ctrl *m, int name, motion_joint *a_joints, motion_joint *b_joints,
                           control *ctrl, SVECTOR *rots);
int GM_PushTarget(target *self);

// Select with button 0x20 (while 0x40 is held) toggles gamed_flags bit 0x8000000.
// Not built: kept as assembly until it matches (open-items.md).
void snake18_act(snake18_work *work)
{
    target *t;
    SVECTOR pos;
    int life;
    dg_obj *objs;

    if ((work->pad->status & 0x40) && (work->pad->press & 0x20)) {
        if (gamed_flags & 0x8000000) {
            printf(snake18_first_text);
            gamed_flags &= ~0x8000000;
        } else {
            printf(snake18_second_text);
            gamed_flags |= 0x8000000;
        }
    }
    work->pad = pads;
    snake18ut_stick_check(work);
    t = work->body_target;
    if (t->damaged & 8) {
        vec_add(&t->push, &work->ctrl.step, &work->ctrl.step);
        t->damaged &= ~8;
        t->push = zero_vector;
    }
    work->ctrl.fixed_y = snake18_stance_y[work->stance] + work->ctrl.floor;
    object_act_motion(&work->body.head);
    GM_ActControl(&work->ctrl);
    if (gamed_flags & 4) {
        work->ctrl.pos.vy = work->body.head.height + work->ctrl.floor;
        geom_place(&work->ctrl.pos, &work->ctrl.rot);
    }
    object_place(&work->body.head);
    DG_GetLightMatrix2(&work->ctrl.pos, work->light);
    GM_MoveTarget(work->body_target, &work->ctrl.pos);
    if (work->flags & 0x800) {
        camera_subject.v.eye = work->ctrl.pos;
    } else {
        objs = work->body.head.objs;
        camera_subject.v.eye.vx = objs->parts[6].world.t[0];
        camera_subject.v.eye.vy = objs->parts[6].world.t[1];
        camera_subject.v.eye.vz = objs->parts[6].world.t[2];
    }
    camera_subject.rot2 = work->ctrl.rot;
    camera_subject.rot2.vy &= 0xFFF;
    gamed_player_pos = work->ctrl.pos;
    pos = work->ctrl.pos;
    pos.vy = work->ctrl.floor;
    work->zone = zone_locate(work->ctrl.map->hzd, &pos, work->zone);
    gamed_player_zone = work->zone;
    life = work->body_target->life + (var_link[11] - work->life);
    if (life > var_link[12]) {
        life = var_link[12];
    }
    var_link[11] = work->life = work->body_target->life = life;
    if (var_link[11] < 0) {
        var_link[11] = 0;
    }
    snake18st_frame(work);
    {
        target *bt;

        bt = work->body_target;
        bt->hit_push = work->ctrl.step;
        GM_PushTarget(bt);
    }
}

// The stance is kept in var_link[16] for the next player made.
void snake18_die(snake18_work *work)
{
    dg_prim *prim;

    actor_destroy_listed(work->shadow);
    control_free(&work->ctrl);
    GM_FreeObject(&work->body.head);
    GM_FreeTarget(work->body_target);
    prim = work->prim;
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
    D_800B7534.f20 = work->stance;
    if (gamed_player_control == &work->ctrl) {
        gamed_player_control = 0;
    }
    if (player_object == &work->body.head) {
        player_object = 0;
    }
}

static __inline__ dg_prim *snake18_get_prim(int flags, int n, int chanl, SVECTOR *v, void *extra)
{
    dg_prim *prim;

    prim = prim_make(flags, n, chanl, v, extra);
    if (prim) {
        chanl_queue_prim(prim);
        prim->groups = GM_CurrentMap;
    }
    return prim;
}

// Two "lsight" squares under it, as snake.c's.
int snake18_make_prim(snake18_work *work)
{
    dg_prim *prim;
    dg_texture *tex;
    POLY_GT4 *pk;
    int i;
    int j;
    SVECTOR *v;

    v = work->prim_verts;
    prim = snake18_get_prim(22, 2, 0, v, 0);
    if (!prim) {
        return -1;
    }
    tex = text_get(name_code(snake18_texture));
    work->tex = tex;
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
    work->prim = prim;
    return 0;
}

static __inline__ void snake18_set_state(snake18_work *work, void *state)
{
    work->state = state;
    work->state_time = 0;
    work->f912 = 0;
    work->f910 = 0;
    work->ctrl.turn.vz = 0;
    work->ctrl.turn.vx = 0;
}

// The first state, by the item, gamed_flags & 2 (a crawlspace) and the stance left in var_link[16] (3: into a
// crawlspace, lying).
void snake18_start_state(snake18_work *work)
{
    work->stance = D_800B7534.f20;
    if ((unsigned int)(work->item - 2) < 3) {
        snake18_set_state(work, snake18st_box);
    } else if (gamed_flags & 2) {
        snake18ut_crawlspace_on(work);
        snake18_set_state(work, snake18st_crawlspace_lie);
    } else {
        switch (work->stance) {
        case 1:
            snake18_set_state(work, snake18ut_crouch);
            break;
        case 2:
            snake18_set_state(work, snake18ut_lie);
            break;
        case 3:
            work->stance = 2;
            gamed_flags |= 0x42;
            snake18ut_crawlspace_on(work);
            snake18_set_state(work, snake18st_crawlspace_lie);
            break;
        default:
            snake18_set_state(work, snake18ut_stand);
            break;
        }
    }
}

int snake18_setup(snake18_work *work)
{
    unsigned char *opt;

    work->zone = -1;
    work->flags = 0;
    work->weapon_actor = 0;
    work->press_state = 0;
    work->f85C = 0;
    work->weapon = -1;
    work->weapon_kind = 0;
    gamed_weapon_changed = 1;
    // No argument here in the original: work is still in a0 (open-items.md).
    ((void (*)())snake18ut_weapon_change)();
    work->item_actor = 0;
    work->item = -1;
    work->item_kind = 0;
    snake18ut_item_change(work);
    if (snake18_make_prim(work) < 0) {
        return -1;
    }
    work->actions = &snake18_actions[D_800B7534.weapon];
    work->state_time = 0;
    work->unique_time = 0;
    work->unique_state = 0;
    work->routine = 0;
    work->look = 0;
    work->body_wait = 0;
    work->hit_time = 0;
    work->f8FD = 0;
    work->f900 = 450;
    work->f912 = 0;
    work->f910 = 0;
    work->f924 = 0;
    work->f914 = zero_vector;
    work->f91C = work->ctrl.pos;
    work->f934 = 0;
    work->sneeze_time = 0;
    work->f92E = 0;
    work->f90C = 0;
    work->f90D = 0;
    work->f90E = 0;
    opt = GCL_GetOption('o');
    if (opt) {
        work->act_motion = parse_int(opt);
    } else {
        work->act_motion = 0;
    }
    snake18_start_state(work);
    GM_ConfigObjectAction(&work->body.head, snake18ut_stance_action(work, work->stance), 0, 0);
    return 0;
}

int snake18_setup2(snake18_work *work)
{
    snake18ut_view_reset(work);
    return 0;
}

int snake18_init_target(snake18_work *work)
{
    target *t;

    t = target_alloc();
    work->body_target = t;
    if (!t) {
        return -1;
    }
    target_set(t, 159, work->player, &snake18_size);
    target_set_weapon(t, 1, -1, var_link[11], 0, &zero_vector);
    target_set_attack(t, 0, 0, &work->f840, &work->f848);
    return 0;
}

// 'p' and 'd' the place and turn, 'm' player 1's model, 'o' a number.
int snake18_init(snake18_work *work, int name, int map)
{
    control *ctrl;
    gm_object_full *body;
    unsigned char *opt;
    int model;
    SVECTOR parts;
    int one;
    unsigned char *m;

    if (name == name_code(snake18_name)) {
        work->player = 1;
        work->pad = &pads[0];
    } else {
        work->player = 2;
        work->pad = &pads[1];
    }
    ctrl = &work->ctrl;
    if (InitControl(ctrl, name, map) < 0) {
        return -1;
    }
    opt = GCL_GetOption('p');
    GM_ConfigControlString(ctrl, opt, GCL_GetOption('d'));
    GM_ConfigControlHazard(ctrl, snake18_stance_y[0], 450, 450);
    one = 1;
    ctrl->wall_mask = one;
    GM_ConfigControlAttribute(ctrl, 1);
    GM_ConfigControlTrapCheck(ctrl);
    body = &work->body;
    if (work->player == one) {
        m = GCL_GetOption('m');
        model = m ? parse_int(m) : name_code(snake18_model);
    } else {
        model = name_code(snake18_model2);
    }
    GM_InitObject(body, model, 813, name_code(snake18_motion));
    GM_ConfigObjectJoint(&body->head);
    GM_ConfigMotionControl(&body->head, &work->m, name_code(snake18_motion_b), work->a_joints, work->b_joints,
                           &work->ctrl, work->rots);
    GM_ConfigObjectLight(&body->head, work->light);
    if (snake18_setup2(work) < 0) {
        return -1;
    }
    if (snake18_setup(work) < 0) {
        return -1;
    }
    if (snake18_init_target(work) < 0) {
        return -1;
    }
    gamed_player_control = ctrl;
    player_object = &body->head;
    parts.vx = 0;
    parts.vy = 6;
    parts.vz = 12;
    parts.pad = 15;
    work->shadow = NewHumanShadow2(ctrl, &body->head, parts, &work->shadow_visible);
    if (!work->shadow) {
        return -1;
    }
    return 0;
}

void *snake18_new(int name, int map)
{
    snake18_work *work;

    work = actor_new(4, sizeof(snake18_work));
    if (!work) {
        return 0;
    }
    actor_set_routines(&work->head, (actor_routine)snake18_act, (actor_routine)snake18_die, snake18_file);
    if (snake18_init(work, name, map) < 0) {
        GV_DestroyActor(&work->head);
        return 0;
    }
    return work;
}

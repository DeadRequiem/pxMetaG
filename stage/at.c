// The ArmsTech president ("BAKER" on his bar; model ats_noc, motion shacho): hit, he bleeds and loses life by the
// hit's kind; at none he dies, and while the player lives that ends the game. Unhit, he stirs every 60 frames.
#include "sdk.h"
#include "actor.h"
#include "control.h"
#include "object.h"
#include "motion.h"
#include "target.h"
#include "geom.h"
#include "light.h"
#include "blood.h"
#include "sound.h"
#include "gcl.h"
#include "menuman.h"
#include "approach.h"
#include "util.h"

typedef struct {
    actor head;
    gm_object_full body;
    control ctrl;
    motion_ctrl m;
    motion_joint a_joints[16];
    motion_joint b_joints[16];
    SVECTOR rots[15];
    MATRIX light[2];
    target *target;
    int proc;                           // 'e': run at the game's end, -1 none
    int bar;                            // 'l': the bar shown
    menu_bar look;
    int shown;                          // the bar's drawn value, moving to now
    int now;                            // life x 1024 / scale
    int state;                          // 0 still, 1 stirring, 2 hit, 3 dying, 4 dead
    int timer;
    int f730;                           // set 0, not read here
    int map;
    int life;                           // 'h' second value (192): the target's life and the bar's length
    int scale;                          // 'h' first value (1024)
    int stir;                           // 'u' (1): stir every 60 frames
} at_work;

extern SVECTOR zero_vector;
extern int gamed_over_state;            // gamed.c's
void gamed_game_over(void);             // gamed.c's
int GM_ConfigMotionControl(gm_object *obj, motion_ctrl *m, int name, motion_joint *a_joints, motion_joint *b_joints,
                           control *ctrl, SVECTOR *rots);
// In each stage's data:
extern SVECTOR at_blood_offset;         // 0, 0, 100
extern SVECTOR at_blood_turn;           // -1024, 0, 0
extern SVECTOR at_size;                 // 400, 900, 400
extern char at_bar_name[];              // "BAKER"
extern char at_game_over[];             // "GameOver!" and a new line
extern char at_game_over_timer[];       // "GameOverTimer = %d" and a new line
extern unsigned char at_model[];        // "ats_noc"
extern unsigned char at_motion[];       // "shacho"
extern char at_file[];                  // "at.c"

// Blood (of a mode) at 100 along a body part's z axis, turned a quarter round its x axis.
void at_blood(at_work *work, int part, int mode)
{
    MATRIX m;

    geom_set_matrix(&work->body.head.objs->parts[part].world);
    geom_move(&at_blood_offset);
    geom_turn(&at_blood_turn);
    ReadRotMatrix(&m);
    blood_new(&m, mode);
}

// A hit while still or stirring: blood from part 2; life lost by the hit's kind (2 all, 3 10, 4 20); then hit
// (action 2) or, at none, dying (action 3), with their sounds.
void at_hit(at_work *work)
{
    target *t;
    int life;

    t = work->target;
    if (t->damaged & 4) {
        t->damaged &= ~4;
        if (work->state == 0 || work->state == 1) {
            at_blood(work, 2, 0);
            switch (t->hit_kind) {
            case 1:
                break;
            case 2:
                t->life = 0;
                break;
            case 3:
                t->life -= 10;
                break;
            case 4:
                t->life -= 20;
                break;
            }
            life = t->life;
            if (life < 0) {
                life = 0;
            }
            work->now = (life << 10) / work->scale;
            if (life <= 0) {
                work->state = 3;
                work->timer = 0;
                GM_ConfigObjectAction(&work->body.head, 3, 0, 0);
                sound_play_with(0, 47, 129);
            } else {
                work->state = 2;
                work->timer = 0;
                GM_ConfigObjectAction(&work->body.head, 2, 0, 0);
                sound_play_with(0, 47, 128);
                sound_play_with(0, 63, 139);
            }
        }
    }
}

void at_act(at_work *work)
{
    DG_GetLightMatrix2(&work->ctrl.pos, work->light);
    GM_CurrentMap = work->map;
    geom_set_matrix(&work->body.head.objs->world);
    object_act(&work->body.head);
    at_hit(work);
    work->target->taken = 0;
    switch (work->state) {
    case 0:
        if (++work->timer >= 60) {
            work->timer = 0;
            if (work->stir) {
                sound_play_at(&work->ctrl.pos, 141);
                work->state = 1;
                GM_ConfigObjectAction(&work->body.head, 1, 0, 0);
            }
        }
        break;
    case 1:
        if (work->body.head.action_state) {
            work->state = 0;
            GM_ConfigObjectAction(&work->body.head, 0, 0, 0);
        }
        break;
    case 2:
        if (++work->timer >= 20) {
            work->timer = 0;
            work->state = 0;
            GM_ConfigObjectAction(&work->body.head, 0, 0, 0);
        }
        break;
    case 3:
        if (work->body.head.action_state) {
            work->state = 4;
            GM_ConfigObjectAction(&work->body.head, 4, 0, 0);
            if (var_link[11] > 0) {
                printf(at_game_over);
                GCL_ExecProc(work->proc, 0);
                gamed_over_state = 0;
                gamed_game_over();
            }
        }
        break;
    case 4:
        break;
    }
    if (work->bar) {
        menu_bar_below(40, work->shown, work->now, work->life, &work->look);
        work->shown = approach_step(work->shown, work->now, 4);
    }
    printf(at_game_over_timer, gamed_over_state);
}

void at_die(at_work *work)
{
    GM_FreeObject(&work->body.head);
}

int at_target(at_work *work)
{
    target *t;

    t = target_alloc();
    work->target = t;
    if (!t) {
        return -1;
    }
    target_set(t, 20, 2, &at_size);
    target_set_weapon(t, 1, -1, 128, 0, &zero_vector);
    GM_MoveTarget(t, &work->ctrl.pos);
    return 0;
}

int at_init(at_work *work, int name, int map)
{
    control *ctrl;
    gm_object_full *obj;
    unsigned char *pos;
    unsigned char *rot;

    ctrl = &work->ctrl;
    GM_CurrentMap = map;
    work->state = 0;
    if (InitControl(ctrl, name, map) < 0) {
        return -1;
    }
    work->map = map;
    pos = GCL_GetOption('p');
    rot = GCL_GetOption('d');
    GM_ConfigControlString(ctrl, pos, rot);
    GM_ConfigControlHazard(ctrl, ctrl->pos.vy, -2, -2);
    obj = &work->body;
    GM_InitObject(obj, name_code(at_model), 813, name_code(at_motion));
    GM_ConfigObjectJoint(&obj->head);
    GM_ConfigMotionControl(&obj->head, &work->m, name_code(at_motion), work->a_joints, work->b_joints, ctrl,
                           work->rots);
    GM_ConfigObjectLight(&obj->head, work->light);
    GM_ConfigObjectAction(&obj->head, 0, 0, 0);
    geom_place(&ctrl->pos, &ctrl->rot);
    ReadRotMatrix(&work->body.head.objs->world);
    if (at_target(work) < 0) {
        return -1;
    }
    if (GCL_GetOption('h')) {
        work->scale = parse_int(parse_next());
        work->life = parse_int(parse_next());
    } else {
        work->life = 192;
        work->scale = 1024;
    }
    work->now = (work->life << 10) / work->scale;
    work->shown = (work->life << 10) / work->scale;
    work->look.name = at_bar_name;
    work->look.left[0] = 31;
    work->look.left[1] = 191;
    work->look.left[2] = 95;
    work->look.right[0] = 31;
    work->look.right[1] = 191;
    work->look.right[2] = 95;
    work->look.thin = 1;
    if (GCL_GetOption('l')) {
        work->bar = parse_int(parse_next());
    }
    work->f730 = 0;
    work->timer = 0;
    work->target->life = work->life;
    if (GCL_GetOption('u')) {
        work->stir = parse_int(parse_next());
    } else {
        work->stir = 1;
    }
    if (GCL_GetOption('e')) {
        work->proc = parse_int(parse_next());
    } else {
        work->proc = -1;
    }
    return 0;
}

void *at_new(int name, int map)
{
    at_work *work;

    work = actor_new(5, sizeof(at_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)at_act, (actor_routine)at_die, at_file);
        if (at_init(work, name, map) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}

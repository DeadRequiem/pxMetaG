// The doll's think code (doll.c's figure): the player's direction and distance, its states (standing, walking its
// route, an ordered action, facing the player), its mouth, head and smoke.
#include "sdk.h"
#include "actor.h"
#include "control.h"
#include "object.h"
#include "motion.h"
#include "sound.h"
#include "util.h"
#include "gvd.h"
#include "smokefx.h"
#include "doll.h"

extern SVECTOR gamed_player_pos;
extern SVECTOR zero_vector;
extern gm_object *player_object;
// In each stage's data:
extern short dollthnk_actions[15];      // the body's action for each of the doll's: 0 standing, 1 walking, 2 to 14 the
                                        // orders'

void talk_mouth(int name, SVECTOR *rot);

void dollthnk_stand(doll_work *work, int time);
void dollthnk_walk(doll_work *work, int time);
void dollthnk_act(doll_work *work, int time);
void dollthnk_face(doll_work *work, int time);
void dollthnk_turn(doll_work *work, int time);

static __inline__ void dollthnk_set(doll_work *work, doll_state state)
{
    work->state = state;
    work->state_time = 0;
    work->ctrl.turn.vz = 0;
    work->ctrl.turn.vx = 0;
}

static __inline__ void dollthnk_sounds(doll_work *work)
{
    doll_se *se;
    int i;

    se = &work->se[work->action];
    for (i = 0; i < se->n; i++) {
        if (se->items[i].frame == work->m.a.frame) {
            if (work->sounds_on) {
                sound_play_kind(&work->ctrl.pos, se->items[i].se, se->items[i].mode);
            }
            if (se->items[i].foot) {
                work->foot = se->items[i].foot;
            }
        }
    }
}

// 1 if it has orders, then doing them.
int dollthnk_orders(doll_work *work)
{
    if (work->orders & 0x1FFF) {
        dollthnk_set(work, dollthnk_act);
        return 1;
    }
    return 0;
}

// Its head and chest tilted up or down towards the player's head.
void dollthnk_look(doll_work *work)
{
    int a;

    a = (ratan2(work->player_dist, player_object->objs->parts[6].world.t[1] -
                                       work->body.head.objs->parts[6].world.t[1]) &
         0xFFF) -
        1024;
    work->adjust[2].vx = a;
    work->adjust[6].vx = a;
    if (a < 0) {
        work->adjust[7].vx = a * 3;
    } else {
        work->adjust[7].vx = a * 3 / 2;
    }
}

void dollthnk_hook(doll_work *work)
{
}

void dollthnk_mouth(doll_work *work)
{
    talk_mouth(work->ctrl.name, &work->adjust[work->head_part]);
}

void dollthnk_stand(doll_work *work, int time)
{
    if (time == 0) {
        work->action = 0;
        GM_ConfigObjectAction(&work->body.head, dollthnk_actions[0], 0, 4);
    }
    if (dollthnk_orders(work)) {
        if (work->dir >= 0) {
            work->ctrl.turn.vy = work->dir;
        }
        return;
    }
    if (work->dir >= 0) {
        dollthnk_set(work, dollthnk_walk);
        work->ctrl.turn.vy = work->dir;
    }
    work->ctrl.step = zero_vector;
}

void dollthnk_walk(doll_work *work, int time)
{
    control *ctrl;
    int dir;

    dir = work->dir;
    ctrl = &work->ctrl;
    if (time == 0) {
        if (work->alt_walk_on == 0) {
            work->action = 1;
            GM_ConfigObjectAction(&work->body.head, dollthnk_actions[1], 0, 4);
        } else if (work->alt_walk < 0) {
            work->action = 1;
            GM_ConfigObjectAction(&work->body.head, dollthnk_actions[1], 0, 4);
        } else {
            work->action = work->alt_walk + 1;
            GM_ConfigObjectAction(&work->body.head, dollthnk_actions[work->action], 0, 4);
        }
    }
    if (work->action == 1) {
        if (work->alt_walk_on != 0) {
            work->action = work->alt_walk + 1;
            GM_ConfigObjectAction(&work->body.head, dollthnk_actions[work->action], 0, 4);
        }
    } else if (work->alt_walk_on == 0) {
        work->action = 1;
        GM_ConfigObjectAction(&work->body.head, dollthnk_actions[1], 0, 4);
    }
    if (dir < 0) {
        dollthnk_set(work, dollthnk_stand);
        return;
    }
    ctrl->turn.vy = dir;
    dollthnk_sounds(work);
}

// The action for the lowest order bit set: bit 0 action 2, up to bit 12 action 14; -1 none.
int dollthnk_order_action(int orders)
{
    if (orders & 1) {
        return 2;
    }
    if (orders & 2) {
        return 3;
    }
    if (orders & 4) {
        return 4;
    }
    if (orders & 8) {
        return 5;
    }
    if (orders & 0x10) {
        return 6;
    }
    if (orders & 0x20) {
        return 7;
    }
    if (orders & 0x40) {
        return 8;
    }
    if (orders & 0x80) {
        return 9;
    }
    if (orders & 0x100) {
        return 10;
    }
    if (orders & 0x200) {
        return 11;
    }
    if (orders & 0x400) {
        return 12;
    }
    if (orders & 0x800) {
        return 13;
    }
    if (orders & 0x1000) {
        return 14;
    }
    return -1;
}

void dollthnk_act(doll_work *work, int time)
{
    int orders;
    int n;

    orders = work->orders;
    n = dollthnk_order_action(orders);
    if (n > 0 && n != work->action) {
        work->action = n;
        GM_ConfigObjectAction(&work->body.head, dollthnk_actions[n], 0, 4);
    }
    if (!(orders & 0x1FFF)) {
        work->action = 0;
        GM_ConfigObjectAction(&work->body.head, dollthnk_actions[0], 0, 4);
        dollthnk_set(work, dollthnk_stand);
    }
    if (work->body.head.action_state) {
        work->action_done = 1;
        return;
    }
    dollthnk_sounds(work);
}

void dollthnk_face(doll_work *work, int time)
{
    int orders;

    orders = work->orders;
    if (time == 0) {
        work->action = 0;
        GM_ConfigObjectAction(&work->body.head, dollthnk_actions[0], 0, 4);
    }
    dollthnk_look(work);
    if (!(orders & 1)) {
        dollthnk_set(work, dollthnk_stand);
    } else if (orders & 2) {
        dollthnk_set(work, dollthnk_turn);
    } else {
        work->ctrl.turn.vy = work->player_dir;
    }
}

void dollthnk_turn(doll_work *work, int time)
{
    if (time == 0) {
        work->action = 0;
        GM_ConfigObjectAction(&work->body.head, dollthnk_actions[0], 0, 4);
        dollthnk_hook(work);
    }
    dollthnk_look(work);
    dollthnk_set(work, dollthnk_face);
    work->ctrl.turn.vy = work->player_dir;
}

void dollthnk_run(doll_work *work)
{
    control *ctrl;
    gm_object *body;
    doll_state state;
    int time;

    ctrl = &work->ctrl;
    body = &work->body.head;
    state = work->state;
    time = work->state_time;
    work->action_done = 0;
    work->foot = 0;
    work->state_time = time + 1;
    if (!state) {
        state = dollthnk_stand;
        work->state = state;
    }
    state(work, time);
    dollthnk_mouth(work);
    if (work->smoke && gv_frame_count % 64 == work->smoke * 16) {
        smoke_drift(&work->body.head.objs->parts[work->head_part].world);
    }
    ctrl->height = body->height;
    ctrl->radius = -1;
    if (work->fall < 0 && ctrl->level_hit) {
        work->fall = 0;
    }
    work->fall -= 16;
    ctrl->step.vy = work->fall;
}

// Ordered: doing its orders.
void dollthnk_order(doll_work *work)
{
    dollthnk_set(work, dollthnk_act);
}

void dollthnk_player(doll_work *work)
{
    SVECTOR d;

    vec_sub(&gamed_player_pos, &work->ctrl.pos, &d);
    d.vy = 0;
    work->player_dir = vec_dir(&d);
    work->player_dist = vec_length(&d);
}

void dollthnk_think(doll_work *work)
{
    dollthnk_player(work);
    dollroute_think(work);
    dollthnk_run(work);
}

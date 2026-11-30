// A placed C4 charge (0x8006C558-0x8006CB0C): set down, or stuck to a target and moving with it; the trigger sets
// every charge off. Up to 16, listed with what each is on.

#include "sdk.h"
#include "actor.h"
#include "control.h"
#include "object.h"
#include "dg.h"
#include "geom.h"
#include "light.h"
#include "matrix.h"
#include "trapcmd.h"
#include "gamed.h"
#include "gcl.h"
#include "gvd.h"
#include "pad.h"
#include "sound.h"
#include "target.h"
#include "bakudan.h"
#include "blast.h"

int bakudan_count = 0;
int bakudan_fired_frame = 0;            // the frame the trigger last went; once a frame for all of them
int bakudan_set_off = 0;
SVECTOR bakudan_turn = {3072, 0, 0, 0};

extern int GM_GameStatus;               // gamed.c's
extern int map_shown;
extern unsigned short item_kinds[];     // each item's kind bits
extern SVECTOR gamed_player_pos;

int snake_name_take(void);
void snake_name_free(int i);

// The trigger (the pad's 0x20, once a frame, with the charges' maps shown and the item in hand without kind bit 2)
// or bakudan_set_off sets it off: 3 frames later the blast. A stuck one follows its matrix, and goes with its target's
// c4.
void bakudan_act(bakudan_work *work)
{
    MATRIX m;
    MATRIX *on;
    pad_state *pad;
    target *t;
    control *ctrl;

    if (GM_GameStatus < 0) {
        GV_DestroyActor(&work->head);
        return;
    }
    pad = &pads[0];
    ctrl = &work->ctrl;
    if (gamed_flags & 0x8000000) {
        pad = &pads[1];
    }
    work->pad = pad;
    GM_ActControl(ctrl);
    on = work->on;
    if (on) {
        geom_turn(&bakudan_turn);
        t = bakudan_list[work->slot].on;
        work->map = t->map;
        if (!t->c4) {
            GV_DestroyActor(&work->head);
            return;
        }
    }
    GM_CurrentMap = work->map;
    object_act(&work->obj);
    light_get_matrix(&ctrl->pos, work->light);
    if (((work->pad->press & 0x20) && bakudan_fired_frame != gv_frame_count && (GM_CurrentMap & map_shown) &&
         !(GM_GameStatus & 0x10000000) && !(gamed_flags & 0x20000000) && !(item_kinds[D_800B7534.item] & 2)) ||
        bakudan_set_off) {
        work->fired = 1;
        if (work->pad->press & 0x20) {
            sound_play_kind(&gamed_player_pos, 50, 1);
        }
        bakudan_fired_frame = gv_frame_count;
    }
    if (work->fired) {
        work->frames++;
    }
    if (work->frames >= 3) {
        ReadRotMatrix(&m);
        blast_new(&m, blast_settings[1]);
        trap_check_list_any(work->ctrl.map->hzd, &work->ctrl.event);
        GV_DestroyActor(&work->head);
        return;
    }
    if (on) {
        geom_set_matrix(on);
        geom_transform(work->off, &ctrl->pos, 1);
        matrix_angles_yxz(on, &ctrl->rot);
    }
}

void bakudan_die(bakudan_work *work)
{
    control_free(&work->ctrl);
    snake_name_free(work->ctrl.name);
    GM_FreeObject(&work->obj);
    if (work->slot >= 0) {
        bakudan_list[work->slot].work = 0;
        bakudan_count--;
    }
}

// The first free place of bakudan_list's 16, or -1.
int bakudan_free_slot(void)
{
    int i;

    for (i = 0; i < 16; i++) {
        if (!bakudan_list[i].work) {
            return i;
        }
    }
    return -1;
}

// A control at the matrix given; stuck to it (at off) when stick is 1; the model 0xF83D drawn 200 nearer; a place
// in bakudan_list with what it is on.
int bakudan_init(bakudan_work *work, MATRIX *m, SVECTOR *off, int stick, target *t)
{
    bakudan_entry *e;
    control *ctrl;
    int slot;

    work->map = GM_CurrentMap = map_shown;
    ctrl = &work->ctrl;
    if (InitControl(ctrl, snake_name_take(), 0) < 0) {
        return -1;
    }
    GM_ConfigControlHazard(ctrl, 0, 0, 0);
    GM_ConfigControlMatrix(ctrl, m);
    if (stick == 1) {
        work->on = m;
        work->off = off;
    } else {
        work->on = 0;
    }
    object_init(&work->obj, 0xF83D, 109, 0);
    if (!work->obj.objs) {
        return -1;
    }
    work->obj.objs->world = *m;
    GM_ConfigObjectLight(&work->obj, work->light);
    work->obj.objs->parts[0].ot_offset = 200;
    slot = bakudan_free_slot();
    work->slot = slot;
    if (slot < 0) {
        return -1;
    }
    e = &bakudan_list[slot];
    e->work = work;
    e->ctrl = ctrl;
    e->on = t;
    bakudan_count++;
    return 0;
}

// Level 6; none while 16 are placed. Made by bomb_act (set down) and the player's state snake_state_c4_target (stuck to
// a target, its c4).
void *bakudan_new(MATRIX *m, SVECTOR *off, int stick, int unused, target *t)
{
    bakudan_work *work;

    if (bakudan_count == 16) {
        return 0;
    }
    work = actor_new(6, sizeof(bakudan_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)bakudan_act, (actor_routine)bakudan_die, "bakudan.c");
        if (bakudan_init(work, m, off, stick, t) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        work->frames = 0;
        work->fired = 0;
    }
    return work;
}

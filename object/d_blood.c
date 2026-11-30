// The ketchup (0x80075054-0x80075288): item 9's actor. Used lying down where the scripts' events name 'ketchup', it
// makes the pool (d_bloodr.c) and is used up 100 frames later.

#include "sdk.h"
#include "actor.h"
#include "control.h"
#include "object.h"
#include "gamed.h"
#include "gcl.h"
#include "pad.h"
#include "sound.h"
#include "d_bloodr.h"

typedef struct {
    actor head;
    int time;                           // frames from use to used up
    int state;                          // 0 held, 1 used, 2 used up
    int count;                          // frames since use
    int unknown_2C[3];
    int map;
} d_blood_work;

extern int GM_GameStatus;               // gamed.c's

void d_blood_die(d_blood_work *work)
{
}

// Whether the player's events include the scripts' name 'ketchup' (0xC09E).
int d_blood_in_area(void)
{
    control *ctrl;
    int n;
    unsigned short *p;

    ctrl = gamed_player_control;
    if (!ctrl) {
        return 0;
    }
    for (n = ctrl->event.n, p = ctrl->event.list; n > 0; n--, p++) {
        if (*p == 0xC09E) {
            return 1;
        }
    }
    return 0;
}

// Button 0x20 while lying down (gamed_flags 0x40, none of 0x20000012): in the area the pool and GM_GameStatus
// 0x10000000, else sound 35. time frames later the item is used up (none equipped, none held), the bit cleared.
void d_blood_act(d_blood_work *work)
{
    switch (work->state) {
    case 0:
        if ((gamed_flags & 0x20000052) == 0x40 && (pads[0].press & 0x20)) {
            if (d_blood_in_area()) {
                sound_play_with(0, 63, 183);
                work->state = 1;
                d_bloodr_new(work->map);
                GM_GameStatus |= 0x10000000;
            } else {
                sound_play_with(0, 63, 35);
            }
        }
        break;
    case 1:
        if (++work->count > work->time) {
            work->state = 2;
            D_800B7534.item = -1;
            var_link[46] = -1;
            GM_GameStatus &= ~0x10000000;
        }
        break;
    case 2:
        break;
    }
}

int d_blood_reset(d_blood_work *work)
{
    work->time = 100;
    work->state = 0;
    return 0;
}

int d_blood_init(d_blood_work *work)
{
    work->map = GM_CurrentMap;
    d_blood_reset(work);
    return 0;
}

// Level 6. Item 9 of the items' table (the control and body are not read).
void *d_blood_new(control *ctrl, gm_object *body)
{
    d_blood_work *work;

    work = actor_new(6, sizeof(d_blood_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)d_blood_act, (actor_routine)d_blood_die, "d_blood.c");
        if (d_blood_init(work) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}

// A thrown grenade (0x8006BC84-0x8006C558): falling and bouncing off floors and walls, then going off by its
// kind; up to 16 at once, listed by their controls. The player's and the guards' grenades are made here.

#include "sdk.h"
#include "actor.h"
#include "control.h"
#include "object.h"
#include "dg.h"
#include "geom.h"
#include "light.h"
#include "matrix.h"
#include "trapcmd.h"
#include "wall.h"
#include "gamed.h"
#include "sound.h"
#include "blast.h"
#include "chafgrnd.h"
#include "stngrnd.h"

typedef struct {
    actor head;
    control ctrl;
    gm_object obj;
    MATRIX light[2];
    int timer;                          // frames before it goes off
    int bounces;
    SVECTOR step;                       // its move a frame
    int kind;                           // as grenade.c's: 0 grenade, 1 stun, 2 chaff, 3 the fourth kind
    short f114;                         // given to the hooks, and to the blast (gamed_blast_arg)
    int f118;                           // a floor's bounce makes a noise; given to the blast
    int f11C;                           // given to the blast
    int slot;                           // its place in tenage_ctrls
} tenage_work;

extern int GM_GameStatus;               // gamed.c's
extern control *tenage_ctrls[16];       // the grenades in flight
extern int tenage_count;
extern int tenage_set_off;              // while 1, every grenade goes off
extern short gamed_blast_arg;                // the blast's (f114 while one goes off)
extern int (*gamed_grenade_hook)(control *ctrl, int timer, short *f114);   // a hook each frame, or 0
extern int (*gamed_bounce_hook)(int wall, control *ctrl, short *f114);    // a hook at a bounce, or 0; not 0 silences it
extern SVECTOR zero_vector;
extern SVECTOR gamed_player_pos;
extern SVECTOR noise_pos;

int snake_name_take(void);
void snake_name_free(int i);

// A noise unless a louder or longer one is on.
static __inline__ void tenage_noise(int level, int frames, SVECTOR *pos)
{
    if (level < gamed_noise_level) {
        return;
    }
    if (level == gamed_noise_level && frames < gamed_noise_frames) {
        return;
    }
    gamed_noise_level = level;
    gamed_noise_frames = frames;
    noise_pos = *pos;
}

// The timer runs down (not while GM_GameStatus has 0xD0000000 or gamed_flags 0x20000000); at 0, or with
// tenage_set_off 1, it goes off by its kind. Else it falls by 16 a frame, and on a floor bounces up an eighth as fast
// (a quarter across, stopped under 5), off a wall reflected at a quarter; the first two bounces sound 43, a floor's
// with a noise of 128.
void tenage_act(tenage_work *work)
{
    MATRIX m;
    SVECTOR n;
    control *ctrl;

    work->ctrl.step = work->step;
    ctrl = &work->ctrl;
    if (gamed_grenade_hook) {
        gamed_grenade_hook(ctrl, work->timer, &work->f114);
    }
    if (work->ctrl.pos.pad || GM_GameStatus < 0) {
        GV_DestroyActor(&work->head);
        return;
    }
    work->step = work->ctrl.step;
    GM_ActControl(ctrl);
    object_act(&work->obj);
    light_get_matrix(&ctrl->pos, work->light);
    if (!(GM_GameStatus & 0xD0000000) && !(gamed_flags & 0x20000000) && work->timer > 0) {
        work->timer--;
    }
    if (work->timer <= 0 || tenage_set_off == 1) {
        ReadRotMatrix(&m);
        gamed_blast_arg = work->f114;
        switch (work->kind) {
        case 1:
            stngrnd_new(&m);
            break;
        case 2:
            chaff_new(&m);
            break;
        case 3:
            blast_new2(&m, blast_settings[6], work->f118, work->f11C);
            break;
        default:
            blast_new2(&m, blast_settings[0], work->f118, work->f11C);
            break;
        }
        trap_check_list_any(work->ctrl.map->hzd, &work->ctrl.event);
        GV_DestroyActor(&work->head);
        gamed_blast_arg = 0;
        return;
    }
    if (ctrl->level_hit && work->step.vy <= 0) {
        work->step.vy = -work->step.vy / 8;
        work->step.vz /= 4;
        work->step.vx /= 4;
        if (work->step.vy < 5) {
            work->step = zero_vector;
        }
        if (++work->bounces < 3) {
            if (!gamed_bounce_hook || !gamed_bounce_hook(0, ctrl, &work->f114)) {
                sound_play_at(&ctrl->pos, 43);
            }
            if (work->f118) {
                tenage_noise(128, 12, &ctrl->pos);
            }
        }
    } else {
        work->step.vy -= 16;
    }
    if (ctrl->touch > 0 && control_touching(ctrl, 300)) {
        wall_normal((short *)ctrl->segs[0], &n);
        matrix_reflect_vector(&n, &work->step, &work->step);
        work->step.vx /= 4;
        work->step.vz /= 4;
        if (++work->bounces < 3) {
            if (!gamed_bounce_hook || !gamed_bounce_hook(1, ctrl, &work->f114)) {
                sound_play_at(&ctrl->pos, 43);
            }
        }
    }
}

void tenage_die(tenage_work *work)
{
    control_free(&work->ctrl);
    snake_name_free(work->ctrl.name);
    GM_FreeObject(&work->obj);
    if (work->slot >= 0) {
        tenage_ctrls[work->slot] = 0;
        tenage_count--;
    }
}

// The first free place in tenage_ctrls, or -1.
int tenage_free_slot(void)
{
    int i;

    for (i = 0; i < 16; i++) {
        if (!tenage_ctrls[i]) {
            return i;
        }
    }
    return -1;
}

// A control of its own (radius 50 with hazard, else none), from the player's place first when player is 1; then
// the place and step given, the model, and a place in tenage_ctrls.
int tenage_init(tenage_work *work, SVECTOR *pos, SVECTOR *step, int kind, int model, int hazard, int player)
{
    control *ctrl;
    int slot;

    ctrl = &work->ctrl;
    if (InitControl(ctrl, snake_name_take(), 0) < 0) {
        return -1;
    }
    if (hazard) {
        GM_ConfigControlHazard(ctrl, 100, 50, 50);
    } else {
        GM_ConfigControlHazard(ctrl, 100, -1, -1);
    }
    ctrl->wall_mask = 4;
    if (player == 1) {
        ctrl->pos = gamed_player_pos;
        GM_ConfigControlTrapCheck(ctrl);
        GM_ActControl(ctrl);
    }
    GM_ConfigControlVector(ctrl, pos, &zero_vector);
    work->step = *step;
    object_init(&work->obj, model, 109, 0);
    if (!work->obj.objs) {
        return -1;
    }
    geom_place(&ctrl->pos, &ctrl->rot);
    geom_read_matrix(&work->obj.objs->world);
    GM_ConfigObjectLight(&work->obj, work->light);
    slot = tenage_free_slot();
    work->slot = slot;
    if (slot < 0) {
        return -1;
    }
    tenage_ctrls[slot] = ctrl;
    ctrl->pos.pad = 0;
    tenage_count++;
    return 0;
}

// Level 5; none while 16 are in flight. The player's (grenade.c's): a noise at a floor's bounce.
void *tenage_new(SVECTOR *pos, SVECTOR *step, int timer, int kind, int model)
{
    tenage_work *work;

    if (tenage_count == 16) {
        return 0;
    }
    work = actor_new(5, sizeof(tenage_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)tenage_act, (actor_routine)tenage_die, "tenage.c");
        if (tenage_init(work, pos, step, kind, model, 1, 1) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        work->timer = timer;
        work->bounces = 0;
        work->kind = kind;
        work->f118 = 1;
        work->f11C = 1;
    }
    return work;
}

// A grenade (kind 0, model 0x3B88). Nothing found calls it.
void *tenage_new_grenade(SVECTOR *pos, SVECTOR *step, int timer)
{
    return tenage_new(pos, step, timer, 0, 0x3B88);
}

// Level 6. The guards' (the stage code's grnad_e.c): no hazard radius, not from the player's place.
void *tenage_new_enemy(SVECTOR *pos, SVECTOR *step, int timer, int kind, int model, int noise, int f11C)
{
    tenage_work *work;

    work = actor_new(6, sizeof(tenage_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)tenage_act, (actor_routine)tenage_die, "tenage.c");
        if (tenage_init(work, pos, step, kind, model, 0, 2) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        work->f118 = noise & 1;
        work->timer = timer;
        work->bounces = 0;
        work->kind = kind;
        work->f11C = f11C & 1;
    }
    return work;
}

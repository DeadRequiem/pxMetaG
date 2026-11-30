// The hand grenades (0x8006859C-0x80068D14): the grenade, the stun and chaff grenades and a fourth kind, held
// while the pin is out (exploding in the hand when the time runs out) and thrown (tenage.c).

#include "sdk.h"
#include "actor.h"
#include "control.h"
#include "object.h"
#include "dg.h"
#include "bound.h"
#include "geom.h"
#include "gamed.h"
#include "gcl.h"
#include "target.h"
#include "blast.h"
#include "chafgrnd.h"
#include "stngrnd.h"

typedef struct {
    actor head;
    control *ctrl;
    gm_object *parent;
    gm_object obj;
    int part;                           // the parent's part that holds it
    int *flags;                         // the player's weapon flags: 1 the pin out; a throw: 2, 4 or 8 (by its kind)
    SVECTOR pos;                        // the control's place last frame
    int timer;                          // frames left with the pin out; 120 to start
    int kind;                           // 0 grenade, 1 stun, 2 chaff, 3 the fourth kind
    int exploded;                       // 1 after one went off in the hand, until a throw of kind 8
} grenade_work;

// Each kind's model, by name code.
extern unsigned short grenade_models[];
unsigned short grenade_models[] = {0x3B88, 0x7A64, 0x7A64, 0xF83D};
// A throw's direction and speed: 2, 4, 8, and 2 while gamed_grenade_hook is set.
SVECTOR grenade_throws[4] = {{0, 128, 150, 0}, {0, 50, 200, 0}, {0, 32, 32, 0}, {0, 280, 80, 0}};

extern SVECTOR zero_vector;
extern SVECTOR gamed_player_pos;
extern short gamed_mag_rounds;
extern short gamed_mag_size;
extern int gamed_grenade_hook;

void *tenage_new(SVECTOR *pos, SVECTOR *step, int timer, int kind, int model);
void *grenade_new_kind(control *ctrl, gm_object *parent, int part, int *flags, int f54, int kind);

// The player hurt by their own stun or chaff grenade: a target of 250 at the player's place, damage kind 3.
void grenade_hurt_player(void)
{
    target t;
    SVECTOR size;

    size.vx = size.vy = size.vz = 250;
    target_set(&t, 4, 0, &size);
    target_set_weapon(&t, 3, 1, 64, -1, &zero_vector);
    GM_MoveTarget(&t, &gamed_player_pos);
    target_damage(&t);
}

// With the pin out (flags 1) the time runs down, and at 0 the grenade goes off in the hand (one less of it,
// the time bomb aside). A throw (flags 2, 4 or 8) while there is one makes tenage.c's grenade from the hand, its
// direction turned by the control's; it then stays hidden for 48 frames.
void grenade_act(grenade_work *work)
{
    SVECTOR pos;
    SVECTOR step;
    control *ctrl;
    MATRIX *hand;
    SVECTOR *dir;
    int hidden;
    int flags;
    int kind;
    int left;

    GM_CurrentMap = work->ctrl->map->bits;
    work->obj.objs->groups = dg_shown_groups;
    hidden = 0;
    if (work->parent->objs->flags & 0x80) {
        hidden = 1;
    }
    if (!hidden) {
        work->obj.objs->flags &= ~0x80;
    }
    flags = *work->flags;
    kind = work->kind;
    hand = &work->parent->objs->parts[work->part].world;
    if (flags & 1) {
        work->obj.objs->flags &= ~0x80;
        if (--work->timer <= 0) {
            switch (kind) {
            case 0:
            case 3:
                blast_new(hand, blast_settings[0]);
                break;
            case 1:
                stngrnd_new(hand);
                grenade_hurt_player();
                break;
            case 2:
                chaff_new(hand);
                grenade_hurt_player();
                break;
            }
            work->timer = 168;
            if (kind != 3) {
                var_link[17 + var_link[14]]--;
            }
            work->exploded = 1;
            flags &= ~0xE;
        }
        if (kind == 3) {
            left = 1;
        } else {
            left = var_link[17 + var_link[14]];
        }
        if (left > 0 && (flags & 0xE)) {
            if (work->exploded && (flags & 8)) {
                work->exploded = 0;
                return;
            }
            ctrl = work->ctrl;
            geom_place(&ctrl->pos, &ctrl->rot);
            dir = (flags & 4) ? &grenade_throws[1] : (flags & 8) ? &grenade_throws[2] : &grenade_throws[0];
            if (dir == &grenade_throws[0] && gamed_grenade_hook) {
                dir = &grenade_throws[3];
            }
            geom_rotate(dir, &step, 1);
            if (gamed_flags & 0x10) {
                step.vx += ctrl->pos.vx - work->pos.vx;
                step.vz += ctrl->pos.vz - work->pos.vz;
            }
            pos.vx = hand->t[0];
            pos.vy = hand->t[1];
            pos.vz = hand->t[2];
            if (tenage_new(&pos, &step, work->timer, work->kind, grenade_models[work->kind])) {
                work->obj.objs->flags |= 0x80;
                work->timer = 168;
                if (kind != 3) {
                    var_link[17 + var_link[14]] = --left;
                }
            }
        }
    } else if (kind == 3 || var_link[17 + var_link[14]] > 0) {
        if (work->timer > 120) {
            work->timer--;
            work->obj.objs->flags |= 0x80;
        } else {
            work->obj.objs->flags &= ~0x80;
            work->timer = 120;
        }
    } else {
        work->obj.objs->flags |= 0x80;
        work->timer = 120;
    }
    if (hidden == 1) {
        work->obj.objs->flags |= 0x80;
    }
    work->pos = work->ctrl->pos;
}

void grenade_die(grenade_work *work)
{
    GM_FreeObject(&work->obj);
}

int grenade_init(grenade_work *work, gm_object *parent, int part, int kind)
{
    object_init(&work->obj, grenade_models[kind], 109, 0);
    if (!work->obj.objs) {
        return -1;
    }
    GM_ConfigObjectRoot(&work->obj, parent, part);
    return 0;
}

// Level 6. A grenade of a kind (the four makers below); the magazine is none.
void *grenade_new_kind(control *ctrl, gm_object *parent, int part, int *flags, int f54, int kind)
{
    grenade_work *work;

    work = actor_new(6, sizeof(grenade_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)grenade_act, (actor_routine)grenade_die, "grenade.c");
        if (grenade_init(work, parent, part, kind) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        work->ctrl = ctrl;
        work->parent = parent;
        work->part = part;
        work->flags = flags;
        work->timer = 120;
        work->kind = kind;
        work->exploded = 0;
        work->pos = ctrl->pos;
    }
    gamed_mag_size = 0;
    gamed_mag_rounds = 0;
    return work;
}

// Weapon 2 of the weapons' table.
void *grenade_new(control *ctrl, gm_object *parent, int part, int *flags, int f54)
{
    return grenade_new_kind(ctrl, parent, part, flags, f54, 0);
}

// Weapon 7.
void *grenade_new_stun(control *ctrl, gm_object *parent, int part, int *flags, int f54)
{
    return grenade_new_kind(ctrl, parent, part, flags, f54, 1);
}

// Weapon 8.
void *grenade_new_chaff(control *ctrl, gm_object *parent, int part, int *flags, int f54)
{
    return grenade_new_kind(ctrl, parent, part, flags, f54, 2);
}

// The time bomb (item 18), kind 3: snake_state_bomb_discard makes it to throw it away; none of the ammunition
// used.
void *grenade_new_time_bomb(control *ctrl, gm_object *parent, int part, int *flags, int f54)
{
    return grenade_new_kind(ctrl, parent, part, flags, f54, 3);
}

// The C4 in the hand (0x80069AEC-0x80069E70): a charge set down (bakudan.c) and the hand empty for a moment.

#include "sdk.h"
#include "actor.h"
#include "control.h"
#include "object.h"
#include "dg.h"
#include "bound.h"
#include "gamed.h"
#include "gcl.h"
#include "util.h"
#include "sound.h"
#include "target.h"
#include "bakudan.h"

typedef struct {
    actor head;
    control *ctrl;
    gm_object *parent;
    gm_object obj;
    int part;                           // the parent's part that holds it
    int *flags;                         // the player's weapon flags: 1 with 2 sets one down, 1 with 4 counts one
    int hidden;                         // frames the hand stays empty after one is set down
    int f58;                            // passed on to the charge; the player passes 1
} bomb_work;

extern short gamed_mag_rounds;
extern short gamed_mag_size;
extern int snake_place_rec;                  // the surface record the player's states keep


// With flags 1 and 2 and one left, a charge from the hand: one less (var_link[23]), sound 49. With 1 and 4 (the
// player's state has set one on something itself) only one less. Either way the hand is empty for 24 frames;
// with none left it stays empty.
void bomb_act(bomb_work *work)
{
    MATRIX *hand;
    int flags;
    int left;

    GM_CurrentMap = work->ctrl->map->bits;
    work->obj.objs->groups = dg_shown_groups;
    if (work->parent->objs->flags & 0x80) {
        work->obj.objs->flags |= 0x80;
    } else if (!work->hidden) {
        work->obj.objs->flags &= ~0x80;
    }
    left = var_link[23];
    hand = &work->parent->objs->parts[work->part].world;
    flags = *work->flags;
    if ((flags & 1) && left > 0 && bakudan_count < 16) {
        if (flags & 2) {
            if (bakudan_new(hand, 0, 0, work->f58, (target *)snake_place_rec)) {
                var_link[23] = --left;
                sound_play_at(&work->ctrl->pos, 49);
                work->hidden = 24;
                work->obj.objs->flags |= 0x80;
            }
        } else if (flags & 4) {
            var_link[23] = --left;
            work->hidden = 24;
            work->obj.objs->flags |= 0x80;
        }
    }
    if (work->hidden > 0 && --work->hidden == 0) {
        work->obj.objs->flags &= ~0x80;
    }
    if (left == 0) {
        work->obj.objs->flags |= 0x80;
    }
}

void bomb_die(bomb_work *work)
{
    GM_FreeObject(&work->obj);
}

int bomb_init(bomb_work *work, gm_object *parent, int part)
{
    object_init(&work->obj, name_code("c4_bomb"), 109, 0);
    if (!work->obj.objs) {
        return -1;
    }
    GM_ConfigObjectRoot(&work->obj, parent, part);
    return 0;
}

// Level 6. Weapon 6 of the weapons' table (snake_weapon_table); no magazine.
void *bomb_new(control *ctrl, gm_object *parent, int part, int *flags, int f58)
{
    bomb_work *work;

    work = actor_new(6, sizeof(bomb_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)bomb_act, (actor_routine)bomb_die, "bomb.c");
        if (bomb_init(work, parent, part) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        work->ctrl = ctrl;
        work->parent = parent;
        work->part = part;
        work->flags = flags;
        work->hidden = 0;
        work->f58 = f58;
    }
    gamed_mag_size = 0;
    gamed_mag_rounds = 0;
    return work;
}

// The Claymore in the hand (0x800697A8-0x80069AEC): a mine set down (jirai.c) and the hand empty for a moment.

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
#include "jirai.h"

typedef struct {
    actor head;
    control *ctrl;
    gm_object *parent;
    gm_object obj;
    int part;                           // the parent's part that holds it
    int *flags;                         // the player's weapon flags: 1 and 2 together set one down
    int hidden;                         // frames the hand stays empty after one is set down
} mine_work;

extern short gamed_mag_rounds;
extern short gamed_mag_size;
extern int snake_place_rec;                  // the surface record the player's states keep


// With flags 1 and 2 and one left, a mine from the hand: sound 49, one less (var_link[22]), the hand empty for
// 21 frames. With none left the hand stays empty.
void mine_act(mine_work *work)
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
    left = var_link[22];
    hand = &work->parent->objs->parts[work->part].world;
    flags = *work->flags;
    if ((flags & 1) && left > 0 && (flags & 2) && jirai_count < 8) {
        if (jirai_new(hand, snake_place_rec)) {
            sound_play_at(&work->ctrl->pos, 49);
            var_link[22] = --left;
            work->hidden = 21;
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

void mine_die(mine_work *work)
{
    GM_FreeObject(&work->obj);
}

int mine_init(mine_work *work, gm_object *parent, int part)
{
    object_init(&work->obj, name_code("claymore"), 877, 0);
    if (!work->obj.objs) {
        return -1;
    }
    GM_ConfigObjectRoot(&work->obj, parent, part);
    return 0;
}

// Level 6. Weapon 5 of the weapons' table (snake_weapon_table); no magazine.
void *mine_new(control *ctrl, gm_object *parent, int part, int *flags)
{
    mine_work *work;

    work = actor_new(6, sizeof(mine_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)mine_act, (actor_routine)mine_die, "mine.c");
        if (mine_init(work, parent, part) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        work->ctrl = ctrl;
        work->parent = parent;
        work->part = part;
        work->flags = flags;
        work->hidden = 0;
    }
    gamed_mag_size = 0;
    gamed_mag_rounds = 0;
    return work;
}

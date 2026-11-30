// The FA-MAS rifle (0x80068120-0x8006859C): automatic, a shot every other frame while the trigger is held; the
// magazine's last three rounds are another kind of bullet.

#include "sdk.h"
#include "actor.h"
#include "control.h"
#include "object.h"
#include "dg.h"
#include "bound.h"
#include "geom.h"
#include "gamed.h"
#include "gcl.h"
#include "gvd.h"
#include "sound.h"
#include "util.h"
#include "anime.h"
#include "bullet.h"

typedef struct {
    actor head;
    gm_object obj;
    control *ctrl;
    gm_object *parent;
    int part;                           // the parent's part that holds it
    int *flags;                         // the player's weapon flags: 2 the trigger held
    int f54;                            // passed on to the bullet; the player passes 1
    int frames;                         // frames the trigger has been held with rounds; a shot on each even one
} famas_work;

SVECTOR famas_muzzle = {5, -500, 80, 0};

extern short gamed_mag_rounds;
extern short gamed_mag_size;
extern SVECTOR noise_pos;


// A noise unless a louder or longer one is on.
static __inline__ void famas_noise(int level, int frames, SVECTOR *pos)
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

// With the trigger held and no rounds, a click every other frame (gv_buffer 1). With rounds, a shot every other
// frame: the bullet, one less in the magazine (gamed_mag_rounds, size 25) and the ammunition, sound 48, a noise
// of 200, and the muzzle's flash (anime.c; its smoke forced on a burst's first shot).
void famas_act(famas_work *work)
{
    MATRIX m;
    int rounds;
    int flags;

    GM_CurrentMap = work->ctrl->map->bits;
    work->obj.objs->groups = dg_shown_groups;
    if (work->parent->objs->flags & 0x80) {
        work->obj.objs->flags |= 0x80;
    } else {
        work->obj.objs->flags &= ~0x80;
    }
    rounds = gamed_mag_rounds;
    flags = *work->flags;
    if (rounds == 0 && (flags & 2)) {
        if (gv_buffer) {
            sound_play_at(&work->ctrl->pos, 4);
            famas_noise(5, 2, &work->ctrl->pos);
        }
    } else if (rounds > 0 && (flags & 2)) {
        if (!(work->frames & 1)) {
            geom_set_matrix(&work->obj.objs->world);
            geom_move(&famas_muzzle);
            ReadRotMatrix(&m);
            if (rounds < 4) {
                bullet_new(&m, work->f54, 2, 0);
            } else {
                bullet_new(&m, work->f54, 0, 1);
            }
            gamed_mag_rounds = --rounds;
            var_link[18]--;
            gamed_mag_size = 25;
            sound_play_at(&work->ctrl->pos, 48);
            famas_noise(200, 2, &work->ctrl->pos);
            anime_muzzle_flash(&m);
            anime_muzzle_smoke(&work->obj.objs->world, work->frames == 0);
        }
        work->frames++;
    } else {
        work->frames = 0;
    }
}

void famas_die(famas_work *work)
{
    GM_FreeObject(&work->obj);
}

int famas_init(famas_work *work, gm_object *parent, int part)
{
    object_init(&work->obj, name_code("famas"), 109, 0);
    if (!work->obj.objs) {
        return -1;
    }
    GM_ConfigObjectRoot(&work->obj, parent, part);
    return 0;
}

// Level 6. Weapon 1 of the weapons' table (snake_weapon_table). The magazine: 25, or 26 (one in the chamber) when the
// last had rounds left, and no more than the ammunition.
void *famas_new(control *ctrl, gm_object *parent, int part, int *flags, int f54)
{
    famas_work *work;
    int size;
    int rounds;

    work = actor_new(6, sizeof(famas_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)famas_act, (actor_routine)famas_die, "famas.c");
        if (famas_init(work, parent, part) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        work->ctrl = ctrl;
        work->parent = parent;
        work->part = part;
        work->flags = flags;
        work->f54 = f54;
        work->frames = 0;
    }
    size = gamed_mag_rounds ? 26 : 25;
    rounds = D_800B7534.ammo[1];
    if (size > 0 && size < rounds) {
        rounds = size;
    }
    gamed_mag_size = size;
    gamed_mag_rounds = rounds;
    return work;
}

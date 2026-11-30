// The Stinger launcher (0x80069304-0x800697A8): its sight (stnsight.c), the missile (amissile.c), and the recoil,
// which kicks the first-person view up.

#include "sdk.h"
#include "actor.h"
#include "control.h"
#include "object.h"
#include "dg.h"
#include "bound.h"
#include "camera.h"
#include "geom.h"
#include "gamed.h"
#include "gcl.h"
#include "util.h"
#include "sound.h"
#include "vibrate.h"
#include "target.h"
#include "amissile.h"

typedef struct {
    actor head;
    gm_object obj;
    control *ctrl;
    gm_object *parent;
    int part;                           // the parent's part that holds it
    int *flags;                         // the player's weapon flags: 2 the trigger
    int f54;                            // passed on to the missile; the player passes 1
    int recoil;                         // 30 after a shot, down by 1 a frame; none can follow until 0
    actor *sight;
} aam_work;

int aam_shot_target = 0;                     // sgtrect3_target at the last shot; nothing found reads it
SVECTOR aam_muzzle = {-300, 200, 0, 0};
// Declared without a size first, then sized by their values: so they go to .data, not the small data.
extern unsigned char aam_shake_small[];
extern unsigned char aam_shake_big[];
unsigned char aam_shake_small[] = {0, 2, 127, 4, 0, 0, 0, 0};
unsigned char aam_shake_big[] = {145, 4, 75, 10, 0, 0, 0, 0};

extern short gamed_mag_rounds;
extern short gamed_mag_size;
extern SVECTOR noise_pos;
extern target *sgtrect3_target;

void *stnsight_new(control *ctrl);

// A noise unless a louder or longer one is on.
static __inline__ void aam_noise(int level, int frames, SVECTOR *pos)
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

// The sight made once. While the recoil runs the view's pitch is pushed up, harder at first. With the trigger
// and none running, a shot: the missile from the muzzle, pointing the player's way at the view's height, one
// less (var_link[21]), sound 76, a noise of 200 and both motors.
void aam_act(aam_work *work)
{
    MATRIX m;
    MATRIX at;
    SVECTOR rot;
    int flags;
    int left;

    if (!work->sight) {
        work->sight = stnsight_new(work->ctrl);
    }
    GM_CurrentMap = work->ctrl->map->bits;
    work->obj.objs->groups = dg_shown_groups;
    if (work->parent->objs->flags & 0x80) {
        work->obj.objs->flags |= 0x80;
    } else {
        work->obj.objs->flags &= ~0x80;
    }
    flags = *work->flags;
    if (work->recoil > 0) {
        if (work->recoil > 26) {
            camera_subject.rot2.vx -= (30 - work->recoil) * 36;
        } else if (work->recoil > 14) {
            camera_subject.rot2.vx -= (work->recoil - 12) * 12;
        }
        work->recoil--;
    }
    if (work->recoil == 0 && (flags & 2) && !amissile_flying) {
        work->recoil = 30;
        left = D_800B7534.ammo[4];
        if (left > 0) {
            if (sgtrect3_target) {
                aam_shot_target = (int)sgtrect3_target;
            } else {
                aam_shot_target = 0;
            }
            rot.vx = work->ctrl->rot.vx - 1024;
            rot.vy = work->ctrl->rot.vy;
            rot.vz = 0;
            RotMatrixYXZ(&rot, &m);
            rot.vx = 0;
            geom_place(&camera_subject.v.eye, &rot);
            geom_move(&aam_muzzle);
            ReadRotMatrix(&at);
            m.t[0] = at.t[0];
            m.t[1] = at.t[1];
            m.t[2] = at.t[2];
            if (amissile_new(&m, work->f54)) {
                D_800B7534.ammo[4] = --left;
                sound_play_at(&work->ctrl->pos, 76);
                aam_noise(200, 2, &work->ctrl->pos);
                vibrate_new_pattern(aam_shake_small, 1);
                vibrate_new_pattern(aam_shake_big, 2);
            }
        }
    }
}

void aam_die(aam_work *work)
{
    GM_FreeObject(&work->obj);
    if (work->sight) {
        actor_destroy_listed(work->sight);
    }
}

int aam_init(aam_work *work, gm_object *parent, int part)
{
    work->sight = 0;
    object_init(&work->obj, name_code("stinger"), 109, 0);
    if (!work->obj.objs) {
        return -1;
    }
    GM_ConfigObjectRoot(&work->obj, parent, part);
    return 0;
}

// Level 6. Weapon 4 of the weapons' table (snake_weapon_table); no magazine.
void *aam_new(control *ctrl, gm_object *parent, int part, int *flags, int f54)
{
    aam_work *work;

    work = actor_new(6, sizeof(aam_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)aam_act, (actor_routine)aam_die, "aam.c");
        if (aam_init(work, parent, part) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        work->ctrl = ctrl;
        work->parent = parent;
        work->part = part;
        work->flags = flags;
        work->f54 = f54;
        work->recoil = 0;
    }
    gamed_mag_size = 0;
    gamed_mag_rounds = 0;
    return work;
}

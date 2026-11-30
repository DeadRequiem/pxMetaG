// The PSG1 rifle (0x80069E70-0x8006A5BC): in the first-person view its sight (rfsight.c), a zoom out to what a
// line ahead meets, and the shot.

#include "sdk.h"
#include "actor.h"
#include "control.h"
#include "object.h"
#include "dg.h"
#include "bound.h"
#include "camera.h"
#include "chanl.h"
#include "geom.h"
#include "line.h"
#include "gamed.h"
#include "gcl.h"
#include "sd.h"
#include "sound.h"
#include "util.h"
#include "approach.h"
#include "bullet.h"

typedef struct {
    actor head;
    gm_object obj;
    control *ctrl;
    gm_object *parent;
    int part;                           // the parent's part that holds it
    int *flags;                         // the player's weapon flags: 1 aimed, 2 a shot
    int f54;                            // passed on to the bullet; the player passes 1
    int aimed;                          // frames aimed, never cleared; the zoom starts after 9
    actor *sight;
} rifle_work;

SVECTOR rifle_muzzle = {5, 300, 80, 0};
SVECTOR rifle_line[2] = {{0, 0, 0, 0}, {0, 0, 3000, 0}};

extern int GM_GameStatus;               // gamed.c's
extern gm_object *player_object;
extern short gamed_mag_rounds;
extern short gamed_mag_size;
extern SVECTOR noise_pos;

void *rfsight_new(void);

// A noise unless a louder or longer one is on.
static __inline__ void rifle_noise(int level, int frames, SVECTOR *pos)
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

// How far the zoom goes: a line of 3000 ahead from the view's eye (channel 1's camera while GM_GameStatus is
// negative or there is no player), to where it meets the map; under 1000, 320.
int rifle_range(void)
{
    MATRIX m;
    SVECTOR line[2];
    MATRIX *at;
    int hit;
    int len;

    if (GM_GameStatus < 0 || !gamed_player_control) {
        at = &chanl_channels[1].eye;
    } else {
        m = player_object->objs->world;
        m.t[0] = camera_subject.v.eye.vx;
        m.t[1] = camera_subject.v.eye.vy;
        m.t[2] = camera_subject.v.eye.vz;
        at = &m;
    }
    geom_set_matrix(at);
    geom_transform(rifle_line, line, 2);
    hit = 0;
    if (line_test(gamed_player_control->map->hzd, &line[0], &line[1], 15, 4)) {
        line_hit_point(&line[1]);
        hit = 1;
    }
    len = 3000;
    if (hit) {
        vec_sub(&line[1], &line[0], &line[0]);
        len = vec_length(&line[0]);
    }
    if (len < 1000) {
        len = 320;
    }
    return len;
}

// Shown only while the body is (the zoom back at 320); in the first person (camera mode 1) and aimed, the sight
// once, and after 9 frames aimed (only the rifle's first aim waits: the count is never cleared) the zoom out
// by a third a frame to rifle_range, or back toward it. A shot from the muzzle: sound 27, a noise of 100, one
// less in the magazine (size 5) and the ammunition (var_link[26]).
void rifle_act(rifle_work *work)
{
    MATRIX m;
    MATRIX at;
    SVECTOR rot;
    short *zoom;
    int flags;
    int rounds;
    int len;

    GM_CurrentMap = work->ctrl->map->bits;
    work->obj.objs->groups = dg_shown_groups;
    if (!(work->parent->objs->flags & 0x80)) {
        work->obj.objs->flags &= ~0x80;
        camera_cam.screen_dist = 320;
        return;
    }
    work->obj.objs->flags |= 0x80;
    flags = *work->flags;
    if (camera_cam.mode == 1 && !work->sight && (flags & 1) && (work->parent->objs->flags & 0x80)) {
        work->sight = rfsight_new();
        sd_set_cli(0x1FFFF20, 0);
    }
    if ((flags & 1) && work->aimed++ >= 9) {
        len = rifle_range();
        zoom = &camera_cam.screen_dist;
        if (*zoom < len) {
            *zoom += *zoom / 3;
            if (len < *zoom) {
                *zoom = len;
            }
        } else {
            *zoom = approach_quarter(*zoom, len);
        }
    }
    rounds = gamed_mag_rounds;
    if (rounds == 0 && (flags & 2)) {
        sound_play_at(&work->ctrl->pos, 4);
        rifle_noise(5, 2, &work->ctrl->pos);
    } else if (rounds > 0 && (flags & 2)) {
        rot.vx = work->ctrl->rot.vx - 1024;
        rot.vy = work->ctrl->rot.vy;
        rot.vz = 0;
        RotMatrixYXZ(&rot, &m);
        geom_set_matrix(&work->parent->objs->parts[work->part].world);
        geom_move(&rifle_muzzle);
        ReadRotMatrix(&at);
        m.t[0] = at.t[0];
        m.t[1] = at.t[1];
        m.t[2] = at.t[2];
        bullet_new(&m, work->f54, 0, 2);
        sound_play_with(0, 63, 27);
        rifle_noise(100, 2, &work->ctrl->pos);
        gamed_mag_rounds = --rounds;
        var_link[26]--;
    }
}

// The zoom back at 320 unless the weapon is still the rifle, the sound command 0x1FFFF21, the sight destroyed.
void rifle_die(rifle_work *work)
{
    GM_FreeObject(&work->obj);
    if (D_800B7534.weapon != 9) {
        camera_cam.screen_dist = 320;
    }
    sd_set_cli(0x1FFFF21, 0);
    if (work->sight) {
        actor_destroy_listed(work->sight);
    }
}

int rifle_init(rifle_work *work, gm_object *parent, int part)
{
    object_init(&work->obj, name_code("rifle"), 109, 0);
    if (!work->obj.objs) {
        return -1;
    }
    GM_ConfigObjectRoot(&work->obj, parent, part);
    work->sight = 0;
    return 0;
}

// Level 6. Weapon 9 of the weapons' table (snake_weapon_table). The magazine: 5, or 6 (one in the chamber) when
// the last had rounds left, and no more than the ammunition.
void *rifle_new(control *ctrl, gm_object *parent, int part, int *flags, int f54)
{
    rifle_work *work;
    int size;
    int rounds;

    work = actor_new(6, sizeof(rifle_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)rifle_act, (actor_routine)rifle_die, "rifle.c");
        if (rifle_init(work, parent, part) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        work->ctrl = ctrl;
        work->parent = parent;
        work->part = part;
        work->flags = flags;
        work->f54 = f54;
        work->aimed = 0;
    }
    size = gamed_mag_rounds ? 6 : 5;
    rounds = D_800B7534.ammo[9];
    if (size > 0 && size < rounds) {
        rounds = size;
    }
    gamed_mag_size = size;
    gamed_mag_rounds = rounds;
    return work;
}

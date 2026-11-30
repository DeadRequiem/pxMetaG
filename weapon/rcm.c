// The Nikita launcher (0x80068D14-0x80069304): its lamp, brighter while it is aimed, and the missile, fired a few
// frames after the trigger is let go (rmissile.c).

#include "sdk.h"
#include "actor.h"
#include "control.h"
#include "object.h"
#include "dg.h"
#include "bound.h"
#include "chanl.h"
#include "geom.h"
#include "gamed.h"
#include "gcl.h"
#include "gvd.h"
#include "prim.h"
#include "sound.h"
#include "util.h"
#include "rmissile.h"

typedef struct {
    actor head;
    gm_object obj;
    control *ctrl;
    gm_object *parent;
    int part;                           // the parent's part that holds it
    int *flags;                         // the player's weapon flags: 1 aimed, 2 the trigger held
    int f54;                            // passed on to the missile; the player passes 1
    int timer;                          // 6 while the trigger is held; the missile goes when it falls below 2
    dg_prim *lamp;
    int bright;                         // the lamp's brightness while aimed: 256 down by 8 a frame, over again
} rcm_work;

SVECTOR rcm_muzzle = {-100, -800, 80, 0};
RECT rcm_lamp_rect = {100, 100, 200, 200};
SVECTOR rcm_lamp_pos = {-50, -300, 100, 0};

extern SVECTOR gamed_player_pos;
extern SVECTOR noise_pos;
extern short gamed_mag_rounds;
extern short gamed_mag_size;


// prim_make, the primitive queued in its channel and shown in the current maps.
static __inline__ dg_prim *rcm_get_prim(int flags, int n, int chanl, SVECTOR *v, void *extra)
{
    dg_prim *prim;

    prim = prim_make(flags, n, chanl, v, extra);
    if (prim) {
        chanl_queue_prim(prim);
        prim->groups = GM_CurrentMap;
    }
    return prim;
}

// A noise unless a louder or longer one is on.
static __inline__ void rcm_noise(int level, int frames, SVECTOR *pos)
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

// The lamp's packet: semi-transparent, the whole texture.
void rcm_init_lamp(POLY_FT4 *p, dg_texture *tex)
{
    int u;
    int w;
    int v;
    int h;

    setlen(p, 9);
    setcode(p, 0x2E);
    u = tex->u;
    w = tex->w;
    v = tex->v;
    h = tex->h;
    p->u0 = u;
    p->v0 = v;
    p->u1 = u + w;
    p->v1 = v;
    p->u2 = u;
    p->v2 = v + h;
    p->u3 = u + w;
    p->v3 = v + h;
    p->tpage = tex->tpage;
    p->clut = tex->clut;
}

// The lamp's grey this frame: while aimed, the brightness less 64 (none below 0); else dark.
void rcm_lamp(rcm_work *work, int flags)
{
    POLY_FT4 *p;
    int b;

    b = work->bright;
    if (flags & 1) {
        if (b <= 0) {
            b = 256;
        }
        b -= 8;
    } else {
        b = 0;
    }
    work->bright = b;
    b -= 64;
    if (b < 0) {
        b = 0;
    }
    p = (POLY_FT4 *)work->lamp->packs[gv_buffer];
    p->r0 = b;
    p->g0 = b;
    p->b0 = b;
}

// With the trigger held and no missiles, a click; with missiles the timer is held at 6, and once the trigger is
// let go it runs down: at 1 the missile goes from the muzzle, pointing the control's way, 320 above the player
// (one less, sound 76, a noise of 100).
void rcm_act(rcm_work *work)
{
    MATRIX m;
    MATRIX at;
    SVECTOR rot;
    int flags;
    int left;

    GM_CurrentMap = work->ctrl->map->bits;
    work->obj.objs->groups = dg_shown_groups;
    work->lamp->groups = dg_shown_groups;
    if ((work->parent->objs->flags & 0x80) || (gamed_flags & 0x1000)) {
        work->obj.objs->flags |= 0x80;
        work->lamp->flags |= 0x100;
    } else {
        work->obj.objs->flags &= ~0x80;
        work->lamp->flags &= ~0x100;
    }
    flags = *work->flags;
    rcm_lamp(work, flags);
    left = D_800B7534.ammo[3];
    if (left == 0 && (flags & 2)) {
        sound_play_at(&work->ctrl->pos, 4);
        rcm_noise(5, 2, &work->ctrl->pos);
    } else if (left > 0 && (flags & 2)) {
        work->timer = 6;
    } else if (work->timer) {
        if (--work->timer < 2) {
            work->timer = 0;
            rot.vx = -1024;
            rot.vz = 0;
            rot.vy = work->ctrl->rot.vy;
            RotMatrixYXZ(&rot, &m);
            geom_set_matrix(&work->parent->objs->parts[work->part].world);
            geom_move(&rcm_muzzle);
            ReadRotMatrix(&at);
            at.t[1] = gamed_player_pos.vy + 320;
            m.t[0] = at.t[0];
            m.t[1] = at.t[1];
            m.t[2] = at.t[2];
            if (rmissile_new(&m, work->f54)) {
                D_800B7534.ammo[3] = --left;
                sound_play_at(&work->ctrl->pos, 76);
                rcm_noise(100, 2, &work->ctrl->pos);
            }
        }
    }
}

void rcm_die(rcm_work *work)
{
    dg_prim *prim;

    GM_FreeObject(&work->obj);
    prim = work->lamp;
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
}

int rcm_init(rcm_work *work, gm_object *parent, int part)
{
    dg_prim *prim;
    dg_texture *tex;

    object_init(&work->obj, name_code("nikita"), 109, 0);
    if (!work->obj.objs) {
        return -1;
    }
    GM_ConfigObjectRoot(&work->obj, parent, part);
    prim = rcm_get_prim(1042, 1, 0, &rcm_lamp_pos, &rcm_lamp_rect);
    work->lamp = prim;
    if (!prim) {
        return -1;
    }
    tex = text_get(name_code("rcm_l"));
    if (!tex) {
        return -1;
    }
    rcm_init_lamp((POLY_FT4 *)prim->packs[0], tex);
    rcm_init_lamp((POLY_FT4 *)prim->packs[1], tex);
    prim->follow = &parent->objs->parts[part].world;
    return 0;
}

// Level 6. Weapon 3 of the weapons' table (snake_weapon_table); no magazine.
void *rcm_new(control *ctrl, gm_object *parent, int part, int *flags, int f54)
{
    rcm_work *work;

    work = actor_new(6, sizeof(rcm_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)rcm_act, (actor_routine)rcm_die, "rcm.c");
        if (rcm_init(work, parent, part) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        work->ctrl = ctrl;
        work->parent = parent;
        work->part = part;
        work->flags = flags;
        work->f54 = f54;
        work->bright = 0;
        work->timer = 0;
    }
    gamed_mag_size = 0;
    gamed_mag_rounds = 0;
    return work;
}

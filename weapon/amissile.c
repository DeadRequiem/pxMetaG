// The Stinger's missile (0x8006F5B0-0x80070120): launched slowly, then flying on, turning towards the target the
// sight locked (sgtrect3_target) a little less each frame; a trail of 4 sprites; it blows up on what it meets, after 90
// frames, or on amissile_blow.

#include "sdk.h"
#include "actor.h"
#include "control.h"
#include "object.h"
#include "dg.h"
#include "chanl.h"
#include "camera.h"
#include "anime.h"
#include "geom.h"
#include "light.h"
#include "gamed.h"
#include "prim.h"
#include "sound.h"
#include "target.h"
#include "util.h"
#include "amissile.h"
#include "blast.h"

typedef struct {
    actor head;
    control ctrl;
    gm_object obj;
    MATRIX light[2];
    MATRIX m;                           // where the launch's smoke is made
    int frames;
    int lock;                           // frames of full flight with the step's sideways 11 (from 30)
    int shake;
    SVECTOR f12C;                       // zero_vector; not read here
    dg_prim *prim;                      // the trail
    short size[4];                      // the trail's sprite sizes
    SVECTOR verts[4];                   // the trail's points
} amissile_work;

int amissile_flying = 0;
SVECTOR amissile_pos = {0, 0, 0, 0};
int amissile_blow = 0;
SVECTOR amissile_step = {0, -800, 0, 0};          // after the launch
SVECTOR amissile_step_launch = {0, -350, 0, 0};   // the first 5 frames
SVECTOR amissile_step_drop = {0, -100, -70, 0};   // then to frame 14

extern int GM_GameStatus;
extern target *sgtrect3_target;              // the target the sight locked, or 0
extern SVECTOR zero_vector;

// 4 sprites of the texture's bottom-right quarter, half-transparent, each darker.
void amissile_init_polys(POLY_FT4 *p, dg_texture *tex)
{
    int w, h;
    short u, v;
    unsigned char c;
    int i;

    for (i = 0; i < 4; i++) {
        setlen(p, 9);
        setcode(p, 0x2E);
        c = 128 - i * 32;
        setRGB0(p, c, c, c);
        u = tex->u;
        w = tex->w + 1;
        p->u0 = p->u2 = u + w / 2;
        p->u1 = p->u3 = u + w - 1;
        v = tex->v;
        h = tex->h + 1;
        p->v0 = p->v1 = v + h / 2;
        p->v2 = p->v3 = v + h - 1;
        p->tpage = tex->tpage;
        p->clut = tex->clut;
        p++;
    }
}

// The trail's points moved on by the missile's move this frame, each from the one before, and the first put 500
// behind it. The last addition reads the 8 bytes before the points (size); its sum is overwritten at once.
void amissile_trail(amissile_work *work, SVECTOR prev)
{
    SVECTOR pos;
    SVECTOR d;
    SVECTOR v;
    SVECTOR *p;
    SVECTOR *q;
    int i;

    p = &work->verts[3];
    pos = work->ctrl.pos;
    vec_sub(&prev, &pos, &d);
    for (i = 0; i < 4; i++) {
        q = p - 1;
        vec_add(&d, q, p);
        p = q;
    }
    v = zero_vector;
    v.vy = 500;
    geom_rotate(&v, work->verts, 1);
}

// The step: slow for 5 frames, dropping to frame 14, then full. Then towards the locked target, the yaw and the
// pitch each by no more than 30 less a third of the frames, and only within a quarter turn of it.
// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
void amissile_steer(amissile_work *work)
{
    SVECTOR d;
    SVECTOR h;
    target *t;
    int a, max;

    if (work->frames < 5) {
        geom_rotate(&amissile_step_launch, &work->ctrl.step, 1);
    } else if (work->frames < 14) {
        geom_rotate(&amissile_step_drop, &work->ctrl.step, 1);
    } else {
        if (--work->lock >= 0) {
            amissile_step.vz = 11;
        } else {
            amissile_step.vz = 0;
        }
        geom_rotate(&amissile_step, &work->ctrl.step, 1);
        t = sgtrect3_target;
        if (t) {
            d.vx = t->center.vx / 8 - work->ctrl.pos.vx / 8;
            d.vy = t->center.vy / 8 - work->ctrl.pos.vy / 8;
            d.vz = t->center.vz / 8 - work->ctrl.pos.vz / 8;
            a = angle_diff_signed(work->ctrl.turn.vy, vec_dir(&d));
            if (abs(a) <= 1024) {
                max = 30 - work->frames / 3;
                if (abs(a) < max) {
                    work->ctrl.turn.vy += a;
                } else if (a > 0) {
                    work->ctrl.turn.vy += max;
                } else {
                    work->ctrl.turn.vy -= max;
                }
                h.vx = d.vy;
                h.vz = SquareRoot0(d.vx * d.vx + d.vz * d.vz);
                a = angle_diff_signed(work->ctrl.turn.vx, (-vec_dir(&h) - 1024) & 0xFFF);
                if (abs(a) < max) {
                    work->ctrl.turn.vx += a;
                } else if (a > 0) {
                    work->ctrl.turn.vx += max;
                } else {
                    work->ctrl.turn.vx -= max;
                }
            }
        }
    }
}

// No message ends the missile (rmissile.c's check, here always 0).
int amissile_message(void)
{
    return 0;
}

// The launch's smoke at frames 0 and 14 (sound 77 at 14, the trail grown and the hazard 100); a shake that dies
// down; blown on a wall or floor met, frame 90, a target on its line, amissile_blow, or 30000 out.
void amissile_act(amissile_work *work)
{
    MATRIX m;
    SVECTOR prev;
    SVECTOR next;
    control *ctrl;
    int msg;
    int *blast;

    prev = work->ctrl.pos;
    ctrl = &work->ctrl;
    GM_ActControl(ctrl);
    amissile_steer(work);
    object_act(&work->obj);
    work->prim->world.t[0] = work->ctrl.pos.vx;
    work->prim->world.t[1] = work->ctrl.pos.vy;
    work->prim->world.t[2] = work->ctrl.pos.vz;
    DG_GetLightMatrix2(&ctrl->pos, work->light);
    if (work->frames >= 15) {
        amissile_trail(work, prev);
    }
    amissile_flying = 1;
    amissile_pos = work->ctrl.pos;
    if (work->frames == 0) {
        work->prim->flags &= ~0x100;
        ReadRotMatrix(&work->m);
        anime_launch_smoke(&work->m);
        work->shake = 4;
    }
    if (work->frames == 14) {
        ReadRotMatrix(&work->m);
        anime_launch_smoke(&work->m);
        sound_play_with(0, 63, 77);
        work->size[0] = work->size[1] = 1030;
        work->size[2] = work->size[3] = 2060;
        work->shake = 12;
        GM_ConfigControlHazard(ctrl, 100, 100, 100);
    }
    if (--work->shake > 0) {
        camera_subject.v.eye.vy += rand_around(512) * work->shake / 8;
        if (work->frames >= 14) {
            work->size[0] = work->size[1] -= 65;
            work->size[2] = work->size[3] -= 130;
        }
    }
    vec_add(&work->ctrl.pos, &work->ctrl.step, &next);
    msg = amissile_message();
    if (work->ctrl.touch > 0 || work->ctrl.level_hit || ++work->frames == 90 ||
        target_line_nearest(&work->ctrl.pos, &next, work->ctrl.map->bits, &next, 1) || amissile_blow || msg ||
        abs(work->ctrl.pos.vx) > 30000 || abs(work->ctrl.pos.vy) > 30000 || abs(work->ctrl.pos.vz) > 30000) {
        if (!msg) {
            ReadRotMatrix(&m);
            if ((GM_GameStatus & 0xD0000000) || (gamed_flags & 0x20000000)) {
                blast = blast_settings[7];
            } else {
                blast = blast_settings[3];
            }
            blast_new(&m, blast);
        }
        amissile_flying = 0;
        GV_DestroyActor(&work->head);
    }
}

// The lock is cleared with it.
void amissile_die(amissile_work *work)
{
    dg_prim *prim;

    control_free(&work->ctrl);
    GM_FreeObject(&work->obj);
    prim = work->prim;
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
    if (sgtrect3_target) {
        sgtrect3_target = 0;
    }
    amissile_flying = 0;
}

static __inline__ dg_prim *amissile_prim(int flags, int n, int chanl, SVECTOR *verts, void *extra)
{
    dg_prim *prim;

    prim = prim_make(flags, n, chanl, verts, extra);
    if (prim) {
        chanl_queue_prim(prim);
        prim->groups = GM_CurrentMap;
    }
    return prim;
}

// Model 30379, 500 farther in the ordering; the trail (4 sprites from 0xE4CC, sizes 30 and 60) hidden at first.
int amissile_init(amissile_work *work, MATRIX *m, int unused)
{
    SVECTOR v;
    control *ctrl;
    gm_object *obj;
    dg_prim *prim;
    dg_texture *tex;
    int i;

    ctrl = &work->ctrl;
    if (InitControl(ctrl, 0, 0) < 0) {
        return -1;
    }
    GM_ConfigControlMatrix(ctrl, m);
    GM_ConfigControlHazard(ctrl, 100, 50, 50);
    obj = &work->obj;
    ctrl->wall_mask = 8;
    ctrl->skip |= 4;
    object_init(obj, 30379, 877, 0);
    if (!work->obj.objs) {
        return -1;
    }
    work->obj.objs->world = *m;
    GM_ConfigObjectLight(obj, work->light);
    work->obj.objs->parts[0].ot_offset = -500;
    work->size[0] = work->size[1] = 30;
    work->size[2] = work->size[3] = 60;
    prim = amissile_prim(1042, 4, 0, work->verts, work->size);
    work->prim = prim;
    if (!prim) {
        return -1;
    }
    geom_place(&ctrl->pos, &ctrl->rot);
    v.vz = 0;
    v.vx = 0;
    v.vy = 500;
    for (i = 0; i < 4; i++) {
        geom_rotate(&v, &work->verts[i], 1);
        v.vy += 2000;
    }
    tex = text_get(0xE4CC);
    if (!tex) {
        return -1;
    }
    amissile_init_polys((POLY_FT4 *)prim->packs[0], tex);
    amissile_init_polys((POLY_FT4 *)prim->packs[1], tex);
    prim->world = prim_identity;
    prim->flags |= 0x100;
    return 0;
}

// Level 6. Made by aam_act, with the side for its target (not used).
void *amissile_new(MATRIX *m, int side)
{
    amissile_work *work;

    work = actor_new(6, sizeof(amissile_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)amissile_act, (actor_routine)amissile_die, "amissile.c");
        if (amissile_init(work, m, side) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        work->lock = 30;
        work->frames = 0;
        work->shake = 0;
        work->f12C = zero_vector;
    }
    return work;
}

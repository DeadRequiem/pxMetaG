// Meryl (s10a and s10ar), moved by her think code (melthnk.c). Her life bar drains from full to 'h' 256ths of the
// player's maximum (at once with 'm'); once the AI sets state 1 or 2 the screen fades out and she ends 31 frames on.
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "prim.h"
#include "chanl.h"
#include "control.h"
#include "object.h"
#include "motion.h"
#include "target.h"
#include "homing.h"
#include "light.h"
#include "geom.h"
#include "approach.h"
#include "strctrl.h"
#include "menuman.h"
#include "gcl.h"
#include "util.h"
#include "fadeio.h"
#include "mel10.h"

extern int GM_CurrentMap;
extern int gamed_over_state;            // gamed.c's
extern SVECTOR zero_vector;
typedef struct {
    char s[6];
} mel10_text;

// In each stage's data:
extern mel10_text mel10_name;           // the bar's name, copied from mel10_name_text
extern mel10_text mel10_name_text;      // "MERYL"
extern unsigned char mel10_model[];     // "mel_wlf"
extern unsigned char mel10_motion[];    // "mel10ad"
extern unsigned char mel10_shadow_texture[];    // "shadow"
extern SVECTOR mel10_size;              // 500, 500, 500
extern char mel10_file[];               // "mel10.c"
extern SVECTOR mel10_shadow_corners[2]; // (500, 0, 1000) and (-500, 0, 1000)

int GM_ConfigMotionControl(gm_object *obj, motion_ctrl *m, int name, motion_joint *a_joints, motion_joint *b_joints,
                           control *ctrl, SVECTOR *rots);

// The script's next vectors into out, while there are any; how many.
int mel10_parse_vectors(unsigned char *opt, SVECTOR *out)
{
    unsigned char *p;
    int n;

    n = 0;
    while ((p = parse_next())) {
        parse_vector(p, (short *)out);
        out++;
        n++;
    }
    return n;
}

// The script's next numbers into out, while there are any.
void mel10_parse_ints(unsigned char *opt, int *out)
{
    unsigned char *p;

    while ((p = parse_next())) {
        *out = parse_int(p);
        out++;
    }
}

// The shadow's corners, under the model: its two corners 150 behind its place, turned with it.
void mel10_shadow(mel10_work *work)
{
    SVECTOR d;
    SVECTOR rot;
    SVECTOR pos;
    SVECTOR c[2];

    rot = work->ctrl.rot;
    rot.vy -= 512;
    pos = zero_vector;
    pos.vz = -150;
    geom_place(&zero_vector, &rot);
    geom_transform(mel10_shadow_corners, c, 2);
    geom_transform(&pos, &pos, 1);
    vec_sub(&work->ctrl.pos, &pos, &d);
    work->shadow_verts[0].vx = d.vx + c[0].vx;
    work->shadow_verts[3].vx = d.vx - c[0].vx;
    work->shadow_verts[0].vz = d.vz + c[0].vz;
    work->shadow_verts[3].vz = d.vz - c[0].vz;
    work->shadow_verts[1].vx = d.vx + c[1].vx;
    work->shadow_verts[2].vx = d.vx - c[1].vx;
    work->shadow_verts[1].vz = d.vz + c[1].vz;
    work->shadow_verts[2].vz = d.vz - c[1].vz;
    work->shadow_verts[0].vy = work->shadow_verts[1].vy = work->shadow_verts[2].vy = work->shadow_verts[3].vy =
        d.vy - work->ctrl.height;
}

// A see-through packet of the texture.
void mel10_shadow_pack(POLY_FT4 *p, dg_texture *tex)
{
    int u;
    int v;
    int w;
    int h;

    setPolyFT4(p);
    setSemiTrans(p, 1);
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

void mel10_bar_draw(mel10_work *work)
{
    int life;
    int shown;

    work->life = var_link[12] * work->health / 256;
    life = work->life / 8 * 8;
    if (life < 0) {
        life = 0;
    }
    shown = work->shown;
    if (shown < life) {
        shown = life;
    }
    menu_bar_below(40, shown, life, var_link[12], &work->bar);
    if (life < shown) {
        work->shown -= 8;
    }
}

void mel10_bar_init(mel10_work *work)
{
    mel10_name = mel10_name_text;
    work->bar.name = mel10_name.s;
    work->bar.left[0] = 31;
    work->bar.left[1] = 191;
    work->bar.left[2] = 95;
    work->bar.right[0] = 31;
    work->bar.right[1] = 191;
    work->bar.right[2] = 95;
    work->bar.thin = 1;
}

void mel10_think(mel10_work *work);

void mel10_act(mel10_work *work)
{
    control *ctrl;

    if (gamed_over_state && work->stopped == 0) {
        work->stopped = 1;
        GM_StreamPlayStop();
    }
    if (work->stopped == 0 && strctrl_status() == 1) {
        GM_StreamPlayStop();
    }
    GM_CurrentMap = work->map;
    mel10_bar_draw(work);
    ctrl = &work->ctrl;
    if (work->drain <= 256 - work->health) {
        work->drain++;
        if (work->quick) {
            work->drain = 255;
            work->life = var_link[12] * work->health / 256;
            work->shown = work->life;
            work->body->life = 1024;
        } else {
            work->life = var_link[12] * (256 - work->drain) / 256;
            work->body->life = 1024;
        }
    }
    mel10_think(work);
    mel10_shadow(work);
    if (work->state == 0) {
        GM_ActControl(ctrl);
        object_act(&work->obj.head);
        if (D_800B7534.item == 6) {         // the thermal goggles
            work->obj.head.objs->flags |= 0x100;
        } else {
            work->obj.head.objs->flags &= ~0x100;
        }
        DG_GetLightMatrix2(&ctrl->pos, work->light);
    }
    if (work->state == 1) {
        work->state = 2;
    }
    if (work->state == 2) {
        work->state = 3;
        work->timer = 30;
        fadeio_new(0, 20);
    }
    if (work->state == 3) {
        if (work->timer-- < 0) {
            GV_DestroyActor(&work->head);
        }
    }
}

void mel10_think_init(mel10_work *work);

// 'p' and 'd' the place and turn, 'v' a list of numbers, 'h', 'm', 'c', 'n', 'o', 'a' and 'b' numbers.
int mel10_init(mel10_work *work, int name, int map)
{
    control *ctrl;
    unsigned char *opt;
    dg_prim *prim;
    dg_texture *tex;
    int model;

    ctrl = &work->ctrl;
    work->map = map;
    GM_CurrentMap = map;
    if (InitControl(ctrl, name, map) < 0) {
        return -1;
    }
    GM_ConfigControlAttribute(ctrl, 5);
    GM_ConfigControlHazard(ctrl, -1, -2, -1);
    GM_ConfigControlInterp(ctrl, 4);
    opt = GCL_GetOption('m');
    if (opt) {
        work->quick = parse_int(opt);
    } else {
        work->quick = 0;
    }
    opt = GCL_GetOption('h');
    if (opt) {
        work->health = parse_int(opt);
    } else {
        work->health = 128;
    }
    opt = GCL_GetOption('c');
    if (opt) {
        work->c = parse_int(opt);
    } else {
        work->c = 10;
    }
    opt = GCL_GetOption('p');
    if (opt) {
        mel10_parse_vectors(opt, &work->ctrl.pos);
    }
    opt = GCL_GetOption('d');
    if (opt) {
        mel10_parse_vectors(opt, &work->ctrl.turn);
        work->ctrl.rot = work->ctrl.turn;
    }
    opt = GCL_GetOption('v');
    if (opt) {
        mel10_parse_ints(opt, work->v);
    }
    opt = GCL_GetOption('n');
    if (opt) {
        work->n = parse_int(opt);
    }
    opt = GCL_GetOption('o');
    if (opt) {
        work->o = parse_int(opt);
    } else {
        work->o = -1;
    }
    opt = GCL_GetOption('a');
    if (opt) {
        work->a = parse_int(opt);
    } else {
        work->a = -1;
    }
    opt = GCL_GetOption('b');
    if (opt) {
        work->b = parse_int(opt);
    } else {
        work->b = -1;
    }
    model = name_code(mel10_model);
    GM_InitObject(&work->obj, model, 557, name_code(mel10_motion));
    GM_ConfigObjectJoint(&work->obj.head);
    GM_ConfigMotionControl(&work->obj.head, &work->m, name_code(mel10_motion), work->joints, 0, ctrl, work->rots);
    GM_ConfigObjectLight(&work->obj.head, work->light);
    mel10_think_init(work);
    mel10_shadow(work);
    prim = prim_make(18, 1, 0, work->shadow_verts, 0);
    if (prim) {
        chanl_queue_prim(prim);
        prim->groups = GM_CurrentMap;
    }
    work->shadow = prim;
    if (!prim) {
        return -1;
    }
    tex = text_get(name_code(mel10_shadow_texture));
    if (!tex) {
        return -1;
    }
    mel10_shadow_pack((POLY_FT4 *)prim->packs[0], tex);
    mel10_shadow_pack((POLY_FT4 *)prim->packs[1], tex);
    setRGB0((POLY_FT4 *)prim->packs[0], 50, 50, 50);
    setRGB0((POLY_FT4 *)prim->packs[1], 50, 50, 50);
    fadeio_new(1, 20);
    work->state = 0;
    work->timer = 0;
    work->voice_a = 0;
    work->voice_b = 0;
    work->hit2 = 0;
    work->homing = GM_SetHomingTarget(&work->place, ctrl);
    work->homing->flag = 1;
    work->stopped = 0;
    return 0;
}

void mel10_die(mel10_work *work)
{
    dg_prim *prim;

    control_free(&work->ctrl);
    GM_FreeObject(&work->obj.head);
    prim = work->shadow;
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
    GM_FreeTarget(work->body);
    GM_FreeTarget(work->body2);
    GM_ResetHomingTarget(work->homing);
}

int mel10_init_targets(mel10_work *work)
{
    target *t;

    t = target_alloc();
    work->body = t;
    if (!t) {
        return -1;
    }
    target_set(t, 21, 1, &mel10_size);
    target_set_weapon(t, 1, -1, var_link[12], 255, &zero_vector);
    GM_MoveTarget(t, &work->ctrl.pos);
    t = target_alloc();
    work->body2 = t;
    if (!t) {
        return -1;
    }
    target_set(t, 21, 2, &mel10_size);
    target_set_weapon(t, 1, -1, var_link[12], 255, &zero_vector);
    GM_MoveTarget(t, &work->ctrl.pos);
    return 0;
}

int mel10_init_checked(mel10_work *work, int name, int map)
{
    if (mel10_init(work, name, map) < 0) {
        return -1;
    }
    return 0;
}

void *mel10_new(int name, int map)
{
    mel10_work *work;
    SVECTOR pos;

    work = actor_new(4, sizeof(mel10_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)mel10_act, (actor_routine)mel10_die, mel10_file);
        if (mel10_init_checked(work, name, map) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        if (mel10_init_targets(work) < 0) {
            return 0;
        }
        pos = work->body->center;
        pos.vy += 300;
        geom_place(&pos, &zero_vector);
        ReadRotMatrix(&work->place);
        if (!work->quick) {
            work->shown = var_link[12];
        }
        mel10_bar_init(work);
        mel10_bar_draw(work);
    }
    return work;
}

// Her height and girth follow the model; she falls 16 faster a frame until on a floor.
void mel10_fall(mel10_work *work)
{
    control *ctrl;

    ctrl = &work->ctrl;
    work->body->class = 21;
    ctrl->height = work->obj.head.height;
    ctrl->radius = approach_half(ctrl->radius, 450);
    if (work->fall < 0 && ctrl->level_hit) {
        work->fall = 0;
    }
    work->fall -= 16;
    ctrl->step.vy = work->fall;
}

void mel10_think_init(mel10_work *work)
{
    melthnk_init(work);
}

void mel10_think(mel10_work *work)
{
    melthnk_think(work);
    mel10_fall(work);
}

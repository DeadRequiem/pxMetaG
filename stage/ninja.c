// The ninja (s08b, s08br): its body with a katana, after-images and a shadow, a target and a life bar, the camera's
// scenes for the fight, and its options; much of its code lies after the file.
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "chanl.h"
#include "prim.h"
#include "control.h"
#include "map.h"
#include "hzd.h"
#include "object.h"
#include "motion.h"
#include "target.h"
#include "homing.h"
#include "light.h"
#include "sound.h"
#include "camera.h"
#include "approach.h"
#include "menuman.h"
#include "gamed.h"
#include "gcl.h"
#include "util.h"
#include "watcher.h"
#include "ninja.h"

extern int GM_CurrentMap;
extern int gamed_noise_level;
extern SVECTOR gamed_player_pos;
extern SVECTOR zero_vector;
extern control *ninja_ctrl;            // the ninja's control
extern int *ninja_scene;                // its scene number, which ninja_camera runs
extern ninja_work *ninja_self;
extern int ninja_scene_time;            // frames into the scene
extern int ninja_side;                  // in scenes 5 and 7, 1 while goal's x is -2000 or less
extern int ninja_made;                  // 1 when made; the three after it 0
extern int ninja_f75CC;
extern int ninja_f75D0;
extern int ninja_f75D4;
extern menu_bar ninja_bar;              // "NINJA"
extern int ninja_bar_shown;             // the life drawn (255 at first)
extern SVECTOR ninja_target_size;
extern SVECTOR ninja_push_dir;
extern unsigned char ninja_model[];     // "nja_fist"
extern unsigned char ninja_motion[];    // "nja_08b"
extern unsigned char ninja_katana_model[]; // "katana"
extern unsigned char ninja_shadow_texture[]; // "shadow"
extern char ninja_err_sounds[];         // "Err Err Err Sound Buff Over !!\n"
extern char ninja_num_text[];           // "@@@@ num=%d \n"
extern char ninja_punch_text[];         // " punch damage=%d \n"
extern char ninja_kick_text[];          // " kick damage=%d \n"
extern char ninja_slash_text[];         // " slash damage=%d \n"
extern char ninja_jump_text[];          // " jump damage=%d \n"
extern char ninja_ele_text[];           // " ele damage=%d \n"
extern char ninja_file[];               // "ninja.c"

int GM_ConfigMotionControl(gm_object *obj, motion_ctrl *m, int name, motion_joint *a_joints, motion_joint *b_joints,
                           control *ctrl, SVECTOR *rots);
int GM_ConfigMotionAdjust(gm_object *obj, SVECTOR *adjust);
void camera_set_callback(int i, void (*func)(void));
void camera_clamp_eye_to(int i);
void camera_clamp_target_to(int i);
void *bunsin2_new(gm_object *src, int lag, int *state);
void *katana_new(MATRIX *follow, SVECTOR *tip, SVECTOR *hilt, int *on);
void *tenmetu_new(MATRIX *follow, int *signal);

void ninja_camera(void);
void ninja_act(ninja_work *work);
void ninja_die(ninja_work *work);

// out = a - b, each held to a short.
void ninja_vec_sub(short *a, short *b, short *out)
{
    int i;
    int d;

    for (i = 0; i < 3; i++, a++, b++, out++) {
        d = *a - *b;
        if (d != (short)d) {
            d = (d < 0) ? 0x8000 : 32767;
        }
        *out = d;
    }
}

// v held within 250, 100 and 250 of to.
void ninja_clamp_near(SVECTOR *v, SVECTOR *to)
{
    v->vx = clamp_around(v->vx, to->vx, 250);
    v->vy = clamp_around(v->vy, to->vy, 100);
    v->vz = clamp_around(v->vz, to->vz, 250);
}

void ninja_set_scene(int scene)
{
    *ninja_scene = scene;
    ninja_scene_time = 0;
}

// The scenes: a fixed view (0); views following the player (1; 3 goes on to 2 after 64 frames, 2 to 1 after
// 32); views on goal that end in a fixed view by its side (5, 7 and 8, returning 0 once fixed) or keep on it (6).
void ninja_scene0(void)
{
    camera_cam.eye.vx = -6843;
    camera_cam.eye.vy = 1193;
    camera_cam.eye.vz = -675;
    camera_cam.target.vx = -7935;
    camera_cam.target.vy = 1193;
    camera_cam.interp = 0;
    camera_cam.target.vz = -2797;
    ninja_scene_time++;
}

int ninja_scene5(void)
{
    int ret;

    ret = 1;
    if (ninja_scene_time < 31) {
        camera_cam.rot.vx = 640;
        camera_cam.rot.vy = 2048;
        camera_cam.len = 8000;
        camera_cam.rot.vz = 0;
        camera_cam.target = ninja_self->goal;
        if (ninja_self->goal.vx > -2000) {
            ninja_side = 0;
        } else {
            ninja_side = 1;
        }
    } else {
        camera_cam.interp = 0;
        if (!ninja_side) {
            camera_cam.eye.vx = 2400;
            camera_cam.eye.vy = 607;
            camera_cam.eye.vz = -575;
            camera_cam.target.vx = 4297;
            camera_cam.target.vy = 2299;
            camera_cam.target.vz = -8156;
        } else {
            camera_cam.eye.vx = -4315;
            camera_cam.eye.vy = 680;
            camera_cam.eye.vz = 77;
            camera_cam.target.vx = -8415;
            camera_cam.target.vy = 2384;
            camera_cam.target.vz = -6574;
        }
        ret = 0;
    }
    ninja_scene_time++;
    return ret;
}

void ninja_scene6(void)
{
    camera_cam.len = 8000;
    camera_cam.target = ninja_self->goal;
    camera_cam.rot.vx = 640;
    camera_cam.rot.vy = 2048;
    camera_cam.rot.vz = 0;
    ninja_scene_time++;
}

int ninja_scene7(void)
{
    int ret;

    ret = 1;
    if (ninja_scene_time < 31) {
        camera_cam.rot.vx = 640;
        camera_cam.rot.vy = 2048;
        camera_cam.len = 8000;
        camera_cam.rot.vz = 0;
        camera_cam.target = ninja_self->goal;
        if (ninja_self->goal.vx > -2000) {
            ninja_side = 0;
        } else {
            ninja_side = 1;
        }
    } else {
        camera_cam.interp = 0;
        if (!ninja_side) {
            camera_cam.eye.vx = 1823;
            camera_cam.eye.vy = 832;
            camera_cam.eye.vz = -1083;
            camera_cam.target.vx = 2495;
            camera_cam.target.vy = 1015;
            camera_cam.target.vz = -1924;
        } else {
            camera_cam.eye.vx = -4856;
            camera_cam.eye.vy = 559;
            camera_cam.eye.vz = 229;
            camera_cam.target.vx = -6304;
            camera_cam.target.vy = 2222;
            camera_cam.target.vz = -4878;
        }
        ret = 0;
    }
    ninja_scene_time++;
    return ret;
}

int ninja_scene8(void)
{
    int ret;

    ret = 1;
    if (ninja_scene_time < 61) {
        camera_cam.rot.vx = 640;
        camera_cam.rot.vy = 2048;
        camera_cam.rot.vz = 0;
        camera_cam.len = 8000;
        camera_cam.target = ninja_self->goal;
    }
    if (ninja_scene_time >= 46) {
        camera_cam.interp = 0;
        if (ninja_self->goal.vx > -2000) {
            camera_cam.eye.vx = 2284;
            camera_cam.eye.vy = 150;
            camera_cam.eye.vz = -976;
            camera_cam.target.vx = 2336;
            camera_cam.target.vy = 173;
            camera_cam.target.vz = -1055;
        } else {
            camera_cam.eye.vx = -6231;
            camera_cam.eye.vy = 117;
            camera_cam.eye.vz = -131;
            camera_cam.target.vx = 115;
            camera_cam.target.vy = 2873;
            camera_cam.target.vz = -8294;
        }
        ret = 0;
    }
    ninja_scene_time++;
    return ret;
}

void ninja_scene3(void)
{
    SVECTOR v;

    v = camera_cam.target;
    ninja_clamp_near(&v, &gamed_player_pos);
    approach_quarter_v((short *)&camera_cam.target, (short *)&v, 3);
    camera_cam.rot.vx = 640;
    camera_cam.rot.vy = approach_half(camera_cam.rot.vy, 2048);
    camera_cam.rot.vz = 0;
    camera_cam.len = approach_half(camera_cam.len, 4000);
    if (ninja_scene_time >= 64) {
        ninja_set_scene(2);
    } else {
        ninja_scene_time++;
    }
}

void ninja_scene1(void)
{
    SVECTOR v;

    v = camera_cam.target;
    ninja_clamp_near(&v, &gamed_player_pos);
    approach_quarter_v((short *)&camera_cam.target, (short *)&v, 3);
    camera_cam.len = 8000;
    camera_cam.rot.vx = 640;
    camera_cam.rot.vy = 2048;
    camera_cam.rot.vz = 0;
    ninja_scene_time++;
}

void ninja_scene2(void)
{
    approach_eighth_v((short *)&camera_cam.target, (short *)&gamed_player_pos, 3);
    camera_cam.rot.vx = approach_quarter(camera_cam.rot.vx, 640);
    camera_cam.rot.vy = approach_quarter(camera_cam.rot.vy, 2048);
    camera_cam.rot.vz = 0;
    camera_cam.len = approach_half(camera_cam.len, 8000);
    if (ninja_scene_time >= 32) {
        ninja_set_scene(1);
    } else {
        ninja_scene_time++;
    }
}

// The camera's callback: the scene, then (unless the scene placed the eye itself) the eye from the target, turn
// and distance.
void ninja_camera(void)
{
    SVECTOR v;
    int apply;

    apply = 1;
    switch (*ninja_scene) {
    case 0:
        apply = 0;
        ninja_scene0();
        break;
    case 1:
        ninja_scene1();
        break;
    case 3:
        ninja_scene3();
        break;
    case 4:
        break;
    case 5:
        apply = ninja_scene5();
        break;
    case 6:
        ninja_scene6();
        break;
    case 7:
        apply = ninja_scene7();
        break;
    case 8:
        apply = ninja_scene8();
        break;
    case 2:
        ninja_scene2();
        break;
    }
    if (apply) {
        camera_cam.interp = 0;
        vec_from_rot(&camera_cam.rot, camera_cam.len, &v);
        ninja_vec_sub((short *)&camera_cam.target, (short *)&v, (short *)&camera_cam.eye);
        camera_clamp_eye_to(0);
        camera_clamp_target_to(0);
    }
}

// A hit's push (target flag 8) added to the step.
void ninja_push(ninja_work *work)
{
    target *t;

    t = work->target;
    if (t->damaged & 8) {
        vec_add(&t->push, &work->ctrl.step, &work->ctrl.step);
        t->damaged &= ~8;
    }
}

// 1 if the player's trap event lists 0xFFC0.
int ninja_player_event(void)
{
    trap_event *e;
    int i;
    int unused[1];

    e = &gamed_player_control->event;
    for (i = 0; i < e->n; i++) {
        if (e->list[i] == 0xFFC0) {
            return 1;
        }
    }
    return 0;
}

// Sound 143, 15 frames after a noise of level 100 while the player's event lists 0xFFC0 and gamed_flags has
// 0x20000.
void ninja_sound(ninja_work *work)
{
    if (work->sound_time == 0) {
        if (ninja_player_event() && (gamed_flags & 0x20000) && gamed_noise_level == 100) {
            work->sound_time = 90;
        }
    } else if (work->sound_time == 75) {
        sound_play_at(&work->ctrl.pos, 143);
    }
    if (--work->sound_time < 0) {
        work->sound_time = 0;
    }
}

void ninja_act(ninja_work *work)
{
    ninja_push(work);
    GM_ActControl(&work->ctrl);
    object_act(&work->body.head);
    DG_GetLightMatrix2(&work->ctrl.pos, work->light);
    ninjthnk_act(work);
    if (!work->f7D8) {
        GM_MoveTarget(work->target, &work->ctrl.pos);
        GM_PushTarget(work->target);
    }
    work->frames++;
    if (!work->f7D8) {
        if (work->life < 0) {
            work->life = 0;
        }
        if (work->life < ninja_bar_shown) {
            ninja_bar_shown--;
        }
        menu_bar_below_at(16, 28, ninja_bar_shown * 4, work->life * 4, &ninja_bar);
    }
    ninja_sound(work);
}

void ninja_set_target(ninja_work *work)
{
    target *t;

    t = work->target;
    target_set(t, 31, 2, &ninja_target_size);
    target_set_weapon(t, 1, -1, 255, 255, &ninja_push_dir);
    target_set_attack(t, -1, 255, 0, 0);
}

// The control ('p' and 'd'), the body and its motion, the katana, two after-images.
int ninja_init_body(ninja_work *work, int name, int map)
{
    control *ctrl;
    int model;

    ctrl = &work->ctrl;
    if (InitControl(ctrl, name, map) < 0) {
        return -1;
    }
    GM_ConfigControlString(ctrl, GCL_GetOption('p'), GCL_GetOption('d'));
    GM_ConfigControlAttribute(ctrl, 5);
    work->ctrl.wall_mask = 2;
    GM_ConfigControlInterp(ctrl, 4);
    model = name_code(ninja_model);
    GM_InitObject(&work->body, model, 813, name_code(ninja_motion));
    GM_ConfigObjectJoint(&work->body.head);
    GM_ConfigMotionControl(&work->body.head, &work->m, name_code(ninja_motion), work->a_joints, work->b_joints, ctrl,
                           work->rots);
    GM_ConfigObjectLight(&work->body.head, work->light);
    GM_InitObject(&work->katana, name_code(ninja_katana_model), 109, 0);
    GM_ConfigObjectLight(&work->katana.head, work->light);
    GM_ConfigObjectRoot(&work->katana.head, &work->body.head, 4);
    work->bunsin[0] = bunsin2_new(&work->body.head, 4, &work->bunsin_state);
    work->bunsin[1] = bunsin2_new(&work->body.head, 8, &work->bunsin_state);
    work->bunsin_state = 0;
    return 0;
}

// All of the map's routes (16 at most, 32 points each).
int ninja_init_routes(ninja_work *work)
{
    watcher_route *route;
    watcher_route_point *src;
    ninja_route *dst;
    int n;
    int i;
    int j;

    n = work->ctrl.map->hzd->hzm->n_entries;
    route = (watcher_route *)work->ctrl.map->hzd->hzm->entries;
    dst = work->routes;
    if (n > 16) {
        return -1;
    }
    work->n_routes = n;
    for (i = 0; i < n; i++) {
        dst->n = route->n;
        if (dst->n < 1 || dst->n > 32) {
            return -1;
        }
        src = route->points;
        for (j = 0; j < dst->n; j++) {
            dst->points[j].vx = src->x;
            dst->points[j].vy = src->y;
            dst->points[j].vz = src->z;
            dst->points[j].pad = src->n;
            src++;
        }
        dst++;
        route++;
    }
    return 0;
}

// A prim made and queued in the current maps.
static __inline__ dg_prim *ninja_prim_make(int flags, int n, SVECTOR *verts)
{
    dg_prim *prim;

    prim = prim_make(flags, n, 0, verts, 0);
    if (prim) {
        chanl_queue_prim(prim);
        prim->groups = GM_CurrentMap;
    }
    return prim;
}

// The shadow: a square of 1000, texture "shadow", grey 52, semi-transparent.
int ninja_init_shadow(ninja_work *work)
{
    dg_prim *prim;
    dg_texture *tex;
    POLY_FT4 *pack;
    int i;
    int u;
    int w;
    int v;
    int h;

    work->shadow_verts[0].vx = -500;
    work->shadow_verts[0].vy = 0;
    work->shadow_verts[0].vz = -500;
    work->shadow_verts[1].vx = 500;
    work->shadow_verts[1].vy = 0;
    work->shadow_verts[1].vz = -500;
    work->shadow_verts[2].vx = -500;
    work->shadow_verts[2].vy = 0;
    work->shadow_verts[2].vz = 500;
    work->shadow_verts[3].vx = 500;
    work->shadow_verts[3].vy = 0;
    work->shadow_verts[3].vz = 500;
    prim = ninja_prim_make(18, 1, work->shadow_verts);
    work->shadow = prim;
    if (!prim) {
        return -1;
    }
    tex = text_get(name_code(ninja_shadow_texture));
    if (!tex) {
        return -1;
    }
    for (i = 0; i < 2; i++) {
        pack = (POLY_FT4 *)prim->packs[i];
        setlen(pack, 9);
        setcode(pack, 0x2E);
        setRGB0(pack, 52, 52, 52);
        u = tex->u;
        w = tex->w;
        v = tex->v;
        h = tex->h;
        pack->u0 = u;
        pack->v0 = v;
        pack->u1 = u + w;
        pack->v1 = v;
        pack->u2 = u;
        pack->v2 = v + h;
        pack->u3 = u + w;
        pack->v3 = v + h;
        pack->tpage = tex->tpage;
        pack->clut = tex->clut;
    }
    ninjthnk_event_add(work, 2);
    return 0;
}

void ninja_die(ninja_work *work)
{
    dg_prim *prim;

    control_free(&work->ctrl);
    GM_FreeObject(&work->body.head);
    GM_FreeObject(&work->katana.head);
    GM_ResetHomingTarget(work->homing);
    GV_DestroyActorQuick(work->bunsin[0]);
    GV_DestroyActorQuick(work->bunsin[1]);
    if (work->kogaku) {
        GV_DestroyActorQuick(work->kogaku);
    }
    if (!work->f7D8) {
        GM_FreeTarget(work->target);
        prim = work->shadow;
        if (prim) {
            chanl_dequeue_prim(prim);
            prim_free(prim);
        }
    }
}

// The camera: ninja_camera as callback 1, its flag 2, scene 1, the turn, distance and limits.
void ninja_init_camera(ninja_work *work)
{
    ninja_ctrl = &work->ctrl;
    ninja_scene = &work->scene;
    ninja_self = work;
    ninja_scene_time = 0;
    camera_set_callback(1, ninja_camera);
    camera_cam.flags |= 2;
    camera_cam.shake = 2;
    camera_cam.rot.vx = 640;
    camera_cam.rot.vy = 2048;
    camera_cam.len = 4000;
    camera_cam.frames = 0;
    camera_cam.rot.vz = 0;
    camera_cam.interp = 0;
    camera_cam.min[0].vx = -8830;
    camera_cam.min[0].vy = -30000;
    camera_cam.min[0].vz = -30000;
    camera_cam.max[0].vx = 4115;
    camera_cam.max[0].vy = 30000;
    camera_cam.max[0].vz = 6315;
    camera_cam.min2[0].vx = -8830;
    camera_cam.min2[0].vy = -8830;
    camera_cam.min2[0].vz = -8830;
    camera_cam.max2[0].vx = 4115;
    camera_cam.max2[0].vy = 30000;
    camera_cam.max2[0].vz = 5415;
    work->scene = 1;
}

int ninja_parse_ints(unsigned char *p, int *out)
{
    int n;

    n = 0;
    while ((p = parse_next())) {
        *out++ = parse_int(p);
        n++;
    }
    return n;
}

// The 'v' option's sounds (35 at most).
int ninja_init_sounds(ninja_work *work)
{
    unsigned char *p;

    if ((p = GCL_GetOption('v'))) {
        if (ninja_parse_ints(p, work->sounds) >= 35) {
            fprintf(0, ninja_err_sounds);
            return -1;
        }
    }
    return 0;
}

int ninja_parse_bytes(unsigned char *p, unsigned char *out)
{
    int n;

    n = 0;
    while ((p = parse_next())) {
        *out++ = parse_int(p);
        n++;
    }
    return n;
}

// The damages by the difficulty (var_link[1]), or 'y' (two) and 'z' (four), a wrong count an error; the
// fourth is printed with the punch's text.
int ninja_init_damage(ninja_work *work)
{
    unsigned char *p;
    int n;
    int m;

    if (var_link[1] == 1) {
        work->damage[0] = 3;
        work->damage[1] = 6;
        work->damage[2] = 200;
        work->damage[3] = 80;
        work->damage[4] = 200;
        work->damage[5] = 150;
    } else if (var_link[1] > 0) {
        if (var_link[1] < 4) {
            work->damage[0] = 3;
            work->damage[1] = 6;
            work->damage[2] = 255;
            work->damage[3] = 100;
            work->damage[4] = 255;
            work->damage[5] = 150;
        } else {
            work->damage[0] = 4;
            work->damage[1] = 8;
            work->damage[2] = 162;
            work->damage[3] = 50;
            work->damage[4] = 128;
            work->damage[5] = 50;
        }
    } else {
        work->damage[0] = 4;
        work->damage[1] = 8;
        work->damage[2] = 162;
        work->damage[3] = 50;
        work->damage[4] = 128;
        work->damage[5] = 50;
    }
    if ((p = GCL_GetOption('y'))) {
        n = ninja_parse_bytes(p, &work->damage[0]);
        printf(ninja_num_text, n);
        if (n != 2) {
            fprintf(0, ninja_err_sounds);
            return -1;
        }
    }
    printf(ninja_punch_text, work->damage[0]);
    printf(ninja_kick_text, work->damage[1]);
    if ((p = GCL_GetOption('z'))) {
        m = ninja_parse_bytes(p, &work->damage[2]);
        printf(ninja_num_text, m);
        if (m != 4) {
            fprintf(0, ninja_err_sounds);
            return -1;
        }
    }
    printf(ninja_slash_text, work->damage[2]);
    printf(ninja_punch_text, work->damage[3]);
    printf(ninja_jump_text, work->damage[4]);
    printf(ninja_ele_text, work->damage[5]);
    return 0;
}

int ninja_init(ninja_work *work, int name, int map)
{
    SVECTOR tip;
    SVECTOR hilt;

    if (ninja_init_body(work, name, map) < 0) {
        return -1;
    }
    if (ninja_init_routes(work) < 0) {
        return -1;
    }
    if (ninja_init_sounds(work) < 0) {
        return -1;
    }
    if (ninja_init_damage(work) < 0) {
        return -1;
    }
    if (!work->f7D8) {
        work->target = target_alloc();
        if (!work->target) {
            return -1;
        }
        ninja_set_target(work);
        ninja_init_shadow(work);
        ninja_init_camera(work);
    }
    work->homing = GM_SetHomingTarget(&work->body.head.objs->parts[6].world, &work->ctrl);
    GM_ConfigMotionAdjust(&work->body.head, work->adjust);
    tip.vx = 0;
    tip.vy = -65;
    tip.vz = -883;
    hilt.vx = 0;
    hilt.vy = -65;
    hilt.vz = -45;
    katana_new(&work->body.head.objs->parts[4].world, &tip, &hilt, &work->katana_on);
    tenmetu_new(&work->body.head.objs->parts[6].world, &work->lamp_signal);
    ninjthnk_event_add(work, 1);
    work->ctrl.pos = work->routes[0].points[0];
    work->ctrl.pos.vx = -7525;
    work->ctrl.pos.vz = -2063;
    work->route = 0;
    work->point = 0;
    work->state_time = 0;
    work->override_time = 0;
    work->state = 0;
    work->override = 0;
    work->kogaku = 0;
    work->f19C0 = 0;
    if (!work->f7D8) {
        work->phase = 0;
    } else {
        work->phase = 5;
    }
    work->mode = 0;
    work->step = 0;
    work->step_time = 0;
    work->frames = 0;
    work->f19DC = 0;
    work->life = 255;
    work->f19B8 = 1;
    work->combo = 0;
    work->f8C0 = 0;
    work->f19F0 = 0;
    work->f1A84 = zero_vector;
    work->katana_on = 1;
    work->sound_time = 0;
    work->f1A14 = 0;
    return 0;
}

// Made by script; options 'e', 'w' and 'b' (-1 without).
void *ninja_new(int name, int map)
{
    ninja_work *work;

    work = actor_new(4, sizeof(ninja_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)ninja_act, (actor_routine)ninja_die, ninja_file);
        if (GCL_GetOption('e')) {
            work->opt_e = parse_int(parse_next());
        } else {
            work->opt_e = -1;
        }
        if (GCL_GetOption('w')) {
            work->opt_w = parse_int(parse_next());
        } else {
            work->opt_w = -1;
        }
        if (GCL_GetOption('b')) {
            work->opt_b = parse_int(parse_next());
        } else {
            work->opt_b = -1;
        }
        work->f7D8 = 0;
        if (ninja_init(work, name, map) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        ninja_f75D4 = 0;
        ninja_made = 1;
        ninja_f75CC = 0;
        ninja_f75D0 = 0;
    }
    return work;
}

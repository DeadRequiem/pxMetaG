// Surveillance camera (s11a, s19a), camera.c's with less: it sweeps 'x' either side of its turn; seeing the player
// within 'w' and 'l' it sets the alert itself, then follows the player while the alert lasts. A blast destroys it.
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "prim.h"
#include "chanl.h"
#include "object.h"
#include "target.h"
#include "control.h"
#include "map.h"
#include "light.h"
#include "geom.h"
#include "line.h"
#include "spark.h"
#include "shotfx.h"
#include "mark.h"
#include "sound.h"
#include "vibrate.h"
#include "gcl.h"
#include "util.h"
#include "command.h"

typedef struct {
    actor head;
    control ctrl;
    gm_object body;
    gm_object arm;
    SVECTOR arm_offset;                 // from ctrl, turned by arm_rot
    SVECTOR arm_rot;                    // ctrl's turn about y
    MATRIX arm_light[2];
    SVECTOR rots[2];                    // the body's parts' turns
    MATRIX light[2];
    char unknown_184[32];
    SVECTOR lamp_vert;                  // the lamp's place on the body
    char unknown_1AC[8];
    dg_prim *lamp;
    dg_texture *lamp_tex;
    short n_route;                      // 'r' vectors read (not read again by this file)
    short f1BE;                         // 0 with 'r' (not read by this file)
    SVECTOR route[16];                  // 'r'
    SVECTOR f240;                       // route[0] with 'm' 2 (not read by this file)
    char unknown_248[32];
    SVECTOR lens;                       // lens_off on from the lamp's matrix, each frame (not read by this file)
    SVECTOR lens_off;                   // 0, 175, 600
    SVECTOR home;                       // the turn it sweeps about
    char unknown_280[32];
    target *target;
    int hittable;                       // its target's class 21, else 1: once it spots the player, or 'o'
    int state;                          // 0 watching, 1 the alert, 2 the evasion
    char unknown_2AC[4];
    int sub;
    int time;
    int dead;                           // frames since it was destroyed
    int on;                             // 'o' starts it off; back home after an evasion it turns off
    int vibrate;                        // frames left to shake the pad
    char unknown_2C4[4];
    SVECTOR smoke_step[8];
    SVECTOR smoke[8];
    unsigned short mode;                // 'm' is read, then 0 kept; 2 would copy route[0] to f240 and start at sub 3
    unsigned short range;               // 'l'
    unsigned short width;               // 'w': half the view's width, 512 at most
    unsigned short limit;               // 'x': how far it turns from home, 1024 at most
} camera2_work;

extern int map_shown;
extern int gamed_alert_phase;
extern int gamed_alert_timer;
extern SVECTOR gamed_player_pos;
extern SVECTOR zero_vector;
// In each stage's data:
extern unsigned char camera2_vibrate_a[]; // (1, 1): the small motor on
extern unsigned char camera2_vibrate_b[]; // (255, 1): the big motor at full
extern short camera2_lamp_rect[4];      // 120, 120, 240, 240
extern SVECTOR camera2_size;            // 301, 301, 301
extern unsigned char camera2_body_model[]; // "s_camera"
extern unsigned char camera2_arm_model[]; // "cam_arm"
extern unsigned char camera2_lamp_texture[]; // "camera_l"
extern char camera2_file[];             // "camera2.c"

void explosion_medium(SVECTOR *pos);    // explosion.c's
void *spark2_new(MATRIX *m);

static __inline__ dg_prim *camera2_get_prim(int flags, int n, int chanl, SVECTOR *v, void *extra)
{
    dg_prim *prim;

    prim = prim_make(flags, n, chanl, v, extra);
    if (prim) {
        chanl_queue_prim(prim);
        prim->groups = GM_CurrentMap;
    }
    return prim;
}

void camera2_shade(dg_prim *prim, dg_texture *tex, int r, int g, int b)
{
    POLY_FT4 *pack;

    pack = (POLY_FT4 *)prim->packs[0];
    pack->r0 = r;
    pack->g0 = g;
    pack->b0 = b;
    pack = (POLY_FT4 *)prim->packs[1];
    pack->r0 = r;
    pack->g0 = g;
    pack->b0 = b;
}

// The script's next vectors into out, while there are any; how many.
int camera2_parse_vectors(unsigned char *opt, SVECTOR *out)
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

// rot faces from a towards b (vx and vy), vx 0 to 4095.
void camera2_face(SVECTOR *a, SVECTOR *b, SVECTOR *rot)
{
    SVECTOR d;
    int y;

    vec_sub(b, a, &d);
    rot->vy = ratan2(d.vx, d.vz) & 0xFFF;
    y = d.vy;
    d.vy = 0;
    rot->vx = (ratan2(vec_length(&d), y) & 0xFFF) - 1024;
    if (rot->vx < 0) {
        rot->vx += 4096;
    }
}

// Whether it sees the player: shown map, within its view's width and range, and no wall between.
int camera2_sees(camera2_work *work)
{
    SVECTOR rot;
    control *ctrl;
    int dy;
    int dx;

    if (!(work->ctrl.map->bits & map_shown)) {
        return 0;
    }
    ctrl = &work->ctrl;
    camera2_face(&ctrl->pos, &gamed_player_pos, &rot);
    dy = angle_dist(rot.vy, work->ctrl.rot.vy);
    dx = angle_dist(rot.vx, work->ctrl.rot.vx);
    if (dx > work->width || dy > work->width || vec_distance(&ctrl->pos, &gamed_player_pos) > work->range) {
        return 0;
    }
    return !line_test(work->ctrl.map->hzd, &ctrl->pos, &gamed_player_pos, 15, 2);
}

// rot kept within 1024 of home about y, and its vx 768 at most.
void camera2_clamp(SVECTOR *home, SVECTOR *rot)
{
    int d;

    if (rot->vx > 768) {
        rot->vx = 768;
    }
    d = angle_diff_signed(home->vy, rot->vy);
    if (d > 1024) {
        rot->vy = (home->vy + 1024) & 0xFFF;
    } else if (d < -1024) {
        rot->vy = (home->vy - 1024) & 0xFFF;
    }
}

// command.c's command_vibrate on its own count.
void camera2_vibrate(camera2_work *work)
{
    if (work->vibrate > 0) {
        vibrate_new_pattern(camera2_vibrate_a, 1);
        vibrate_new_pattern(camera2_vibrate_b, 2);
        work->vibrate--;
    } else {
        work->vibrate = 0;
    }
}

void camera2_aim_now(camera2_work *work)
{
    camera2_face(&work->ctrl.pos, &gamed_player_pos, &work->ctrl.turn);
    camera2_clamp(&work->home, &work->ctrl.turn);
    work->ctrl.rot = work->ctrl.turn;
}

void camera2_aim(camera2_work *work)
{
    camera2_face(&work->ctrl.pos, &gamed_player_pos, &work->ctrl.turn);
    camera2_clamp(&work->home, &work->ctrl.turn);
}

// Red, a sound, and at frame 15 the "!" and the alarm; at frame 35 the alert (timer 255, phase 3) and 1.
int camera2_spot(camera2_work *work)
{
    int t;

    t = work->time;
    if (!t) {
        sound_play_at(&work->ctrl.pos, 95);
        camera2_shade(work->lamp, work->lamp_tex, 255, 0, 0);
    }
    camera2_aim(work);
    if (t == 15) {
        command_alarm(&work->ctrl.pos, 32);
        mark_show(&work->body.objs->parts[0].world, 0);
        work->vibrate = 10;
        camera2_aim_now(work);
    }
    if (t == 35) {
        gamed_alert_timer = 255;
        gamed_alert_phase = 3;
        return 1;
    }
    work->time++;
    return 0;
}

// After 60 frames, a step of the sweep each frame; 1 once past the limit.
int camera2_sweep_add(camera2_work *work)
{
    if (work->time > 60) {
        work->ctrl.turn.vy = (work->ctrl.turn.vy + 8) & 0xFFF;
        if (angle_dist(work->home.vy, work->ctrl.turn.vy) > work->limit) {
            return 1;
        }
    }
    work->time++;
    return 0;
}

int camera2_sweep_sub(camera2_work *work)
{
    if (work->time > 60) {
        work->ctrl.turn.vy = (work->ctrl.turn.vy - 8) & 0xFFF;
        if (angle_dist(work->home.vy, work->ctrl.turn.vy) > work->limit) {
            return 1;
        }
    }
    work->time++;
    return 0;
}

// Every 64 frames (and up to 15 more) a new turn at random within 1024 of home.
void camera2_wander(camera2_work *work)
{
    int r;
    int y;

    if (!(work->time & 0x3F)) {
        work->time += rand_below(16);
        work->ctrl.interp = 48;
        r = rand_below(2048);
        y = work->home.vy - 1024;
        work->ctrl.turn.vy = (y + r) & 0xFFF;
        work->ctrl.turn.vx = rand_below(768);
        camera2_clamp(&work->home, &work->ctrl.turn);
    }
    work->time++;
}

// Turns back home; 1 once there and 97 frames have passed.
int camera2_return_home(camera2_work *work)
{
    SVECTOR *turn;
    SVECTOR *home;
    int d;

    turn = &work->ctrl.turn;
    home = &work->home;
    d = angle_diff_signed(home->vy, turn->vy);
    if (d < -10) {
        turn->vy += 8;
    } else if (d < 10) {
        turn->vy = home->vy;
    } else {
        turn->vy -= 8;
    }
    turn->vy &= 0xFFF;
    d = angle_diff_signed(home->vx, turn->vx);
    if (d < -10) {
        turn->vx += 8;
    } else if (d < 10) {
        turn->vx = home->vx;
    } else {
        turn->vx -= 8;
    }
    turn->vx &= 0xFFF;
    if (turn->vx == home->vx && turn->vy == home->vy && work->time > 96) {
        return 1;
    }
    work->time++;
    return 0;
}

// Sweeping (sub 1 and 2; 3 starts the sweep over) or spotting the player (7).
void camera2_watch(camera2_work *work)
{
    switch (work->sub) {
    case 1:
        if (camera2_sweep_add(work)) {
            work->sub = 2;
            work->time = 0;
        }
        if (camera2_sees(work)) {
            work->sub = 7;
            work->time = 0;
        }
        break;
    case 2:
        if (camera2_sweep_sub(work)) {
            work->sub = 1;
            work->time = 0;
        }
        if (camera2_sees(work)) {
            work->sub = 7;
            work->time = 0;
        }
        break;
    case 3:
        work->sub = 1;
        work->time = 0;
        break;
    case 7:
        if (camera2_spot(work)) {
            work->hittable = 1;
            work->state = 1;
            work->sub = 4;
            work->time = 0;
            return;
        }
        break;
    }
    if (gamed_alert_phase == 3) {
        work->hittable = 1;
        work->state = 1;
        work->sub = 0;
        work->time = 0;
        camera2_shade(work->lamp, work->lamp_tex, 255, 0, 0);
    }
}

// The alert: seeing the player it follows them.
void camera2_alert(camera2_work *work)
{
    switch (work->sub) {
    case 4:
        camera2_aim(work);
        if (!camera2_sees(work)) {
            work->sub = 0;
        }
        break;
    case 0:
        if (camera2_sees(work)) {
            work->sub = 4;
        }
        break;
    }
    if (gamed_alert_phase != 3) {
        work->state = 2;
        work->sub = 5;
        work->time = 0;
        camera2_shade(work->lamp, work->lamp_tex, 255, 255, 0);
    }
}

// The evasion: it wanders until the alert is over, then turns back home and off; seeing the player, the alert.
void camera2_search(camera2_work *work)
{
    switch (work->sub) {
    case 5:
        camera2_wander(work);
        if (gamed_alert_phase == 0) {
            work->sub = 6;
            work->time = 0;
        }
        break;
    case 6:
        if (camera2_return_home(work)) {
            work->state = 0;
            if (work->mode == 2) {
                work->sub = 3;
            } else {
                work->sub = 1;
            }
            work->time = 0;
            work->on = 0;
            camera2_shade(work->lamp, work->lamp_tex, 0, 255, 0);
        }
        break;
    }
    if (camera2_sees(work)) {
        work->state = 1;
        work->sub = 4;
        work->time = 0;
        camera2_shade(work->lamp, work->lamp_tex, 255, 0, 0);
    } else if (gamed_alert_phase == 3) {
        work->state = 1;
        work->sub = 0;
        work->time = 0;
        camera2_shade(work->lamp, work->lamp_tex, 255, 0, 0);
    }
}

void camera2_state(camera2_work *work)
{
    switch (work->state) {
    case 0:
        camera2_watch(work);
        break;
    case 1:
        camera2_alert(work);
        break;
    case 2:
        camera2_search(work);
        break;
    }
}

// Message 0x3223 ends it. Destroyed: smoke, and from frame 10 sparks on every 8th and 12th frame; it ends at 40.
void camera2_act(camera2_work *work)
{
    MATRIX world;
    MATRIX m;
    SVECTOR rot;
    SVECTOR v;
    control *ctrl;
    target *t;
    int i;

    if (GM_CheckMessage(work, work->ctrl.name, 0x3223)) {
        GV_DestroyActor(&work->head);
        return;
    }
    if (work->hittable) {
        work->target->class = 21;
    } else {
        work->target->class = 1;
    }
    camera2_vibrate(work);
    if (!work->dead) {
        ctrl = &work->ctrl;
        GM_ActControl(ctrl);
        object_act(&work->body);
        geom_read_matrix_2(&work->lamp->world);
        geom_move(&work->lens_off);
        ReadRotMatrix(&world);
        work->lens.vx = world.t[0];
        work->lens.vy = world.t[1];
        work->lens.vz = world.t[2];
        geom_place(&ctrl->pos, &work->arm_rot);
        geom_move(&work->arm_offset);
        object_act(&work->arm);
        DG_GetLightMatrix2(&ctrl->pos, work->light);
        t = work->target;
        GM_MoveTarget(t, &ctrl->pos);
        if (t->damaged & 4) {
            if (t->hit_kind != 2) {
                t->taken = 0;
                t->damaged = 0;
            } else {
                work->dead = 1;
                explosion_medium(&ctrl->pos);
                for (i = 0; i < 8; i++) {
                    rot.vz = 0;
                    v.vx = rand_around(128);
                    v.vy = rand_below(256) + 32;
                    v.vz = 0;
                    rot.vx = rand_below(256) + 64;
                    rot.vy = work->ctrl.rot.vy + rand_around(1024);
                    RotMatrixYXZ_gte(&rot, &m);
                    ApplyMatrixSV(&m, &v, &work->smoke_step[i]);
                    work->smoke[i] = work->ctrl.pos;
                }
            }
        }
    } else {
        if (++work->dead >= 10) {
            rot.vx = rand_below(1024);
            rot.vy = rand_below(2048);
            rot.vz = 0;
            geom_place(&work->ctrl.pos, &rot);
            ReadRotMatrix(&m);
            if (!(work->dead & 7)) {
                spark_new(&m, rand_below(2));
            }
            if (work->dead % 12 == 0) {
                spark2_new(&m);
            }
        }
        work->body.objs->flags |= 0x80;
        work->arm.objs->flags |= 0x80;
        camera2_shade(work->lamp, work->lamp_tex, 0, 0, 0);
        for (i = 0; i < 8; i++) {
            work->smoke_step[i].vy -= 15;
            work->smoke[i].vx += work->smoke_step[i].vx;
            work->smoke[i].vy += work->smoke_step[i].vy;
            work->smoke[i].vz += work->smoke_step[i].vz;
            shotfx_smoke(&work->smoke[i]);
        }
        if (work->dead >= 40) {
            GV_DestroyActor(&work->head);
        }
    }
    if (work->on) {
        camera2_state(work);
        work->lamp->flags &= ~0x100;
    } else {
        work->lamp->flags |= 0x100;
    }
}

// 'p' moved by (0, 25, 450); the arm drawn back by (0, -25, -450), turned with it about y only. Home is the turn,
// its vx 512 at most.
int camera2_init_options(camera2_work *work, int name, int map)
{
    unsigned char *opt;

    if ((opt = GCL_GetOption('m'))) {
        work->mode = parse_int(opt);
    } else {
        work->mode = 0;
    }
    work->mode = 0;
    if ((opt = GCL_GetOption('l'))) {
        work->range = parse_int(opt);
    } else {
        work->range = 0;
    }
    if ((opt = GCL_GetOption('w'))) {
        work->width = parse_int(opt);
        if (work->width > 512) {
            work->width = 512;
        }
    } else {
        work->width = 0;
    }
    if ((opt = GCL_GetOption('x'))) {
        work->limit = parse_int(opt);
        if (work->limit > 1024) {
            work->limit = 1024;
        }
    } else {
        work->limit = 0;
    }
    work->ctrl.pos.vx += 0;
    work->ctrl.pos.vy += 25;
    work->ctrl.pos.vz += 450;
    work->arm_rot = work->ctrl.rot;
    work->home = work->arm_rot;
    if (work->home.vx > 512) {
        work->home.vx = 512;
    }
    work->arm_rot.vx = 0;
    camera2_shade(work->lamp, work->lamp_tex, 0, 255, 0);
    if ((opt = GCL_GetOption('r'))) {
        work->n_route = camera2_parse_vectors(opt, work->route);
        work->f1BE = 0;
    } else {
        work->n_route = 0;
    }
    if (GCL_GetOption('o')) {
        work->on = 0;
    } else {
        work->on = 1;
    }
    if (work->mode == 2) {
        work->f240 = work->route[0];
    }
    work->state = 0;
    if (work->mode == 2) {
        work->sub = 3;
    } else {
        work->sub = 1;
    }
    work->time = 0;
    work->vibrate = 0;
    if (work->on) {
        work->hittable = 0;
    } else {
        work->hittable = 1;
    }
    return 0;
}

int camera2_init_arm(camera2_work *work)
{
    object_init(&work->arm, name_code(camera2_arm_model), 813, 0);
    GM_ConfigObjectLight(&work->arm, work->arm_light);
    work->arm_offset.vx = 0;
    work->arm_offset.vy = -25;
    work->arm_offset.vz = -450;
    return 0;
}

// The lamp: a quad of tex in shade, blended.
void camera2_quad(POLY_FT4 *p, dg_texture *tex, int shade)
{
    int u;
    int v;
    int w;
    int h;

    setPolyFT4(p);
    setRGB0(p, shade, shade, shade);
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

int camera2_init_prim(camera2_work *work)
{
    dg_prim *prim;
    dg_texture *tex;

    work->lamp_vert.vx = 50;
    work->lamp_vert.vy = 300;
    work->lamp_vert.vz = 350;
    prim = camera2_get_prim(1042, 1, 0, &work->lamp_vert, camera2_lamp_rect);
    work->lamp = prim;
    if (!prim) {
        return -1;
    }
    prim->ot_offset = 500;
    tex = text_get(name_code(camera2_lamp_texture));
    work->lamp_tex = tex;
    if (!tex) {
        return -1;
    }
    camera2_quad((POLY_FT4 *)prim->packs[0], tex, 128);
    camera2_quad((POLY_FT4 *)prim->packs[1], tex, 100);
    return 0;
}

// 'n' is read and not kept.
int camera2_init(camera2_work *work, int name, int map)
{
    control *ctrl;
    gm_object *obj;
    unsigned char *opt;

    ctrl = &work->ctrl;
    if (InitControl(ctrl, name, map) < 0) {
        return -1;
    }
    GM_ConfigControlString(ctrl, GCL_GetOption('p'), GCL_GetOption('d'));
    GM_ConfigControlAttribute(ctrl, 13);
    GM_ConfigControlHazard(ctrl, -1, -2, -1);
    ctrl->step = zero_vector;
    obj = &work->body;
    if ((opt = GCL_GetOption('n'))) {
        parse_int(opt);
    }
    object_init(obj, name_code(camera2_body_model), 813, 0);
    work->body.objs->rots = work->rots;
    GM_ConfigObjectLight(obj, work->light);
    GM_ConfigObjectStep(obj, &ctrl->step);
    work->lens_off.vx = 0;
    work->lens_off.vy = 175;
    work->lens_off.vz = 600;
    camera2_init_arm(work);
    camera2_init_prim(work);
    work->target = target_alloc();
    if (work->target) {
        target_set(work->target, 21, 2, &camera2_size);
        return 0;
    }
    return -1;
}

void camera2_die(camera2_work *work)
{
    dg_prim *prim;

    control_free(&work->ctrl);
    GM_FreeObject(&work->body);
    GM_FreeObject(&work->arm);
    prim = work->lamp;
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
    GM_FreeTarget(work->target);
}

void *camera2_new(int name, int map)
{
    camera2_work *work;

    work = actor_new(4, sizeof(camera2_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)camera2_act, (actor_routine)camera2_die, camera2_file);
        if (camera2_init(work, name, map) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        camera2_init_options(work, name, map);
    }
    return work;
}

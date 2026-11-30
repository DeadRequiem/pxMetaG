// Surveillance camera: sweeps 'x' either side of its turn; seeing the player within 'w' and 'l' it calls the alert
// (command.c), then follows the player while the alert lasts. A blast destroys it.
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
#include "message.h"
#include "gamed.h"
#include "mts_new.h"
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
    SVECTOR lamp_vert;                  // the lamp's place on the body
    char unknown_18C[8];
    dg_prim *lamp;
    dg_texture *lamp_tex;
    short n_route;                      // 'r' vectors read (not read again by this file)
    short f19E;                         // 0 with 'r' (not read by this file)
    SVECTOR route[3];                   // 'r'
    SVECTOR f1B8;                       // 0, 175, 600 (not read by this file)
    SVECTOR home;                       // the turn it sweeps about
    int walls;                          // 'h': walls block its view
    target *target;
    SVECTOR seen_pos;                   // the player's place when first seen, while gamed_flags has 0x1000
    int seen_dir;                       // and the player's turn
    int noticed;                        // 1 while the player is in view
    int state;                          // 0 watching, 1 the alert, 2 the evasion, 3 chaff
    char unknown_1E4[4];
    int sub;
    unsigned int time;
    int dead;                           // frames since it was destroyed
    SVECTOR last_rot;                   // the turn a frame before
    SVECTOR smoke_step[8];
    SVECTOR smoke[8];
    unsigned short mode;                // 'm' is read, then 0 kept; 2 would copy route[0] to [1] and start at sub 3
    unsigned short range;               // 'l'
    unsigned short width;               // 'w': half the view's width, 512 at most
    unsigned short limit;               // 'x': how far it turns from home, 1024 at most; under 8 it holds still
    short on;                           // messages 0x0DD2 ("go in") on, 0xD5CC ("come out") off
    unsigned short sound_vbl;           // the vertical-blank count at the last sweep sound
    short f288;                         // 1 (not read by this file)
    short sound;                        // messages 0x2761 on, 0xED7F off
    int proc;                           // 'e': run when destroyed (-1)
} camera_work;

extern int GM_GameStatus;
extern int map_shown;
extern SVECTOR gamed_player_pos;
extern SVECTOR zero_vector;
// In each stage's data:
extern short camera_lamp_rect[4];       // 120, 120, 240, 240
extern SVECTOR camera_size;             // 300, 300, 300
extern unsigned char camera_body_model[]; // "s_camera"
extern unsigned char camera_arm_model[]; // "cam_arm"
extern unsigned char camera_lamp_texture[]; // "camera_l"
extern char camera_file[];              // "camera.c"

void explosion_medium(SVECTOR *pos);    // explosion.c's
void *spark2_new(MATRIX *m);

static __inline__ dg_prim *camera_get_prim(int flags, int n, int chanl, SVECTOR *v, void *extra)
{
    dg_prim *prim;

    prim = prim_make(flags, n, chanl, v, extra);
    if (prim) {
        chanl_queue_prim(prim);
        prim->groups = GM_CurrentMap;
    }
    return prim;
}

void camera_shade(dg_prim *prim, dg_texture *tex, int r, int g, int b)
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
int camera_parse_vectors(unsigned char *opt, SVECTOR *out)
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
void camera_face(SVECTOR *a, SVECTOR *b, SVECTOR *rot)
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

// Whether it sees the player (never under the stealth camouflage). While gamed_flags has 0x1000, outside the
// alert, a player just seen, or still at the place and turn first seen, is answered 0.
int camera_sees(camera_work *work)
{
    SVECTOR rot;
    control *ctrl;
    int dy;
    int dx;

    if (var_link[15] == 10 || !(work->ctrl.map->bits & map_shown)) {
        work->noticed = 0;
        return 0;
    }
    ctrl = &work->ctrl;
    camera_face(&ctrl->pos, &gamed_player_pos, &rot);
    dy = angle_dist(rot.vy, work->ctrl.rot.vy);
    dx = angle_dist(rot.vx, work->ctrl.rot.vx);
    if (dx > work->width || dy > work->width || vec_distance(&ctrl->pos, &gamed_player_pos) > work->range
        || (work->walls && line_test(work->ctrl.map->hzd, &ctrl->pos, &gamed_player_pos, 15, 2))) {
        work->noticed = 0;
        return 0;
    }
    if (command_alert_phase != 1 && (gamed_flags & 0x1000)) {
        if (!work->noticed) {
            work->seen_pos = gamed_player_pos;
            work->seen_dir = control_list[0]->rot.vy;
            work->noticed = 1;
            return 0;
        }
        if (vec_distance(&work->seen_pos, &gamed_player_pos) < 50 && work->seen_dir == control_list[0]->rot.vy) {
            work->noticed = 1;
            return 0;
        }
    }
    work->noticed = 1;
    return 1;
}

// rot kept within limit of home about y; with limit under 8 rot.vx is home's, else 768 at most.
void camera_clamp(SVECTOR *home, SVECTOR *rot, int limit)
{
    int d;

    if (limit < 8) {
        rot->vx = home->vx;
    } else if (rot->vx > 768) {
        rot->vx = 768;
    }
    d = angle_diff_signed(home->vy, rot->vy);
    if (d > limit) {
        rot->vy = (home->vy + limit) & 0xFFF;
    } else if (d < -limit) {
        rot->vy = (home->vy - limit) & 0xFFF;
    }
}

void camera_aim(camera_work *work)
{
    camera_face(&work->ctrl.pos, &gamed_player_pos, &work->ctrl.turn);
    camera_clamp(&work->home, &work->ctrl.turn, work->limit);
}

void camera_aim_now(camera_work *work)
{
    camera_face(&work->ctrl.pos, &gamed_player_pos, &work->ctrl.turn);
    camera_clamp(&work->home, &work->ctrl.turn, work->limit);
    work->ctrl.rot = work->ctrl.turn;
}

// Red, a sound, and at frame 15 the "!" and the alarm (command_alarm); 1 at frame 35, the alert started.
int camera_spot(camera_work *work)
{
    unsigned int t;

    t = work->time;
    if (!t) {
        sound_play_at(&work->ctrl.pos, 95);
        camera_shade(work->lamp, work->lamp_tex, 255, 0, 0);
    }
    camera_aim(work);
    if (t == 15) {
        command_alarm(&work->ctrl.pos, 32);
        mark_show(&work->body.objs->parts[0].world, 0);
        command_vibrate_time = 10;
        camera_aim_now(work);
    }
    if (t == 35) {
        command_set_level_floor(255);
        command_target_player();
        return 1;
    }
    work->time++;
    return 0;
}

// A sweep's sound, 13 vertical blanks apart at least.
void camera_sweep_sound(camera_work *work)
{
    if (mts_get_vbl_count() - work->sound_vbl >= 13) {
        if (work->sound) {
            sound_play_at(&work->ctrl.pos, 94);
        }
        work->sound_vbl = mts_get_vbl_count();
    }
}

// After 60 frames, a step of the sweep each frame; 1 once at the limit.
int camera_sweep_add(camera_work *work)
{
    if (work->time > 60) {
        if (!(work->time & 3)) {
            camera_sweep_sound(work);
        }
        if (work->limit < 8) {
            return 0;
        }
        work->ctrl.turn.vy = (work->ctrl.turn.vy + 8) & 0xFFF;
        if (angle_dist(work->home.vy, work->ctrl.turn.vy) >= work->limit) {
            return 1;
        }
    }
    work->time++;
    return 0;
}

int camera_sweep_sub(camera_work *work)
{
    if (work->time > 60) {
        if (!(work->time & 3)) {
            camera_sweep_sound(work);
        }
        if (work->limit < 8) {
            return 0;
        }
        work->ctrl.turn.vy = (work->ctrl.turn.vy - 8) & 0xFFF;
        if (angle_dist(work->home.vy, work->ctrl.turn.vy) >= work->limit) {
            return 1;
        }
    }
    work->time++;
    return 0;
}

// Every 64 frames (and up to 15 more) a new turn at random within limit; a sound while it turns.
void camera_wander(camera_work *work)
{
    control *ctrl;
    int dx;
    int dy;
    int r;
    int y;

    ctrl = &work->ctrl;
    if (!(work->time & 0x3F)) {
        work->time += rand_below(16);
        work->ctrl.interp = 48;
        r = rand_below(2048);
        y = work->home.vy - 1024;
        work->ctrl.turn.vy = (y + r) & 0xFFF;
        work->ctrl.turn.vx = rand_below(768);
        camera_clamp(&work->home, &work->ctrl.turn, work->limit);
        work->last_rot.vx = work->ctrl.rot.vx;
        work->last_rot.vy = work->ctrl.rot.vy;
    }
    dx = angle_dist(work->last_rot.vx, work->ctrl.rot.vx);
    dy = angle_dist(work->last_rot.vy, work->ctrl.rot.vy);
    if (dx >= 17 || dy >= 17) {
        if (work->sound) {
            sound_play_at(&ctrl->pos, 94);
        }
    }
    work->last_rot.vx = ctrl->rot.vx;
    work->last_rot.vy = ctrl->rot.vy;
    work->time++;
}

// camera_wander under chaff, with its own sound.
void camera_jam_wander(camera_work *work)
{
    control *ctrl;
    int dx;
    int dy;
    int r;
    int y;

    ctrl = &work->ctrl;
    if (!(work->time & 0x3F)) {
        work->time += rand_below(16);
        work->ctrl.interp = 48;
        r = rand_below(2048);
        y = work->home.vy - 1024;
        work->ctrl.turn.vy = (y + r) & 0xFFF;
        work->ctrl.turn.vx = rand_below(768);
        camera_clamp(&work->home, &work->ctrl.turn, work->limit);
        work->last_rot.vx = work->ctrl.rot.vx;
        work->last_rot.vy = work->ctrl.rot.vy;
    }
    dx = angle_dist(work->last_rot.vx, work->ctrl.rot.vx);
    dy = angle_dist(work->last_rot.vy, work->ctrl.rot.vy);
    if (dx >= 17 || dy >= 17) {
        if (work->sound) {
            sound_play_at(&ctrl->pos, 109);
        }
    }
    work->last_rot.vx = ctrl->rot.vx;
    work->last_rot.vy = ctrl->rot.vy;
    work->time++;
}

// Turns back home; 1 once there and 97 frames have passed.
int camera_return_home(camera_work *work)
{
    control *ctrl;
    SVECTOR *turn;
    SVECTOR *home;
    int d;
    int dx;
    int dy;

    ctrl = &work->ctrl;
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
    dx = angle_dist(work->last_rot.vx, ctrl->rot.vx);
    dy = angle_dist(work->last_rot.vy, ctrl->rot.vy);
    if (dx >= 17 || dy >= 17) {
        if (work->sound) {
            sound_play_at(&work->ctrl.pos, 94);
        }
    }
    work->last_rot.vx = ctrl->rot.vx;
    work->last_rot.vy = ctrl->rot.vy;
    work->time++;
    return 0;
}

// Sweeping (sub 1 and 2; 3 starts the sweep over), spotting the player (5) or turning back (7).
void camera_watch(camera_work *work)
{
    switch (work->sub) {
    case 1:
        if (camera_sweep_add(work)) {
            work->sub = 2;
            work->time = 0;
        }
        if (camera_sees(work)) {
            work->sub = 5;
            work->time = 0;
        }
        break;
    case 2:
        if (camera_sweep_sub(work)) {
            work->sub = 1;
            work->time = 0;
        }
        if (camera_sees(work)) {
            work->sub = 5;
            work->time = 0;
        }
        break;
    case 3:
        work->sub = 1;
        work->time = 0;
        break;
    case 5:
        if (camera_spot(work)) {
            work->state = 1;
            work->sub = 4;
            work->time = 0;
            return;
        }
        break;
    case 7:
        if (camera_return_home(work)) {
            if (work->mode == 2) {
                work->sub = 3;
            } else {
                work->sub = 1;
            }
            work->time = 0;
            camera_shade(work->lamp, work->lamp_tex, 0, 255, 0);
        }
        break;
    }
    if (command_alert_phase == 1) {
        work->state = 1;
        work->sub = 0;
        work->time = 0;
        camera_shade(work->lamp, work->lamp_tex, 255, 0, 0);
    }
    if (GM_GameStatus & 1) {
        work->state = 3;
        work->sub = 6;
        work->time = 0;
        camera_shade(work->lamp, work->lamp_tex, 255, 255, 0);
    }
}

// The alert: seeing the player it follows them and keeps the alert's level up and its target on them.
void camera_alert(camera_work *work)
{
    switch (work->sub) {
    case 4:
        camera_aim(work);
        command_set_level_floor(255);
        command_target_player();
        if (!camera_sees(work)) {
            work->sub = 0;
        }
        break;
    case 0:
        if (camera_sees(work)) {
            work->sub = 4;
        }
        break;
    }
    if (command_alert_phase != 1) {
        work->state = 2;
        work->sub = 6;
        work->time = 0;
        camera_shade(work->lamp, work->lamp_tex, 255, 255, 0);
    }
    if (GM_GameStatus & 1) {
        work->state = 3;
        work->sub = 6;
        work->time = 0;
        camera_shade(work->lamp, work->lamp_tex, 255, 255, 0);
    }
}

// The evasion: it wanders until the alert is over; seeing the player it calls the alert again.
void camera_search(camera_work *work)
{
    if (work->sub == 6) {
        camera_wander(work);
        if (command_alert_phase == 0) {
            work->state = 0;
            work->sub = 7;
            work->time = 0;
        }
    }
    if (camera_sees(work)) {
        command_set_level_floor(255);
        command_target_player();
        command_vibrate_time = 10;
        command_alarm(&work->ctrl.pos, 32);
        mark_show(&work->body.objs->parts[0].world, 0);
        camera_aim_now(work);
        work->state = 1;
        work->sub = 4;
        work->time = 0;
        camera_shade(work->lamp, work->lamp_tex, 255, 0, 0);
    } else if (command_alert_phase == 1) {
        work->state = 1;
        work->sub = 0;
        work->time = 0;
        camera_shade(work->lamp, work->lamp_tex, 255, 0, 0);
    }
    if (GM_GameStatus & 1) {
        work->state = 3;
        work->sub = 6;
        work->time = 0;
        camera_shade(work->lamp, work->lamp_tex, 255, 255, 0);
    }
}

// Under chaff it wanders; after, it goes on as the alert's phase is.
void camera_jammed(camera_work *work)
{
    if (work->sub == 6) {
        if (GM_GameStatus & 1) {
            camera_jam_wander(work);
        } else {
            switch (command_alert_phase) {
            case 0:
                work->state = 0;
                work->sub = 7;
                work->time = 0;
                break;
            case 1:
                work->state = 1;
                work->sub = 0;
                work->time = 0;
                camera_shade(work->lamp, work->lamp_tex, 255, 0, 0);
                break;
            case 2:
                work->state = 2;
                work->sub = 6;
                work->time = 0;
                camera_shade(work->lamp, work->lamp_tex, 255, 255, 0);
                break;
            }
        }
    }
}

void camera_state(camera_work *work)
{
    switch (work->state) {
    case 0:
        camera_watch(work);
        break;
    case 1:
        camera_alert(work);
        break;
    case 2:
        camera_search(work);
        break;
    case 3:
        camera_jammed(work);
        break;
    }
}

void camera_radar_dir(camera_work *work)
{
    work->ctrl.radar[0] = work->ctrl.rot.vy;
}

// Destroyed: smoke, and from frame 10 sparks on every 8th and every 12th frame; it ends at frame 40.
void camera_dead(camera_work *work)
{
    MATRIX m;
    SVECTOR rot;
    int i;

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
    camera_shade(work->lamp, work->lamp_tex, 0, 0, 0);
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

// The first message's code, or -1.
// Not built: kept as assembly until it matches (open-items.md).
int camera_messages(camera_work *work)
{
    message *msg;
    int code;

    if (message_receive(work->ctrl.name, &msg) <= 0) {
        return -1;
    }
    code = msg->data[0];
    if (code == 0xD5CC) {
        work->on = 0;
        work->ctrl.attribute &= ~4;
    } else if (code == 0x0DD2) {
        work->on = 1;
        work->ctrl.attribute |= 4;
    } else if (code == 0x2761) {
        work->sound = 1;
    } else if (code == 0xED7F) {
        work->sound = 0;
    }
    return code;
}

// Off, it is still drawn and hit, but its lamp and radar cone are not shown and it does not look.
void camera_act(camera_work *work)
{
    MATRIX m;
    SVECTOR rot;
    SVECTOR v;
    control *ctrl;
    target *t;
    int i;

    camera_messages(work);
    ctrl = &work->ctrl;
    if (!work->dead) {
        GM_ActControl(ctrl);
        object_act(&work->body);
        geom_read_matrix_2(&work->lamp->world);
        if (work->body.objs->on_screen) {
            DG_GetLightMatrix2(&ctrl->pos, work->light);
        }
        t = work->target;
        GM_MoveTarget(t, &ctrl->pos);
        if (t->damaged & 4) {
            if (t->hit_kind != 2) {
                t->taken = 0;
                t->damaged = 0;
            } else {
                if (work->proc >= 0) {
                    GCL_ExecProc(work->proc, 0);
                }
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
        camera_dead(work);
    }
    if (work->on) {
        camera_state(work);
        camera_radar_dir(work);
        work->lamp->flags &= ~0x100;
        work->ctrl.attribute |= 4;
    } else {
        work->lamp->flags |= 0x100;
        work->ctrl.attribute &= ~4;
    }
}

void camera_init_radar(camera_work *work)
{
    work->ctrl.attribute |= 0x2000;
    work->ctrl.radar[0] = 0;
    work->ctrl.radar[1] = work->range;
    work->ctrl.radar[2] = work->width * 2;
    work->ctrl.radar[3] = 0;
}

// 'p' moved by (0, 25, 450); the arm drawn back by (0, -25, -450), turned with it about y only. Home is the turn,
// its vx 512 at most.
int camera_init_options(camera_work *work, int name, int map)
{
    unsigned char *opt;
    SVECTOR *rot;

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
    work->walls = 0;
    if (GCL_GetOption('h')) {
        work->walls = 1;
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
    rot = &work->arm_rot;
    work->arm_rot.vx = 0;
    camera_shade(work->lamp, work->lamp_tex, 0, 255, 0);
    geom_place(&work->ctrl.pos, rot);
    geom_move(&work->arm_offset);
    object_act(&work->arm);
    if ((opt = GCL_GetOption('r'))) {
        work->n_route = camera_parse_vectors(opt, work->route);
        work->f19E = 0;
    } else {
        work->n_route = 0;
    }
    if (work->mode == 2) {
        work->route[1] = work->route[0];
    }
    if (GCL_GetOption('e')) {
        work->proc = parse_int(parse_next());
    } else {
        work->proc = -1;
    }
    camera_init_radar(work);
    work->state = 0;
    if (work->mode == 2) {
        work->sub = 3;
    } else {
        work->sub = 1;
    }
    work->time = 0;
    work->dead = 0;
    return 0;
}

int camera_init_arm(camera_work *work)
{
    object_init(&work->arm, name_code(camera_arm_model), 877, 0);
    GM_ConfigObjectLight(&work->arm, work->arm_light);
    DG_GetLightMatrix2(&work->ctrl.pos, work->arm_light);
    work->arm_offset.vx = 0;
    work->arm_offset.vy = -25;
    work->arm_offset.vz = -450;
    return 0;
}

// The lamp: a quad of tex in shade, blended.
void camera_quad(POLY_FT4 *p, dg_texture *tex, int shade)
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

int camera_init_prim(camera_work *work)
{
    dg_prim *prim;
    dg_texture *tex;

    work->lamp_vert.vx = 50;
    work->lamp_vert.vy = 300;
    work->lamp_vert.vz = 350;
    prim = camera_get_prim(1042, 1, 0, &work->lamp_vert, camera_lamp_rect);
    work->lamp = prim;
    if (!prim) {
        return -1;
    }
    prim->ot_offset = 500;
    tex = text_get(name_code(camera_lamp_texture));
    work->lamp_tex = tex;
    if (!tex) {
        return -1;
    }
    camera_quad((POLY_FT4 *)prim->packs[0], tex, 128);
    camera_quad((POLY_FT4 *)prim->packs[1], tex, 100);
    return 0;
}

// 'n' is read and not kept.
int camera_init(camera_work *work, int name, int map)
{
    control *ctrl;
    gm_object *obj;
    unsigned char *opt;

    ctrl = &work->ctrl;
    if (InitControl(ctrl, name, map) < 0) {
        return -1;
    }
    GM_ConfigControlString(ctrl, GCL_GetOption('p'), GCL_GetOption('d'));
    GM_ConfigControlAttribute(ctrl, 73);
    GM_ConfigControlHazard(ctrl, -1, -2, -1);
    ctrl->step = zero_vector;
    obj = &work->body;
    if ((opt = GCL_GetOption('n'))) {
        parse_int(opt);
    }
    object_init(obj, name_code(camera_body_model), 813, 0);
    work->body.objs->rots = work->rots;
    GM_ConfigObjectLight(obj, work->light);
    GM_ConfigObjectStep(obj, &ctrl->step);
    DG_GetLightMatrix2(&ctrl->pos, work->light);
    work->f1B8.vx = 0;
    work->f1B8.vy = 175;
    work->f1B8.vz = 600;
    camera_init_arm(work);
    camera_init_prim(work);
    work->target = target_alloc();
    if (work->target) {
        target_set(work->target, 20, 2, &camera_size);
        work->on = 1;
        work->sound_vbl = 0;
        work->f288 = 1;
        work->sound = 1;
        return 0;
    }
    return -1;
}

void camera_die(camera_work *work)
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

void *camera_new(int name, int map)
{
    camera_work *work;

    work = actor_new(4, sizeof(camera_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)camera_act, (actor_routine)camera_die, camera_file);
        if (camera_init(work, name, map) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        camera_init_options(work, name, map);
    }
    return work;
}

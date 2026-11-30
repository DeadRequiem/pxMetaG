// Gun camera: sweeps 'x' either side of its turn ('m' 1) or holds still. Seeing the player or a steered Nikita
// missile within 'w' and 'l', it turns its light red and fires bursts ('g'); chaff sets it wandering.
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
#include "bullet.h"
#include "rmissile.h"
#include "shotfx.h"
#include "mark.h"
#include "sound.h"
#include "message.h"
#include "gamed.h"
#include "gvd.h"
#include "gcl.h"
#include "util.h"

typedef struct {
    actor head;
    control ctrl;
    gm_object_full gun;                 // turns with ctrl
    MATRIX gun_light[2];
    MATRIX arm_matrix;                  // where 'p' and 'd' put the camera, before 'r'
    target *target;
    char unknown_1E4[16];
    gm_object_full arm;
    MATRIX arm_light[2];
    SVECTOR light_vert;                 // the light's place on the gun
    char unknown_320[8];
    dg_prim *light;
    dg_texture *light_tex;
    SVECTOR home;                       // the turn it sweeps about
    SVECTOR muzzle;
    int state;                          // 0 watching, 1 firing, 2 turning back, 3 jammed
    int sub;
    int frames;                         // while firing
    int time;
    int firing;                         // 1 the frame it fires
    int shots;                          // of this burst
    int pause;                          // after a burst, counted every 4th frame
    int dead;                           // frames since it was destroyed
    int mode;                           // 'm': 1 sweeps, else holds still
    int range;                          // 'l' (65535)
    int view;                           // 'w': half the view's width (512)
    int limit;                          // 'x': how far it turns from home (512)
    int burst;                          // 'g' first (1)
    int pause_max;                      // 'g' second (30)
    int map;
    SVECTOR smoke_step[2];
    SVECTOR smoke[2];
    int seen;                           // the target it saw last, or -1
    int has_target[3];                  // the third not set by this file (0)
    SVECTOR targets[3];                 // the player; the missile, else the player; the third not set (0, 0, 0)
    int at_missile;                     // 1 while counting down to blowing up the missile
    int missile_wait;
    int guarded;                        // frames left of 'o''s guard
    int jam;                            // the wander's phase under chaff, -1 none
    int proc;                           // 'e': run when destroyed (-1)
    int thermal;                        // 1 while drawn for the thermal goggles
    int name;
    int wait_min;                       // 'a': frames before it blows up the missile (2 at least)
    int wait_rand;                      // 'b': and up to this many more (2 at least)
    int guard;                          // 'o' given
    int rumble;                         // frames left
    int radar;                          // 1 unless 'n'
    SVECTOR colour_want;                // the light's colour, faded to
    SVECTOR colour;
    int sound;
    int sight;                          // 0 sees nothing
    int hidden;                         // 1 once hidden
    int stopped;
    int frame_offset;                   // the cameras made before it: spreads their looks over 4 frames
} guncame_work;

extern int GM_GameStatus;
extern int map_shown;
extern int gamed_motor_on;
extern int gamed_motor_level;
extern SVECTOR gamed_player_pos;
extern SVECTOR zero_vector;
// In each stage's data:
extern int guncame_count;               // cameras made
extern int guncame_exploding;           // 1 from one blowing up to any one's die
extern int guncame_destroyed;           // cameras destroyed
extern int guncame_alarm_wait;          // frames before the alarm sounds again
extern short guncame_light_rect[4];     // 80, 80, 160, 160
extern SVECTOR guncame_size;            // 300, 300, 300
extern SVECTOR guncame_recoil;          // 0, -80, 0
extern SVECTOR guncame_gun_offset;      // 0, -150, -400
extern unsigned char guncame_kill[];    // "kill"
extern unsigned char guncame_oto_ireru[]; // "oto ireru" (sound on) in Japanese, EUC-JP
extern unsigned char guncame_oto_kiru[]; // "oto kiru" (sound off)
extern unsigned char guncame_shiryoku_modosu[]; // "shiryoku modosu" (sight back)
extern unsigned char guncame_shiryoku_nakusu[]; // "shiryoku nakusu" (sight lost)
extern unsigned char guncame_shori_saikai[]; // "shori saikai" (resume)
extern unsigned char guncame_shori_teishi[]; // "shori teishi" (stop)
extern unsigned char guncame_light_texture[]; // "camera_l"
extern unsigned char guncame_gun_model[]; // "gca_gun"
extern unsigned char guncame_arm_model[]; // "gca_arm"
extern char guncame_file[];             // "guncame.c"

void explosion_small(SVECTOR *pos);     // explosion.c's
void *spark2_new(MATRIX *m);

static __inline__ dg_prim *guncame_get_prim(int flags, int n, int chanl, SVECTOR *v, void *extra)
{
    dg_prim *prim;

    prim = prim_make(flags, n, chanl, v, extra);
    if (prim) {
        chanl_queue_prim(prim);
        prim->groups = GM_CurrentMap;
    }
    return prim;
}

// Which of the n codes the messages to name brought last, or -1.
int guncame_message_which(unsigned short name, int n, unsigned short *codes)
{
    message *msg;
    int count;
    int found;
    int code;
    int i;

    count = message_receive(name, &msg);
    found = -1;
    for (; count > 0; count--, msg++) {
        code = msg->data[0];
        for (i = 0; i < n; i++) {
            if (code == codes[i]) {
                found = i;
            }
        }
    }
    return found;
}

void guncame_muzzle(guncame_work *work)
{
    SVECTOR v;

    v.vx = 0;
    v.vy = 200;
    v.vz = 900;
    geom_place(&work->ctrl.pos, &work->ctrl.rot);
    geom_transform(&v, &v, 1);
    work->muzzle = v;
}

void guncame_targets(guncame_work *work)
{
    work->has_target[0] = 1;
    work->targets[0] = gamed_player_pos;
    if (rmissile.guided == 1) {
        work->has_target[1] = 1;
        work->targets[1] = rmissile.pos;
    } else {
        work->targets[1] = gamed_player_pos;
        work->has_target[1] = 0;
        Nik_Blast = 0;
        work->at_missile = 0;
    }
}

void guncame_shade(dg_prim *prim, dg_texture *tex, int r, int g, int b)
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

void guncame_colour(guncame_work *work, int r, int g, int b)
{
    work->colour_want.vx = r;
    work->colour_want.vy = g;
    work->colour_want.vz = b;
}

// The script's next vectors into out, while there are any; how many.
int guncame_parse_vectors(unsigned char *opt, SVECTOR *out)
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

// rot faces from a towards b (vx and vy).
void guncame_face(SVECTOR *a, SVECTOR *b, SVECTOR *rot)
{
    SVECTOR d;
    int y;

    vec_sub(b, a, &d);
    rot->vy = ratan2(d.vx, d.vz) & 0xFFF;
    y = d.vy;
    d.vy = 0;
    rot->vx = (ratan2(vec_length(&d), y) & 0xFFF) - 1024;
}

// Whether it sees a target: the first in view of the three, from the missile under the stealth camouflage, into
// seen (-1 none). The third seen is answered 0, seen set all the same.
int guncame_sees(guncame_work *work)
{
    SVECTOR rot;
    control *ctrl;
    int found;
    int i;
    int dy;
    int dx;

    ctrl = &work->ctrl;
    if (work->sight && !work->hidden) {
        GM_ConfigControlAttribute(ctrl, 79);
        work->ctrl.attribute |= 0x2000;
    } else {
        GM_ConfigControlAttribute(ctrl, 3);
        return 0;
    }
    if (gamed_flags & 2) {
        return 0;
    }
    i = 0;
    if (var_link[15] == 10) {                                   // the stealth camouflage
        if (!work->has_target[1]) {
            return 0;
        }
        i = 1;
    }
    work->seen = -1;
    do {
        guncame_face(&work->ctrl.pos, &work->targets[i], &rot);
        found = 0;
        dy = angle_dist(rot.vy, work->ctrl.rot.vy);
        dx = angle_dist(rot.vx, work->ctrl.rot.vx);
        if (dx <= work->view && dy <= work->view && vec_distance(&work->ctrl.pos, &work->targets[i]) <= work->range
            && !line_test(work->ctrl.map->hzd, &work->ctrl.pos, &work->targets[i], 15, 0)) {
            found = 1;
            work->seen = i;
        }
        i++;
        if (i == 3) {
            return 0;
        }
    } while (!found);
    return 1;
}

// One shot, its damage by var_link[1] (0 while GM_GameStatus has any of 0xD0000000). Once the missile is seen,
// 'a' and up to 'b' - 1 more shots later it sets Nik_Blast if it sees a target then.
void guncame_shoot(guncame_work *work)
{
    MATRIX m;

    Nik_Blast = 0;
    guncame_muzzle(work);
    if (!work->at_missile && (work->seen == 1 || work->seen == 2)) {
        work->at_missile = 1;
        work->missile_wait = rand_below(4096) % work->wait_rand + work->wait_min;
        Nik_Blast = 0;
    }
    if (work->at_missile == 1) {
        if (--work->missile_wait == 0 && guncame_sees(work)) {
            Nik_Blast = 1;
        }
        if (work->missile_wait < 0) {
            Nik_Blast = 0;
            work->at_missile = 0;
        }
    }
    geom_place(&work->muzzle, &work->ctrl.rot);
    ReadRotMatrix(&m);
    if (GM_GameStatus & 0xD0000000) {
        bullet_new_full(0x100, &m, 0, 1, 0, 30, 0, work->range, 2000);
    } else {
        switch (var_link[1]) {
        case 0:
            bullet_new_full(0x100, &m, 0, 1, 0, 30, 80, work->range, 2000);
            break;
        case 1:
            bullet_new_full(0x100, &m, 0, 1, 0, 30, 120, work->range, 2000);
            break;
        case 2:
            bullet_new_full(0x100, &m, 0, 1, 0, 30, 120, work->range, 2000);
            break;
        default:
            bullet_new_full(0x100, &m, 0, 1, 0, 30, 160, work->range, 2000);
            break;
        }
    }
    shotfx_shot_at(&work->muzzle, &work->ctrl.rot);
}

// rot kept within the limit of want.
void guncame_clamp(SVECTOR *want, SVECTOR *rot, guncame_work *work)
{
    int d;

    d = angle_diff_signed(want->vy, rot->vy);
    if (d > work->limit) {
        rot->vy = (want->vy + work->limit) & 0xFFF;
    } else if (d < -work->limit) {
        rot->vy = (want->vy - work->limit) & 0xFFF;
    }
    d = angle_diff_signed(want->vx, rot->vx);
    if (d > work->limit) {
        rot->vx = (want->vx + work->limit) & 0xFFF;
    } else if (d < -work->limit) {
        rot->vx = (want->vx - work->limit) & 0xFFF;
    }
}

void guncame_aim(guncame_work *work)
{
    guncame_face(&work->ctrl.pos, &work->targets[work->seen], &work->ctrl.turn);
    guncame_clamp(&work->home, &work->ctrl.turn, work);
}

// After 60 frames, a step of the sweep each frame; 1 once past the limit.
int guncame_sweep_add(guncame_work *work)
{
    if (work->time > 60) {
        if (work->sound) {
            sound_play_at(&work->ctrl.pos, 94);
        }
        work->ctrl.turn.vy = (work->ctrl.turn.vy + 8) & 0xFFF;
        if (angle_dist(work->home.vy, work->ctrl.turn.vy) > work->limit) {
            return 1;
        }
    }
    work->time++;
    return 0;
}

int guncame_sweep_sub(guncame_work *work)
{
    if (work->time > 60) {
        if (work->sound) {
            sound_play_at(&work->ctrl.pos, 94);
        }
        work->ctrl.turn.vy = (work->ctrl.turn.vy - 8) & 0xFFF;
        if (angle_dist(work->home.vy, work->ctrl.turn.vy) > work->limit) {
            return 1;
        }
    }
    work->time++;
    return 0;
}

// Turns back home; 1 once there and 145 frames have passed.
int guncame_return_home(guncame_work *work)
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
    if (turn->vx == home->vx && turn->vy == home->vy && work->time > 144) {
        return 1;
    }
    work->time++;
    return 0;
}

// Looks every 4th frame; seeing a target, shows "!", sounds the alarm (at most every 90 frames) and rumbles.
void guncame_watch(guncame_work *work)
{
    switch (work->sub) {
    case 2:
        if (guncame_sweep_add(work)) {
            work->sub = 3;
            work->time = rand_below(32);
            work->ctrl.turn.vy = work->home.vy + work->limit;
        }
        break;
    case 3:
        if (guncame_sweep_sub(work)) {
            work->sub = 2;
            work->time = rand_below(32);
            work->ctrl.turn.vy = work->home.vy - work->limit;
        }
        break;
    case 4:
        break;
    }
    if (!((gv_frame_count + work->frame_offset) & 3) && guncame_sees(work)) {
        mark_show(&work->gun.head.objs->parts[0].world, 0);
        if (guncame_alarm_wait <= 0) {
            guncame_alarm_wait = 90;
            if (work->sound) {
                sound_play_with(0, 63, 83);
            }
        }
        work->state = 1;
        work->sub = 5;
        work->time = 0;
        guncame_colour(work, 255, 0, 0);
        work->rumble = 10;
    }
}

// A shot every 4th frame while the burst lasts, then a pause; 90 frames without a target, it turns back.
void guncame_attack(guncame_work *work)
{
    switch (work->sub) {
    case 5:
        guncame_aim(work);
        if (!(++work->frames & 3)) {
            if (work->shots < work->burst) {
                work->shots++;
                guncame_shoot(work);
                if (work->sound) {
                    sound_play_kind(&work->ctrl.pos, 46, 1);
                }
                work->firing = 1;
            } else if (++work->pause >= work->pause_max) {
                work->shots = 0;
                work->pause = 0;
            }
        } else {
            work->firing = 0;
        }
        if (!guncame_sees(work)) {
            work->sub = 1;
            work->time = 0;
        }
        break;
    case 1:
        work->time++;
        work->firing = 0;
        if (work->time > 90) {
            work->state = 2;
            work->sub = 6;
            work->time = 0;
        } else if (guncame_sees(work)) {
            work->sub = 5;
        }
        break;
    }
}

void guncame_back(guncame_work *work)
{
    switch (work->sub) {
    case 6:
        work->sub = 7;
        break;
    case 7:
        if (guncame_return_home(work)) {
            work->state = 0;
            if (work->mode == 1) {
                if (rand_below(2)) {
                    work->sub = 2;
                } else {
                    work->sub = 3;
                }
            } else {
                work->sub = 4;
            }
            work->time = 0;
            guncame_colour(work, 0, 255, 0);
        }
        break;
    }
    if (guncame_sees(work)) {
        work->state = 1;
        work->sub = 5;
        work->time = 0;
        guncame_colour(work, 255, 0, 0);
    }
}

// Under chaff it wanders and its light flickers; after, it turns back.
void guncame_jammed(guncame_work *work)
{
    int t;

    switch (work->sub) {
    case 0:
        work->sub = 7;
    case 7:
        t = work->jam + gv_frame_count;
        if (!rand_below(16) && work->sound) {
            sound_play_at(&work->ctrl.pos, 109);
        }
        if (GM_GameStatus & 1) {
            work->ctrl.turn.vy += (rsin(t * 64) - rsin(t * 31) / 2 - rsin(t * 231) / 2) / 16;
            work->ctrl.turn.vx += (rsin(t * 23) - rsin(t * 45) / 2 - rsin(t * 245) / 2) / 16;
            work->ctrl.turn.vx &= 0xFFF;
            work->ctrl.turn.vy &= 0xFFF;
            guncame_clamp(&work->home, &work->ctrl.turn, work);
            work->colour.vx = rsin(t * 95) / 16 >= 0 ? rsin(t * 95) / 16 : -(rsin(t * 95) / 16);
            work->colour.vy = rsin(t * 154) / 16 >= 0 ? rsin(t * 154) / 16 : -(rsin(t * 154) / 16);
            work->colour.vz = rsin(t * 43) / 16 >= 0 ? rsin(t * 43) / 16 : -(rsin(t * 43) / 16);
            guncame_colour(work, work->colour.vx, work->colour.vy, work->colour.vz);
        } else {
            guncame_colour(work, 0, 255, 0);
            work->jam = -1;
            work->state = 2;
            work->sub = 6;
            work->time = 0;
        }
        break;
    }
}

void guncame_radar_dir(guncame_work *work)
{
    work->ctrl.radar[0] = work->ctrl.rot.vy;
}

void guncame_state(guncame_work *work)
{
    switch (work->state) {
    case 0:
        GM_ConfigControlInterp(&work->ctrl, 4);
        guncame_watch(work);
        break;
    case 1:
        GM_ConfigControlInterp(&work->ctrl, 0);
        guncame_attack(work);
        break;
    case 2:
        GM_ConfigControlInterp(&work->ctrl, 4);
        guncame_back(work);
        break;
    case 3:
        GM_ConfigControlInterp(&work->ctrl, 4);
        guncame_jammed(work);
        break;
    }
}

// Hidden while its map is not shown or after "shori teishi". 'o': while a missile is about and 60 frames after,
// nothing reaches it. Destroyed by a blast, it smokes 20 frames when the count destroyed is odd, runs 'e' and ends.
void guncame_act(guncame_work *work)
{
    MATRIX m;
    SVECTOR rot;
    SVECTOR v;
    SVECTOR saved;
    SVECTOR recoil;
    unsigned short codes[7];
    control *ctrl;
    target *t;
    int i;

    recoil = guncame_recoil;
    if (guncame_alarm_wait > 0) {
        guncame_alarm_wait--;
    }
    codes[0] = name_code(guncame_kill);
    codes[1] = name_code(guncame_oto_ireru);
    codes[2] = name_code(guncame_oto_kiru);
    codes[3] = name_code(guncame_shiryoku_modosu);
    codes[4] = name_code(guncame_shiryoku_nakusu);
    codes[5] = name_code(guncame_shori_saikai);
    codes[6] = name_code(guncame_shori_teishi);
    switch (guncame_message_which(work->name, 7, codes)) {
    case 0:
        GV_DestroyActor(&work->head);
        break;
    case 1:
        work->sound = 1;
        break;
    case 2:
        work->sound = 0;
        break;
    case 3:
        work->sight = 1;
        break;
    case 4:
        work->sight = 0;
        break;
    case 5:
        work->stopped = 0;
        break;
    case 6:
        work->stopped = 1;
        break;
    }
    ctrl = &work->ctrl;
    if (!(work->map & map_shown) || work->stopped) {
        work->gun.head.objs->flags |= 0x80;
        work->arm.head.objs->flags |= 0x80;
        work->light->flags |= 0x100;
        if (work->hidden == 1) {
            return;
        }
        work->hidden = 1;
    } else {
        work->hidden = 0;
        work->gun.head.objs->flags &= ~0x80;
        work->arm.head.objs->flags &= ~0x80;
        work->light->flags &= ~0x100;
    }
    GM_CurrentMap = work->map;
    work->colour.vx = (work->colour.vx * 15 + work->colour_want.vx) / 16;
    work->colour.vy = (work->colour.vy * 15 + work->colour_want.vy) / 16;
    work->colour.vz = (work->colour.vz * 15 + work->colour_want.vz) / 16;
    guncame_shade(work->light, work->light_tex, work->colour.vx, work->colour.vy, work->colour.vz);
    guncame_targets(work);
    if (work->rumble > 0) {
        gamed_motor_on = 1;
        gamed_motor_level = 255;
        work->rumble--;
    } else {
        work->rumble = 0;
    }
    if (work->has_target[1] == 1 || work->has_target[2] == 1) {
        work->guarded = 60;
    }
    if (work->guarded > 0) {
        work->guarded--;
        if (work->guard) {
            work->target->class = (work->target->class & ~0x15) | 1;
        }
    } else {
        work->target->class |= 0x15;
    }
    if (!work->hidden) {
        if ((GM_GameStatus & 1) && work->jam == -1) {
            work->jam = rand_below(4096);
            work->state = 3;
            work->sub = 0;
            work->time = 0;
        }
    } else {
        guncame_colour(work, 0, 255, 0);
        work->jam = -1;
        work->state = 2;
        work->sub = 6;
        work->time = 0;
    }
    if (!work->dead) {
        if (work->firing == 1) {
            rot = ctrl->rot;
            rot.vx -= 1024;
            RotMatrixYXZ_gte(&rot, &m);
            ApplyMatrixSV(&m, &recoil, &v);
            saved = ctrl->pos;
            ctrl->pos.vx -= v.vx;
            ctrl->pos.vy -= v.vy;
            ctrl->pos.vz -= v.vz;
            GM_ActControl(ctrl);
            ctrl->pos = saved;
        } else {
            GM_ActControl(ctrl);
        }
        if (var_link[15] == 6) {                                // the thermal goggles
            work->thermal = 1;
            work->gun.head.objs->flags |= 0x100;
            work->arm.head.objs->flags |= 0x100;
            DG_GetLightMatrix2(&ctrl->pos, work->gun_light);
            DG_GetLightMatrix2(&ctrl->pos, work->arm_light);
        } else if (work->thermal == 1) {
            work->thermal = 0;
            work->gun.head.objs->flags &= ~0x100;
            work->arm.head.objs->flags &= ~0x100;
            light_get_matrix(&ctrl->pos, work->gun_light);
            light_get_matrix(&ctrl->pos, work->arm_light);
        }
        object_act(&work->gun.head);
        geom_read_matrix_2(&work->light->world);
        geom_set_matrix(&work->arm_matrix);
        object_act(&work->arm.head);
        t = work->target;
        GM_MoveTarget(t, &ctrl->pos);
        if (t->damaged & 4) {
            if (t->hit_kind != 2) {
                t->taken = 0;
                t->damaged = 0;
            } else if (!guncame_exploding) {
                guncame_exploding = 1;
                guncame_destroyed++;
                if (work->sound) {
                    sound_play_at(&ctrl->pos, 59);
                }
                work->dead = 1;
                explosion_small(&ctrl->pos);
                for (i = 0; i < 2; i++) {
                    rot.vz = 0;
                    v.vx = rand_around(128);
                    v.vy = rand_below(256) + 32;
                    v.vz = 0;
                    rot.vx = rand_below(256) + 64;
                    rot.vy = ctrl->rot.vy + rand_around(512);
                    RotMatrixYXZ_gte(&rot, &m);
                    ApplyMatrixSV(&m, &v, &work->smoke_step[i]);
                    work->smoke[i] = ctrl->pos;
                }
            }
        }
    } else {
        if (++work->dead == 19) {
            rot.vx = rand_below(1024);
            rot.vy = rand_below(2048);
            rot.vz = 0;
            geom_place(&ctrl->pos, &rot);
            ReadRotMatrix(&m);
            spark2_new(&m);
        }
        work->gun.head.objs->flags |= 0x80;
        work->arm.head.objs->flags |= 0x80;
        guncame_colour(work, 0, 0, 0);
        if (work->dead >= 20 || !(guncame_destroyed & 1)) {
            if (work->proc != -1) {
                GCL_ExecProc(work->proc, 0);
            }
            GV_DestroyActor(&work->head);
        } else {
            for (i = 0; i < 2; i++) {
                work->smoke_step[i].vy -= 15;
                work->smoke[i].vx += work->smoke_step[i].vx;
                work->smoke[i].vy += work->smoke_step[i].vy;
                work->smoke[i].vz += work->smoke_step[i].vz;
                shotfx_smoke(&work->smoke[i]);
            }
        }
    }
    guncame_radar_dir(work);
    guncame_state(work);
}

void guncame_init_radar(guncame_work *work)
{
    work->ctrl.attribute |= 0x2000;
    work->ctrl.radar[0] = 0;
    work->ctrl.radar[1] = work->range;
    work->ctrl.radar[2] = work->view * 2;
    work->ctrl.radar[3] = 0;
}

// 'p' and 'd' place the arm, the gun 'r' turned from it.
int guncame_init_options(guncame_work *work, int name, int map)
{
    SVECTOR back;
    SVECTOR pos;
    SVECTOR rot;
    SVECTOR offset;
    MATRIX m;
    unsigned char *opt;
    unsigned char *p;

    offset = guncame_gun_offset;
    opt = GCL_GetOption('m');
    if (opt) {
        work->mode = parse_int(opt);
        if (work->mode != 1) {
            work->mode = 0;
        }
    } else {
        work->mode = 0;
    }
    opt = GCL_GetOption('l');
    if (opt) {
        work->range = parse_int(opt);
    } else {
        work->range = 0xFFFF;
    }
    opt = GCL_GetOption('w');
    if (opt) {
        work->view = parse_int(opt);
    } else {
        work->view = 512;
    }
    opt = GCL_GetOption('p');
    if (opt) {
        guncame_parse_vectors(opt, &pos);
    } else {
        pos = zero_vector;
    }
    opt = GCL_GetOption('d');
    if (opt) {
        guncame_parse_vectors(opt, &rot);
    } else {
        rot = zero_vector;
    }
    work->ctrl.pos = pos;
    work->ctrl.turn = rot;
    RotMatrixYXZ_gte(&rot, &m);
    ApplyMatrixSV(&m, &offset, &back);
    work->ctrl.pos.vx -= back.vx;
    work->ctrl.pos.vy -= back.vy;
    work->ctrl.pos.vz -= back.vz;
    geom_place(&pos, &rot);
    ReadRotMatrix(&work->arm_matrix);
    opt = GCL_GetOption('r');
    if (opt) {
        guncame_parse_vectors(opt, &pos);
        work->ctrl.turn.vx += pos.vx;
        work->ctrl.turn.vy += pos.vy;
    }
    work->ctrl.rot = work->ctrl.turn;
    work->home = work->ctrl.turn;
    opt = GCL_GetOption('x');
    if (opt) {
        work->limit = parse_int(opt);
    } else {
        work->limit = 512;
    }
    opt = GCL_GetOption('g');
    if (opt) {
        if ((p = parse_next())) {
            work->burst = parse_int(p);
        }
        if ((p = parse_next())) {
            work->pause_max = parse_int(p);
        }
    } else {
        work->burst = 1;
        work->pause_max = 30;
    }
    work->state = 0;
    if (work->mode == 1) {
        if (rand_below(2)) {
            work->sub = 2;
        } else {
            work->sub = 3;
        }
    } else {
        work->sub = 4;
    }
    work->colour_want.vx = 0;
    work->colour_want.vy = 255;
    work->colour_want.vz = 0;
    if (GCL_GetOption('n')) {
        work->radar = 0;
        GM_ConfigControlAttribute(&work->ctrl, 3);
    } else {
        work->radar = 1;
        GM_ConfigControlAttribute(&work->ctrl, 71);
        guncame_init_radar(work);
    }
    if (GCL_GetOption('o')) {
        work->guard = 1;
    } else {
        work->guard = 0;
    }
    work->frames = 0;
    work->time = 0;
    work->shots = 0;
    work->pause = 0;
    work->dead = 0;
    work->at_missile = 0;
    work->missile_wait = 0;
    work->guarded = 0;
    work->jam = -1;
    work->thermal = 0;
    work->rumble = 0;
    opt = GCL_GetOption('e');
    if (opt) {
        work->proc = parse_int(opt);
    } else {
        work->proc = -1;
    }
    opt = GCL_GetOption('a');
    if (opt) {
        work->wait_min = parse_int(opt);
        if (work->wait_min < 2) {
            work->wait_min = 2;
        }
    } else {
        work->wait_min = 2;
    }
    opt = GCL_GetOption('b');
    if (opt) {
        work->wait_rand = parse_int(opt);
        if (work->wait_rand < 2) {
            work->wait_rand = 2;
        }
    } else {
        work->wait_rand = 2;
    }
    return 0;
}

// The light: a quad of tex in shade, blended.
void guncame_quad(POLY_FT4 *p, dg_texture *tex, int shade)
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

int guncame_init_prim(guncame_work *work)
{
    dg_prim *prim;
    dg_texture *tex;

    work->light_vert.vx = -90;
    work->light_vert.vy = 300;
    work->light_vert.vz = 350;
    prim = guncame_get_prim(1042, 1, 0, &work->light_vert, guncame_light_rect);
    work->light = prim;
    if (!prim) {
        return -1;
    }
    prim->ot_offset = 500;
    tex = text_get(name_code(guncame_light_texture));
    work->light_tex = tex;
    if (!tex) {
        return -1;
    }
    guncame_quad((POLY_FT4 *)prim->packs[0], tex, 128);
    guncame_quad((POLY_FT4 *)prim->packs[1], tex, 100);
    return 0;
}

int guncame_init(guncame_work *work, int name, int map)
{
    control *ctrl;
    gm_object_full *obj;

    ctrl = &work->ctrl;
    work->sound = 1;
    work->sight = 1;
    work->name = name;
    if (InitControl(ctrl, name, map) < 0) {
        return -1;
    }
    GM_ConfigControlAttribute(ctrl, 7);
    GM_ConfigControlHazard(ctrl, -1, -2, -1);
    GM_ConfigControlInterp(ctrl, 4);
    ctrl->step = zero_vector;
    obj = &work->gun;
    GM_InitObject(obj, name_code(guncame_gun_model), 621, 0);
    GM_ConfigObjectLight(&obj->head, work->gun_light);
    obj = &work->arm;
    GM_InitObject(obj, name_code(guncame_arm_model), 621, 0);
    GM_ConfigObjectLight(&obj->head, work->arm_light);
    if (guncame_init_prim(work) == -1) {
        return -1;
    }
    work->target = target_alloc();
    if (work->target) {
        target_set(work->target, 21, 2, &guncame_size);
        guncame_init_options(work, name, map);
        light_get_matrix(&ctrl->pos, work->gun_light);
        light_get_matrix(&ctrl->pos, work->arm_light);
        guncame_alarm_wait = 0;
        work->hidden = 0;
        work->stopped = 0;
        work->frame_offset = guncame_count;
        return 0;
    }
    return -1;
}

void guncame_die(guncame_work *work)
{
    dg_prim *prim;

    guncame_exploding = 0;
    Nik_Blast = 0;
    GM_FreeObject(&work->gun.head);
    GM_FreeObject(&work->arm.head);
    GM_FreeTarget(work->target);
    control_free(&work->ctrl);
    prim = work->light;
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
}

void *guncame_new(int name, int map)
{
    guncame_work *work;

    work = actor_new(4, sizeof(guncame_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)guncame_act, (actor_routine)guncame_die, guncame_file);
        if (guncame_init(work, name, map) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        work->map = map;
        guncame_count++;
    }
    return work;
}

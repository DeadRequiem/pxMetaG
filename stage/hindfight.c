// The Hind's fight with 'b' 3 (s11b, s11g, s11h; run by hind_act): phases, modes (runs, circle, dodge), its missiles,
// the wreck's fall, sounds and music. A file of ours: the code after hindfly.c has no file name.
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "chanl.h"
#include "control.h"
#include "object.h"
#include "target.h"
#include "camera.h"
#include "display.h"
#include "geom.h"
#include "sound.h"
#include "strctrl.h"
#include "stagesnd.h"
#include "amissile.h"
#include "gamed.h"
#include "gcl.h"
#include "util.h"
#include "mts_new.h"
#include "spark.h"
#include "smokeset.h"
#include "fadeio.h"
#include "hind.h"

extern int GM_GameStatus;
extern int gamed_over_state;            // gamed.c's
extern int gv_frame_count;
extern SVECTOR gamed_player_pos;
extern SVECTOR zero_vector;
extern SVECTOR noise_pos;
extern int gamed_motor_on;             // gamed.c's
extern int gamed_motor_level;

void *cinema_new(int time, int dark);
int cinema_stop(void *work);
void *blurpure_new(void);
void *blastoff_new(SVECTOR *pos, int time, int step, int *size);
void explosion_medium(SVECTOR *pos);
void explosion_rising(SVECTOR *pos);
void explosion_random(SVECTOR *pos);
void *spark2_new(MATRIX *m);

int hindfight_direction(SVECTOR *from, SVECTOR *to, SVECTOR *rot);
void hindfight_view(SVECTOR *eye, int *yaw);
void hindfight_sound_later(hind_work *work, int v);
void hindfight_sound(int dist, SVECTOR *at, int se);
void hindfight_sound_2(int dist, SVECTOR *at, int se);
void hindfight_spark(hind_work *work, int n);
void hindfight_missile_turn(hind_work *work);
void hindfight_voice(hind_work *work, int n);
void hindfight_shake(hind_work *work);
void hindfight_ease(long *cur, long *goal, int *step, int n);
void hindfight_ease_vec(VECTOR *cur, VECTOR *goal, int n);
void hindfight_ease_svec(SVECTOR *cur, SVECTOR *goal, int n);
void hindfight_ease_rot(SVECTOR *cur, SVECTOR *goal, int n);
void hindfight_smoke(hind_work *work);
void hindfight_missile_1(hind_work *work);
void hindfight_missile_2(hind_work *work);
void hindfight_dodge(hind_work *work);
void hindfight_circle(hind_work *work);
void hindfight_strafe(hind_work *work);
void hindfight_turn_back(hind_work *work);
void hindfight_turn_on(hind_work *work);
void hindfight_turning(hind_work *work);
void hindfight_act(hind_work *work);

// The distance from from to to; rot the heading (vy) and the pitch (vx) from one to the other.
int hindfight_direction(SVECTOR *from, SVECTOR *to, SVECTOR *rot)
{
    int dx;
    int dy;
    int dz;
    int len;
    int rise;

    dx = (from->vx - to->vx) / 16;
    dy = (from->vy - to->vy) / 16;
    dz = (from->vz - to->vz) / 16;
    len = SquareRoot0(dx * dx + dy * dy + dz * dz) * 16;
    rise = to->vy - from->vy;
    rot->vy = ratan2(to->vx - from->vx, to->vz - from->vz) & 0xFFF;
    rot->vx = ratan2(len, rise) & 0xFFF;
    rot->vz = 0;
    return len;
}

// The view's place into eye and its heading into yaw.
void hindfight_view(SVECTOR *eye, int *yaw)
{
    eye->vx = chanl_channels[1].eye.t[0];
    eye->vy = chanl_channels[1].eye.t[1];
    eye->vz = chanl_channels[1].eye.t[2];
    *yaw = ratan2(chanl_channels[1].eye.m[0][2], chanl_channels[1].eye.m[2][2]);
}

// Sound v 30 frames on (hindfight_act plays it).
void hindfight_sound_later(hind_work *work, int v)
{
    work->sound_wait = 30;
    work->sound_se = v;
}

// Sound se from at, panned by its heading from the player (or the view) and quieter beyond 4,000 (20 at least).
void hindfight_sound(int dist, SVECTOR *at, int se)
{
    SVECTOR rot;
    SVECTOR eye;
    int yaw;
    int pan;
    int vol;

    if (!(GM_GameStatus & 0x50) && !camera_cam.mode) {
        hindfight_direction(&gamed_player_pos, at, &rot);
        rot.vy += 1024 - camera_final.v.rot.vy;
    } else {
        hindfight_view(&eye, &yaw);
        hindfight_direction(&eye, at, &rot);
        rot.vy += 1024 - yaw;
    }
    rot.vy &= 0xFFF;
    pan = rcos(rot.vy) * 31 / 4096;
    if (pan < 0) {
        pan += 255;
    }
    vol = 63;
    if (dist > 4000) {
        vol -= (dist - 4000) * 63 / 8000;
    }
    if (vol < 20) {
        vol = 20;
    }
    sound_play_with(pan, vol, se);
}

void hindfight_sound_2(int dist, SVECTOR *at, int se)
{
    hindfight_sound(dist, at, se);
}

// Sparks at the missile: at random about its heading and 7 times its scale, or (n) straight on and 4 times.
void hindfight_spark(hind_work *work, int n)
{
    MATRIX m;
    SVECTOR rot;
    VECTOR scale;

    if (!n) {
        rot.vx = rand_around(512) + 1024;
        rot.vy = rand_around(512);
        rot.vz = rand_around(512);
        scale.vx = work->missile_scale * 7;
        scale.vy = work->missile_scale * 7;
        scale.vz = work->missile_scale * 7;
    } else {
        rot.vx = 1024;
        rot.vy = 0;
        rot.vz = 0;
        scale.vx = work->missile_scale * 4;
        scale.vy = work->missile_scale * 4;
        scale.vz = work->missile_scale * 4;
    }
    rot.vx += work->missile_rot.vx;
    rot.vy += work->missile_rot.vy;
    rot.vz += work->missile_rot.vz;
    RotMatrixYXZ(&rot, &m);
    m.t[0] = work->missile_shown.vx;
    m.t[1] = work->missile_shown.vy;
    m.t[2] = work->missile_shown.vz;
    ScaleMatrix(&m, &scale);
    spark_new(&m, 0);
}

// The missile turned from where it is towards missile_goal.
void hindfight_missile_turn(hind_work *work)
{
    int dx;
    int dz;

    dx = (work->missile_goal.vx - work->missile_pos.vx) >> 1;
    dz = (work->missile_goal.vz - work->missile_pos.vz) >> 1;
    work->missile_rot.vy = ratan2(dx, dz) & 0xFFF;
    work->missile_rot.vx =
        (ratan2(SquareRoot0(dz * dz + dx * dx), (work->missile_goal.vy - work->missile_pos.vy) >> 1) - 1024) & 0xFFF;
    work->missile_rot.vz = 0;
}

// Voice n of the 'v' option, unless the game is over or a stream plays.
void hindfight_voice(hind_work *work, int n)
{
    if (work->over != 1 && strctrl_status() == -1) {
        VoxStream(work->voices[n], 0);
    }
}

// A new aim error: aim_drift -128 to 127 and aim_offset -512 to 511 in each axis.
void hindfight_shake(hind_work *work)
{
    work->aim_drift.vx = rand_around(128);
    work->aim_drift.vy = rand_around(128);
    work->aim_drift.vz = rand_around(128);
    work->aim_offset.vx = rand_around(512);
    work->aim_offset.vy = rand_around(512);
    work->aim_offset.vz = rand_around(512);
}

// cur eased an n'th of the way to goal; the step taken into step.
void hindfight_ease(long *cur, long *goal, int *step, int n)
{
    int v;

    v = (*cur * (n - 1) + *goal) / n;
    *step = *cur - v;
    *cur = v;
}

void hindfight_ease_vec(VECTOR *cur, VECTOR *goal, int n)
{
    cur->vx = (cur->vx * (n - 1) + goal->vx) / n;
    cur->vy = (cur->vy * (n - 1) + goal->vy) / n;
    cur->vz = (cur->vz * (n - 1) + goal->vz) / n;
}

void hindfight_ease_svec(SVECTOR *cur, SVECTOR *goal, int n)
{
    cur->vx = (cur->vx * (n - 1) + goal->vx) / n;
    cur->vy = (cur->vy * (n - 1) + goal->vy) / n;
    cur->vz = (cur->vz * (n - 1) + goal->vz) / n;
}

// The turn cur eased towards goal (both folded the short way round first): the heading an n'th of the way, the pitch
// and the roll an eighth.
void hindfight_ease_rot(SVECTOR *cur, SVECTOR *goal, int n)
{
    SVECTOR d;
    int k;

    cur->vx &= 0xFFF;
    cur->vy &= 0xFFF;
    cur->vz &= 0xFFF;
    goal->vx &= 0xFFF;
    goal->vy &= 0xFFF;
    goal->vz &= 0xFFF;
    d.vx = goal->vx - cur->vx;
    d.vy = goal->vy - cur->vy;
    d.vz = goal->vz - cur->vz;
    if (d.vx >= 2048) {
        cur->vx += 4096;
    }
    if (d.vy >= 2048) {
        cur->vy += 4096;
    }
    if (d.vz >= 2048) {
        cur->vz += 4096;
    }
    if (d.vx <= -2048) {
        goal->vx += 4096;
    }
    if (d.vy <= -2048) {
        goal->vy += 4096;
    }
    if (d.vz <= -2048) {
        goal->vz += 4096;
    }
    k = n - 1;
    cur->vy = (cur->vy * k + goal->vy) / n;
    n = 8;
    k = n - 1;
    cur->vx = (cur->vx * k + goal->vx) / n;
    cur->vz = (cur->vz * k + goal->vz) / n;
}

// A puff of smoke about where the Hind is drawn, within its scale, larger as it is drawn larger.
void hindfight_smoke(hind_work *work)
{
    SVECTOR v;
    SVECTOR zero;

    v.vx = rand_around(2048) * work->scale / 4096;
    v.vy = rand_around(2048) * work->scale / 4096;
    v.vz = rand_around(4096) * work->scale / 4096;
    geom_place(&zero_vector, &work->ctrl.rot);
    geom_transform(&v, &v, 1);
    vec_add(&v, &work->shown, &v);
    zero = zero_vector;
    if (work->scale < 819) {
        smokeset_puff(&v, &zero, 1, 0);
    } else if (work->scale < 1024) {
        smokeset_puff(&v, &zero, 1, 1);
    } else if (work->scale < 1365) {
        smokeset_puff(&v, &zero, 1, 2);
    } else {
        smokeset_puff(&v, &zero, 1, 3);
    }
}

// A noise unless a louder or longer one is on.
static __inline__ void hindfight_noise(int level, int frames, SVECTOR *pos)
{
    if (level < gamed_noise_level) {
        return;
    }
    if (level == gamed_noise_level && frames < gamed_noise_frames) {
        return;
    }
    noise_pos = *pos;
    gamed_noise_level = level;
    gamed_noise_frames = frames;
}

// Phase 1, the first missile (view 11): in from far ahead, the cut-in, the missile from beside the Hind then the pod to
// missile_goal (sound 79), within 2,500 the explosion ('c' runs) and damage at burn as it burns down; then phase 0.
void hindfight_missile_1(hind_work *work)
{
    SVECTOR v;
    SVECTOR rot;
    VECTOR target;
    int dist;

    work->targets[0]->damaged |= 4;
    work->targets[1]->damaged |= 4;
    work->targets[2]->damaged |= 4;
    dist = vec_distance(&work->missile_goal, &work->missile_shown);
    switch (work->step) {
    case 0:
        work->step_time = 150;
        work->step = 1;
    case 1:
        v.vx = 0;
        v.vy = 0;
        v.vz = 4096;
        rot.vx = 0;
        rot.vy = work->ctrl.rot.vy;
        rot.vz = 0;
        geom_place(&zero_vector, &rot);
        geom_transform(&v, &v, 1);
        work->pos3.vx += v.vx;
        work->pos3.vy = 30000;
        work->pos3.vz += v.vz;
        target.vx = 130000;
        target.vy = 30000;
        target.vz = 20000;
        hindfight_ease_vec(&work->pos3, &target, 64);
        work->aim = work->pos3;
        hindfight_ease_vec(&work->pos2, &work->pos3, 128);
        if (work->step_time < 0) {
            work->step_time = 150;
            work->step = 2;
            work->pos3.vx = 130000;
            work->pos3.vy = 23000;
            work->pos3.vz = 20000;
        }
        break;
    case 2:
        if (work->step_time < 0) {
            work->step = 17;
            work->step_time = 90;
            work->pos3.vx = 130000;
            work->pos3.vy = 23000;
            work->pos3.vz = 20000;
        }
        hindfight_ease_vec(&work->pos2, &work->pos3, 128);
        work->aim = work->pos2;
        break;
    case 17:
        if (work->step_time >= 2) {
            hindfight_ease_vec(&work->pos2, &work->pos3, 64);
        } else if (work->step_time > 0) {
            work->held_item = D_800B7534.item;
            work->held_weapon = D_800B7534.weapon;
            if (D_800B7534.item == 1 || D_800B7534.item == 12 || D_800B7534.item == 5 || D_800B7534.item == 6) {
                D_800B7534.item = -1;
            }
            if (D_800B7534.weapon == 9 || D_800B7534.weapon == 4) {
                D_800B7534.weapon = -1;
            }
        } else if (var_link[11] && !gamed_over_state) {
            hindfight_voice(work, 18);
            work->blur = blurpure_new();
            GM_GameStatus |= 0x4A0000;
            work->cinema = cinema_new(2000000000, 1);
            work->view = HIND_VIEW_MISSILE_1;
            work->step = 18;
            work->step_time = 90;
            work->pos3.vx = 10000;
            work->pos3.vy = 23000;
            work->pos3.vz = -8000;
            work->pos2 = work->pos3;
            work->pos = work->pos2;
        } else {
            work->view = HIND_VIEW_PLAY;
        }
        break;
    case 18:
        work->pos3.vx = 10000;
        work->pos3.vy = 23000;
        work->pos3.vz = -4000;
        work->pos2 = work->pos3;
        work->pos = work->pos2;
        work->aim.vx = camera_final.v.eye.vx;
        work->aim.vy = camera_final.v.eye.vy;
        work->aim.vz = camera_final.v.eye.vz;
        work->view = HIND_VIEW_MISSILE_1;
        work->missile_pos = work->pos;
        work->missile_pos.vx += 2000;
        work->missile_pos.vy -= 4000;
        work->missile_pos.vz += 4000;
        work->missile_rot = work->ctrl.rot;
        if (work->step_time > 0) {
            hindfight_ease_vec(&work->pos2, &work->pos3, 256);
        } else {
            work->pos3.vx += 3000;
            work->pos3.vy += 3000;
            work->pos3.vz -= 10000;
            sound_play_with(0, 63, 42);
            sound_play_with(0, 63, 191);
            sound_play_with(0, 63, 188);
            work->step = 21;
            work->step_time = 70;
        }
        break;
    case 21:
        hindfight_ease_vec(&work->pos2, &work->pos3, 32);
        work->aim.vx = camera_final.v.eye.vx;
        work->aim.vy = camera_final.v.eye.vy;
        work->aim.vz = camera_final.v.eye.vz;
        work->view = HIND_VIEW_MISSILE_1;
        if (work->step_time > 0) {
            SVECTOR step;
            SVECTOR r;

            step.vx = 0;
            step.vy = 0;
            step.vz = 1000;
            r = work->missile_rot;
            geom_place(&zero_vector, &r);
            geom_transform(&step, &step, 1);
            work->missile_pos.vx += step.vx;
            work->missile_pos.vy += step.vy;
            work->missile_pos.vz += step.vz;
            explosion_medium(&work->missile_shown);
            v = work->missile_shown;
            v.vx += rand_around(256);
            v.vy += rand_around(256);
            v.vz += rand_around(256);
            explosion_medium(&v);
            hindfight_spark(work, 0);
            hindfight_ease_vec(&work->pos2, &work->pos3, 256);
        } else {
            GM_GameStatus &= ~0x4A0000;
            if (work->cinema) {
                cinema_stop(work->cinema);
                work->cinema = 0;
            }
            if (work->blur) {
                GV_DestroyActor(work->blur);
                work->blur = 0;
            }
            if (work->held_weapon == 9 || work->held_weapon == 4) {
                D_800B7534.weapon = work->held_weapon;
            }
            if (work->held_item == 1 || work->held_item == 12 || work->held_item == 5 || work->held_item == 6) {
                D_800B7534.item = work->held_item;
            }
            work->pos3.vx = 130000;
            work->pos3.vy = 25000;
            work->view = HIND_VIEW_PLAY;
            work->pos3.vz = 15000;
            work->pos2 = work->pos3;
            work->pos = work->pos2;
            work->step = 5;
            work->step_time = 30;
            work->missile_pos = work->pos;
            work->missile_goal.vx = 4000;
            work->missile_goal.vy = 2000;
            work->missile_goal.vz = 6500;
            work->missile_pos.vx += 2000;
            work->missile_pos.vy -= 4000;
            work->missile_pos.vz += 4000;
            hindfight_missile_turn(work);
        }
        break;
    case 5:
        if (work->step_time > 0) {
            work->pods_shown = 1;
            work->missile_pos = work->pos;
            hindfight_missile_turn(work);
        } else {
            sound_play_with(0, 63, 188);
            sound_play_with(0, 63, 189);
            work->step = 6;
            work->step_time = 120;
            work->count = 22;
            work->wait = 22;
        }
        break;
    case 6:
        if (work->step_time > 0) {
            SVECTOR step;
            SVECTOR r;

            if (work->step_time == 117) {
                blastoff_new(&work->trail, 70, 0, &work->missile_scale);
                blastoff_new(&work->trail, 70, 1, &work->missile_scale);
                blastoff_new(&work->trail, 70, 2, &work->missile_scale);
                blastoff_new(&work->trail, 70, 3, &work->missile_scale);
            }
            if (work->wait > 0) {
                work->wait--;
            } else {
                sound_play_with(0, 63, 79);
                if (--work->count <= 0) {
                    work->count = 1;
                }
                work->wait = work->count;
            }
            hindfight_missile_turn(work);
            step.vx = 0;
            step.vy = 0;
            step.vz = 1000;
            r = work->missile_rot;
            geom_place(&zero_vector, &r);
            geom_transform(&step, &step, 1);
            work->trail = work->missile_last;
            work->missile_last = work->missile_shown;
            work->missile_pos.vx += step.vx;
            work->missile_pos.vy += step.vy;
            work->missile_pos.vz += step.vz;
        } else {
            sound_play_with(0, 63, 79);
            work->step = 7;
            work->step_time = 10000;
        }
        break;
    case 7:
        if (dist > 2500) {
            SVECTOR step;
            SVECTOR r;

            sound_play_with(0, 63, 79);
            hindfight_missile_turn(work);
            step.vx = 0;
            step.vy = 0;
            step.vz = 1000;
            r = work->missile_rot;
            geom_place(&zero_vector, &r);
            geom_transform(&step, &step, 1);
            work->trail = work->missile_last;
            work->missile_last = work->missile_shown;
            work->missile_pos.vx += step.vx;
            work->missile_pos.vy += step.vy;
            work->missile_pos.vz += step.vz;
        } else {
            hindfight_noise(255, 32, &zero_vector);
            gamed_motor_on = rand_below(2);
            work->motor = 255;
            gamed_motor_level = 255;
            sound_play_with(0, 255, 192);
            work->step = 8;
            work->step_time = 50;
            work->burn = work->missile_goal;
            work->pods_shown = 2;
            explosion_rising(&work->burn);
            if (work->f8EC != -1) {
                GCL_ExecProc(work->f8EC, 0);
            }
        }
        break;
    case 8:
        if (work->step_time > 0) {
            SVECTOR e;

            hindfight_missile_turn(work);
            work->burn.vx -= 200;
            e = work->burn;
            e.vx += rand_around(4096);
            e.vz += rand_around(4096);
            if (!rand_below(2)) {
                sound_play_with(0, 255, 41);
            }
            if (!rand_below(8)) {
                sound_play_with(0, 255, 39);
            }
            if (!rand_below(16)) {
                sound_play_with(0, 255, 40);
                hindfight_noise(255, 32, &zero_vector);
            }
            explosion_random(&e);
            GM_MoveTarget(&work->target, &work->burn);
            target_damage(&work->target);
            work->motor -= 8;
            if (work->motor < 0) {
                work->motor = rand_below(128) + 128;
            }
            gamed_motor_on = rand_below(2);
            gamed_motor_level = work->motor;
        } else {
            work->targets[0]->damaged &= ~4;
            work->targets[1]->damaged &= ~4;
            work->targets[2]->damaged &= ~4;
            work->phase = 0;
            work->mode = 0;
            work->step = 0;
        }
        break;
    }
}

// Phase 2, the second missile (view 12) as in phase 1, with smoke and sparks; then the Hind falls burning (player hurt
// on difficulty 2-3 unless x < 0 and z < -1,500), the last cut-in from 80, the view on the wreck and fade (phase 3).
void hindfight_missile_2(hind_work *work)
{
    SVECTOR v;
    SVECTOR r;
    SVECTOR p;
    SVECTOR rot;
    SVECTOR dir;
    SVECTOR up;
    MATRIX m;
    VECTOR target;
    int dist;

    work->targets[0]->damaged |= 4;
    work->targets[1]->damaged |= 4;
    work->targets[2]->damaged |= 4;
    dist = vec_distance(&work->missile_goal, &work->missile_shown);
    if (!(gv_frame_count & 3)) {
        hindfight_smoke(work);
    }
    switch (work->step) {
    case 0:
        if (!gamed_over_state) {
            stagesnd_set_music(0xFF0000FE);
        }
        work->pos3.vy = 23000;
        hindfight_ease_vec(&work->pos2, &work->pos3, 32);
        if (work->pos2.vy < 10000) {
            work->step = 0;
        } else {
            work->step_time = 150;
            work->step = 1;
            hindfight_sound(0, &work->ctrl.pos, 132);
        }
    case 1:
        v.vx = 0;
        v.vy = 0;
        v.vz = 4096;
        rot.vx = 0;
        rot.vy = work->ctrl.rot.vy;
        rot.vz = 0;
        geom_place(&zero_vector, &rot);
        geom_transform(&v, &v, 1);
        work->pos3.vx += v.vx;
        work->pos3.vy = 30000;
        work->pos3.vz += v.vz;
        target.vx = 100000;
        target.vy = 30000;
        target.vz = 25000;
        hindfight_ease_vec(&work->pos3, &target, 64);
        work->aim = work->pos3;
        hindfight_ease_vec(&work->pos2, &work->pos3, 128);
        if (work->step_time < 0) {
            work->step_time = 150;
            work->step = 2;
            work->pos3.vx = 100000;
            work->pos3.vy = 23000;
            work->pos3.vz = 20000;
        }
        break;
    case 2:
        if (work->step_time < 0) {
            work->step = 17;
            work->step_time = 90;
            work->pos3.vx = 100000;
            work->pos3.vy = 23000;
            work->pos3.vz = 20000;
        }
        hindfight_ease_vec(&work->pos2, &work->pos3, 128);
        work->aim = work->pos2;
        break;
    case 17:
        if (work->step_time >= 2) {
            hindfight_ease_vec(&work->pos2, &work->pos3, 64);
        } else if (work->step_time > 0) {
            work->held_item = D_800B7534.item;
            work->held_weapon = D_800B7534.weapon;
            if (D_800B7534.item == 1 || D_800B7534.item == 12 || D_800B7534.item == 5 || D_800B7534.item == 6) {
                D_800B7534.item = -1;
            }
            if (D_800B7534.weapon == 9 || D_800B7534.weapon == 4) {
                D_800B7534.weapon = -1;
            }
        } else if (var_link[11] && !gamed_over_state) {
            hindfight_voice(work, 18);
            work->blur = blurpure_new();
            GM_GameStatus |= 0x4A0000;
            work->cinema = cinema_new(2000000000, 1);
            work->view = HIND_VIEW_MISSILE_2;
            work->step = 18;
            work->step_time = 90;
            work->pos3.vx = 10000;
            work->pos3.vy = 23000;
            work->pos3.vz = -10000;
            work->pos2 = work->pos3;
            work->pos = work->pos2;
        } else {
            work->view = HIND_VIEW_PLAY;
        }
        break;
    case 18:
        work->pos3.vx = 10000;
        work->pos3.vy = 23000;
        work->pos3.vz = -14000;
        work->pos2 = work->pos3;
        work->pos = work->pos2;
        if (!(gv_frame_count & 15) && !rand_below(4)) {
            r.vx = rand_around(1024);
            r.vy = rand_below(4096);
            r.vz = 0;
            p.vx = work->ctrl.pos.vx + rand_around(4096);
            p.vy = work->ctrl.pos.vy - rand_below(2048);
            p.vz = work->ctrl.pos.vz + rand_around(4096);
            geom_place(&p, &r);
            ReadRotMatrix(&m);
            spark2_new(&m);
        }
        work->view = HIND_VIEW_MISSILE_2;
        work->missile_pos = work->pos;
        work->missile_pos.vx += 2000;
        work->missile_pos.vy -= 4000;
        work->missile_pos.vz -= 4000;
        work->missile_rot = work->ctrl.rot;
        if (work->step_time > 0) {
            hindfight_ease_vec(&work->pos2, &work->pos3, 256);
        } else {
            work->pos3.vx += 3000;
            work->pos3.vy += 3000;
            work->pos3.vz += 10000;
            sound_play_with(0, 63, 42);
            sound_play_with(0, 63, 191);
            sound_play_with(0, 63, 188);
            work->step = 21;
            work->step_time = 40;
        }
        break;
    case 21:
        hindfight_ease_vec(&work->pos2, &work->pos3, 32);
        if (!(gv_frame_count & 15) && !rand_below(4)) {
            r.vx = rand_around(1024);
            r.vy = rand_below(4096);
            r.vz = 0;
            p.vx = work->ctrl.pos.vx + rand_around(4096);
            p.vy = work->ctrl.pos.vy - rand_below(2048);
            p.vz = work->ctrl.pos.vz + rand_around(4096);
            geom_place(&p, &r);
            ReadRotMatrix(&m);
            spark2_new(&m);
        }
        work->aim.vx = camera_final.v.eye.vx;
        work->aim.vy = camera_final.v.eye.vy;
        work->aim.vz = camera_final.v.eye.vz;
        work->view = HIND_VIEW_MISSILE_2;
        if (work->step_time > 0) {
            SVECTOR step;
            SVECTOR turn;

            step.vx = 0;
            step.vy = 0;
            step.vz = 1000;
            turn = work->missile_rot;
            geom_place(&zero_vector, &turn);
            geom_transform(&step, &step, 1);
            work->missile_pos.vx += step.vx;
            work->missile_pos.vy += step.vy;
            work->missile_pos.vz += step.vz;
            explosion_medium(&work->missile_shown);
            v = work->missile_shown;
            v.vx += rand_around(256);
            v.vy += rand_around(256);
            v.vz += rand_around(256);
            explosion_medium(&v);
            hindfight_spark(work, 0);
            hindfight_ease_vec(&work->pos2, &work->pos3, 256);
        } else {
            GM_GameStatus &= ~0x4A0000;
            if (work->cinema) {
                cinema_stop(work->cinema);
                work->cinema = 0;
            }
            if (work->blur) {
                GV_DestroyActor(work->blur);
                work->blur = 0;
            }
            if (work->held_weapon == 9 || work->held_weapon == 4) {
                D_800B7534.weapon = work->held_weapon;
            }
            if (work->held_item == 1 || work->held_item == 12 || work->held_item == 5 || work->held_item == 6) {
                D_800B7534.item = work->held_item;
            }
            work->pos3.vx = 100000;
            work->pos3.vy = 25000;
            work->view = HIND_VIEW_PLAY;
            work->pos3.vz = 7000;
            work->pos2 = work->pos3;
            work->pos = work->pos2;
            work->step = 5;
            work->step_time = 30;
            work->missile_pos = work->pos;
            work->missile_goal.vx = 5000;
            work->missile_goal.vy = 500;
            work->missile_goal.vz = -3000;
            work->missile_pos.vx += 2000;
            work->missile_pos.vy -= 4000;
            work->missile_pos.vz -= 4000;
            hindfight_missile_turn(work);
        }
        break;
    case 5:
        if (!(gv_frame_count & 15) && !rand_below(4)) {
            r.vx = rand_around(1024);
            r.vy = rand_below(4096);
            r.vz = 0;
            p.vx = work->ctrl.pos.vx + rand_around(4096);
            p.vy = work->ctrl.pos.vy - rand_below(2048);
            p.vz = work->ctrl.pos.vz + rand_around(4096);
            geom_place(&p, &r);
            ReadRotMatrix(&m);
            spark2_new(&m);
        }
        if (work->step_time > 0) {
            work->pods_shown = 1;
            work->missile_pos = work->pos;
            hindfight_missile_turn(work);
        } else {
            sound_play_with(0, 63, 188);
            sound_play_with(0, 63, 189);
            work->step = 6;
            work->step_time = 90;
            work->count = 23;
            work->wait = 23;
        }
        break;
    case 6:
        if (work->step_time > 0) {
            SVECTOR step;
            SVECTOR turn;

            if (work->step_time == 87) {
                blastoff_new(&work->trail, 20, 0, &work->missile_scale);
                blastoff_new(&work->trail, 20, 1, &work->missile_scale);
                blastoff_new(&work->trail, 20, 2, &work->missile_scale);
                blastoff_new(&work->trail, 20, 3, &work->missile_scale);
            }
            if (work->wait > 0) {
                work->wait--;
            } else {
                sound_play_with(0, 63, 79);
                if (--work->count <= 0) {
                    work->count = 1;
                }
                work->wait = work->count;
            }
            hindfight_missile_turn(work);
            step.vx = 0;
            step.vy = 0;
            step.vz = 1000;
            turn = work->missile_rot;
            geom_place(&zero_vector, &turn);
            geom_transform(&step, &step, 1);
            work->trail = work->missile_last;
            work->missile_last = work->missile_shown;
            work->missile_pos.vx += step.vx;
            work->missile_pos.vy += step.vy;
            work->missile_pos.vz += step.vz;
        } else {
            sound_play_with(0, 63, 79);
            work->step = 7;
            work->step_time = 10000;
        }
        break;
    case 7:
        if (dist > 3000) {
            SVECTOR step;
            SVECTOR turn;

            sound_play_with(0, 63, 79);
            hindfight_missile_turn(work);
            step.vx = 0;
            step.vy = 0;
            step.vz = 1000;
            turn = work->missile_rot;
            geom_place(&zero_vector, &turn);
            geom_transform(&step, &step, 1);
            work->trail = work->missile_last;
            work->missile_last = work->missile_shown;
            work->missile_pos.vx += step.vx;
            work->missile_pos.vy += step.vy;
            work->missile_pos.vz += step.vz;
        } else {
            hindfight_noise(255, 32, &zero_vector);
            if (!gamed_over_state) {
                stagesnd_set_music(0x01000001);
            }
            sound_play_with(0, 255, 192);
            work->pods_shown = 4;
            work->step = 8;
            work->step_time = 100;
            work->burn = work->missile_goal;
            explosion_rising(&work->burn);
        }
        break;
    case 8:
        if (work->step_time > 0) {
            SVECTOR e;

            hindfight_missile_turn(work);
            work->burn.vx -= 200;
            e = work->burn;
            e.vz += (work->step_time - 100) * 150 * ((gv_frame_count % 2) * 2 - 1);
            if (var_link[1] <= 3 && (var_link[1] >= 2 && (gamed_player_pos.vx >= 0 || gamed_player_pos.vz >= -1500))) {
                GM_MoveTarget(&work->target, &e);
                target_damage(&work->target);
            }
            e.vx += rand_around(4096);
            e.vz += rand_around(4096);
            explosion_random(&e);
            e = work->burn;
            e.vz += (work->step_time - 100) * 60 * ((gv_frame_count % 2) * 2 - 1);
            e.vx += rand_around(4096);
            e.vz += rand_around(4096);
            explosion_random(&e);
            if (!rand_below(2)) {
                sound_play_with(0, 255, 41);
            }
            if (!rand_below(8)) {
                sound_play_with(0, 255, 39);
            }
            if (!rand_below(16)) {
                sound_play_with(0, 255, 40);
            }
            if (!var_link[11] || gamed_over_state) {
                work->view = HIND_VIEW_PLAY;
                return;
            }
            if (work->step_time == 5) {
                e.vx = 600;
                e.vy = 500;
                e.vz = -5300;
                explosion_rising(&e);
            }
            if (work->step_time == 4) {
                e.vx = 260;
                e.vy = 500;
                e.vz = -2500;
                explosion_rising(&e);
            }
            if (work->step_time == 2) {
                e.vx = -570;
                e.vy = 500;
                e.vz = -3900;
                explosion_rising(&e);
            }
            work->motor -= 8;
            if (work->motor < 0) {
                work->motor = rand_below(128) + 128;
            }
            gamed_motor_on = rand_below(2);
            gamed_motor_level = work->motor;
            if (var_link[11] && !gamed_over_state && work->step_time == 80) {
                work->burn = work->missile_goal;
                work->cinema = cinema_new(2000000000, 1);
                work->view = 999;
                GM_GameStatus |= 0x10000000;
                GM_GameStatus |= 0x4A0040;
                if (work->over != 1) {
                    work->blur = blurpure_new();
                }
                work->held_item = var_link[15];             // D_800B7534.item
                work->held_weapon = D_800B7534.weapon;
                if (D_800B7534.item == 1 || D_800B7534.item == 12 || D_800B7534.item == 5 ||
                    D_800B7534.item == 6) {
                    D_800B7534.item = -1;
                }
                if (D_800B7534.weapon == 9 || D_800B7534.weapon == 4) {
                    D_800B7534.weapon = -1;
                }
                work->pos3.vx = 25000;
                work->pos3.vy = 10000;
                work->pos3.vz = -2000;
                work->pos2 = work->pos3;
                work->pos = work->pos2;
                work->look_at.vx = 0;
                work->look_at.vy = 0;
                work->look_at.vz = 0;
                work->look_goal = work->look_at;
                work->look_from.vx = work->pos3.vx;
                work->look_from.vy = work->pos3.vy;
                work->look_from.vz = work->pos3.vz;
                work->look_from.vx -= 1000;
                work->look_from.vy += 3000;
                work->look_from.vz -= 500;
                work->f920 = work->look_from;
                display_look_at(&chanl_channels[1], &work->look_from, &work->look_at, 320);
                camera_cam.shake = 0;
                camera_final.v.eye = work->look_from;
                camera_final.v.target = work->look_at;
                hindfight_voice(work, 9);
            } else if (work->step_time < 80) {
                work->pos3.vx = 10000;
                work->pos3.vy = 10000;
                work->pos3.vz = -2000;
                work->pos2 = work->pos3;
                work->pos = work->pos2;
                display_look_at(&chanl_channels[1], &work->look_from, &work->look_at, 320);
                camera_cam.shake = 0;
                camera_final.v.eye = work->look_from;
                camera_final.v.target = work->look_at;
                if (!(gv_frame_count & 3)) {
                    r.vx = rand_around(1024);
                    r.vy = rand_below(4096);
                    r.vz = 0;
                    p.vx = work->pos3.vx + rand_below(4096) + 1000;
                    p.vy = work->pos3.vy;
                    p.vz = work->pos3.vz + rand_around(2048);
                    geom_place(&p, &r);
                    ReadRotMatrix(&m);
                    spark2_new(&m);
                }
            } else {
                hindfight_noise(255, 32, &zero_vector);
            }
        } else {
            if (!var_link[11] || gamed_over_state) {
                work->view = HIND_VIEW_PLAY;
                return;
            }
            work->step = 9;
            work->step_time = 150;
            work->count = 5;
            work->pos3.vx = 30000;
            work->pos3.vy = 13000;
            work->pos3.vz = -10000;
            work->look_at = gamed_player_pos;
            work->look_from.vx = -11000;
            work->look_from.vy = 5000;
            work->look_from.vz = 6300;
            work->look_goal.vx = work->pos.vx;
            work->look_goal.vy = work->pos.vy;
            work->look_goal.vz = work->pos.vz;
            work->f920 = work->look_from;
            hindfight_direction(&work->look_from, &work->look_at, &dir);
            up.vx = 0;
            up.vy = 4096;
            up.vz = 0;
            geom_place(&work->look_from, &dir);
            geom_transform(&up, &up, 1);
            display_look_at(&chanl_channels[1], &work->look_from, &up, 320);
            camera_cam.shake = 0;
            camera_final.v.eye = work->look_from;
            camera_final.v.target = work->look_at;
            if (work->f8EC != -1) {
                GCL_ExecProc(work->f8EC, 0);
            }
            hindfight_ease_vec(&work->pos2, &work->pos3, 32);
        }
        break;
    case 9:
        if (!var_link[11] || gamed_over_state) {
            work->view = HIND_VIEW_PLAY;
            return;
        }
        if (!(gv_frame_count & 7)) {
            int back;

            r.vx = rand_around(1024);
            r.vy = rand_below(4096);
            r.vz = 0;
            back = rand_below(4096) + 1000;
            p.vx = work->pos3.vx - back;
            p.vy = work->pos3.vy - rand_below(2048);
            p.vz = work->pos3.vz + rand_around(2048);
            geom_place(&p, &r);
            ReadRotMatrix(&m);
            spark2_new(&m);
        }
        if (work->step_time > 0) {
            work->pos3.vx = 30000;
            work->pos3.vy = 13000;
            work->pos3.vz = -10000;
            work->look_goal.vx = work->pos.vx;
            work->look_goal.vy = work->pos.vy + 1000;
            work->look_goal.vz = work->pos.vz;
            hindfight_ease_svec(&work->look_at, &work->look_goal, 128);
            hindfight_direction(&work->look_from, &work->look_at, &dir);
            up.vx = 0;
            up.vy = 6096;
            up.vz = 0;
            geom_place(&work->look_from, &dir);
            geom_transform(&up, &up, 1);
            display_look_at(&chanl_channels[1], &work->look_from, &up, (150 - work->step_time) * 4 + 320);
            camera_cam.shake = 0;
            camera_final.v.eye = work->look_from;
            camera_final.v.target = work->look_at;
            hindfight_ease_vec(&work->pos2, &work->pos3, 32);
            if (work->step_time == 30) {
                work->f900 = 1;
            }
            if (work->step_time == 50) {
                sound_play_with(0, 127, 130);
            }
        } else {
            work->pos3.vx = 30000;
            work->pos3.vy = 13000;
            work->pos3.vz = -10000;
            work->look_goal.vx = work->pos.vx;
            work->look_goal.vy = work->pos.vy;
            work->look_goal.vz = work->pos.vz;
            hindfight_ease_svec(&work->look_at, &work->look_goal, 128);
            hindfight_direction(&work->look_from, &work->look_at, &dir);
            up.vx = 0;
            up.vy = 4096;
            up.vz = 0;
            geom_place(&work->look_from, &dir);
            geom_transform(&up, &up, 1);
            display_look_at(&chanl_channels[1], &work->look_from, &up, (150 - work->step_time) * 6 + 320);
            camera_cam.shake = 0;
            camera_final.v.eye = work->look_from;
            camera_final.v.target = work->look_at;
            hindfight_ease_vec(&work->pos2, &work->pos3, 32);
            work->step = 10;
            work->step_time = 30;
            work->fade = fadeio_new(0, 30);
        }
        break;
    case 10:
        if (!var_link[11] || gamed_over_state) {
            work->view = HIND_VIEW_PLAY;
            return;
        }
        if (work->step_time > 0) {
            work->look_goal.vx = work->pos.vx;
            work->look_goal.vy = work->pos.vy;
            work->look_goal.vz = work->pos.vz;
            hindfight_ease_svec(&work->look_at, &work->look_goal, 128);
            hindfight_direction(&work->look_from, &work->look_at, &dir);
            up.vx = 0;
            up.vy = 4096;
            up.vz = 0;
            geom_place(&work->look_from, &dir);
            geom_transform(&up, &up, 1);
            display_look_at(&chanl_channels[1], &work->look_from, &up, 1220);
            camera_cam.shake = 0;
            camera_final.v.eye = work->look_from;
            camera_final.v.target = work->look_at;
        } else {
            GM_GameStatus &= ~0x10000000;
            cinema_stop(work->cinema);
            work->cinema = 0;
            work->targets[0]->damaged &= ~4;
            work->targets[1]->damaged &= ~4;
            work->targets[2]->damaged &= ~4;
            work->phase = 3;
            work->mode = 0;
            work->step = 0;
            if (!gamed_over_state) {
                stagesnd_set_music(0xFF0000FE);
            }
        }
        break;
    }
    work->pos3.vx += rsin(gv_frame_count * 362) / 4;
    work->pos3.vy += rsin(gv_frame_count * 232) / 16;
    work->pos3.vz += rsin(gv_frame_count * 292) / 4;
}

// Mode 4, the dodge after a hit: to a point 10,000-14,095 off on x and z, 1,000-5,095 lower, voices 25-27 in turn (over
// 7/8 of hits left, sound 130 or 131 30 frames on); then back to kept_mode (the strafing run's step 5, 5 frames left).
void hindfight_dodge(hind_work *work)
{
    VECTOR d;
    SVECTOR v;

    switch (work->step) {
    case 0:
        if (work->d[0] * 7 / 8 < work->d[1]) {
            hindfight_sound_later(work, rand_below(4096) % 2 + 130);
        } else {
            switch (work->f8C4++ % 3) {
            case 0:
                hindfight_voice(work, 25);
                break;
            case 1:
                hindfight_voice(work, 26);
                break;
            case 2:
                hindfight_voice(work, 27);
                break;
            }
        }
        work->step = 4;
        work->step_time = rand_below(8) + 32;
        work->f8CC[1] = 1;
        v.vx = (rand_below(4096) + 10000) * (rand_below(2) * 2 - 1);
        v.vy = -1000 - rand_below(4096);
        v.vz = (rand_below(4096) + 10000) * (rand_below(2) * 2 - 1);
        work->pos3.vx += v.vx;
        work->pos3.vy += v.vy;
        work->pos3.vz += v.vz;
        work->angle += rand_around(256);
    case 4:
        if (work->step_time > 0) {
            d.vx = work->pos3.vx - work->pos2.vx;
            d.vz = work->pos3.vz - work->pos2.vz;
            SquareRoot0(d.vx * d.vx + d.vz * d.vz);
            hindfight_ease_vec(&work->pos3, &work->pos2, 32);
            hindfight_ease_vec(&work->pos2, &work->pos3, 32);
        } else {
            work->step = 5;
            work->step_time = rand_below(8) + 32;
            work->pos3 = work->pos;
        }
        break;
    case 5:
        if (work->step_time > 0) {
            hindfight_ease_vec(&work->pos2, &work->pos3, 16);
        } else {
            work->hit = 0;
            if (work->mode == 2) {
                work->step = 6;
                work->step_time = 0;
            } else if (work->kept_mode == 1 && work->kept_step == 5) {
                work->mode = work->kept_mode;
                work->step_time = 5;
                work->step = work->kept_step;
            } else {
                work->step = 0;
                work->mode = work->kept_mode;
            }
        }
        break;
    }
}

// Mode 2, the circle: round (9,000, 9,000) at 25,000 a step at a time (angle), lower when it or the player is under z
// 4,000; the aim near the player (aim_drift times the frames left, aim_offset added); then mode 1.
void hindfight_circle(hind_work *work)
{
    int turn;

    switch (work->step) {
    case 0:
        work->step = 4;
        work->step_time = rand_below(16) + 30;
        if (work->pos3.vz < 4000 || work->ctrl.pos.vz < 4000) {
            work->pos3.vy = 10000;
        } else {
            work->pos3.vy = (work->pos3.vy + 13000) / 2;
        }
    case 4:
        work->firing = 1;
        if (work->step_time > 0) {
            hindfight_ease_vec(&work->pos2, &work->pos3, 16);
        } else {
            work->step = 5;
            work->step_time = rand_below(16) + 20;
            work->count = rand_below(2);
            work->pos3.vx = rcos(work->angle) * 25000 / 4096 + 9000;
            work->pos3.vz = rsin(work->angle) * 25000 / 4096 + 9000;
            if (work->pos3.vz < 4000 || work->ctrl.pos.vz < 4000) {
                work->pos3.vy = (work->pos3.vy + 5000) / 2;
            } else {
                work->pos3.vy = (work->pos3.vy + 13000) / 2;
            }
            hindfight_shake(work);
        }
        break;
    case 5:
        if (work->step_time < 10) {
            work->firing = 1;
        }
        work->aim.vx = gamed_player_pos.vx + work->aim_offset.vx + work->aim_drift.vx * work->step_time;
        work->aim.vy = gamed_player_pos.vy + work->aim_offset.vy + work->aim_drift.vy * work->step_time;
        work->aim.vz = gamed_player_pos.vz + work->aim_offset.vz + work->aim_drift.vz * work->step_time;
        if (work->step_time > 0) {
            hindfight_ease_vec(&work->pos2, &work->pos3, 40);
        } else if (work->count > 0) {
            work->count--;
            work->step = 5;
            work->step_time = rand_below(16) + 40;
            if (rand_below(2)) {
                turn = rand_below(64) + 256;
                work->angle += turn;
            } else {
                turn = rand_below(64) + 256;
                work->angle -= turn;
            }
            work->pos3.vx = rcos(work->angle) * 25000 / 4096;
            work->pos3.vz = rsin(work->angle) * 25000 / 4096;
            if (work->pos3.vz < 4000 || work->ctrl.pos.vz < 4000) {
                work->pos3.vy = (work->pos3.vy + 8000) / 2;
            } else {
                work->pos3.vy = (work->pos3.vy + 15000) / 2;
            }
            hindfight_shake(work);
        } else {
            work->step = 6;
            work->step_time = rand_below(16) + 16;
        }
        break;
    case 6:
        if (work->step_time > 0) {
            hindfight_ease_vec(&work->pos2, &work->pos3, 32);
        } else {
            work->f8CC[0] = 1;
            work->step = 7;
            work->step_time = rand_below(32) + 70;
            work->angle += 2048;
            work->pos3.vx = rcos(work->angle) * 25000 / 4096 + 9000;
            work->pos3.vy = 13000;
            work->pos3.vz = rsin(work->angle) * 25000 / 4096 + 9000;
        }
        break;
    case 7:
        work->firing = 1;
        if (work->step_time > 0) {
            hindfight_ease_vec(&work->pos2, &work->pos3, 32);
        } else {
            work->mode = 1;
            work->step = 0;
        }
        break;
    }
}

// Mode 1, the strafing run: up to 10,000, round the room (angle, by way) at 30,000, 20,000 and 25,000, waits and counts
// by difficulty, voices 23, 24 and sound 132 in turn; then mode 2, or (3 in 4) again with under a fifth of hits left.
void hindfight_strafe(hind_work *work)
{
    int k;
    int a;
    int turn;

    switch (work->step) {
    case 0:
        work->step = 4;
        work->step_time = 20;
        work->pos3 = work->pos;
        work->pos3.vy = 10000;
        work->way = rand_below(2);
    case 4:
        work->firing = 1;
        if (work->step_time > 0) {
            hindfight_ease_vec(&work->pos2, &work->pos3, 8);
        } else {
            work->angle &= 0xFFF;
            if (work->angle >= 257 && work->angle <= 1791) {
                work->step = 4;
                work->step_time = 2;
                switch (var_link[1]) {
                case 0:
                case 1:
                    k = 8;
                    break;
                case 2:
                    k = 16;
                    break;
                case 3:
                    k = 16;
                    break;
                default:
                    k = 32;
                    break;
                }
                if (work->angle < 1024) {
                    work->angle -= k;
                } else {
                    work->angle += k;
                }
                work->pos3.vy = 13000;
            } else {
                work->step = 5;
                switch (var_link[1]) {
                case 0:
                case 1:
                    work->step_time = rand_below(32) + 70;
                    work->count = rand_below(4) * 4 + 4;
                    break;
                case 2:
                    work->step_time = rand_below(16) + 20;
                    work->count = rand_below(2) + 3;
                    break;
                case 3:
                    work->step_time = rand_below(16) + 20;
                    work->count = rand_below(2) + 2;
                    break;
                case 4:
                    work->step_time = rand_below(8) + 20;
                    work->count = rand_below(2) + 2;
                    break;
                }
                work->pos3.vy = 13000;
            }
            work->pos3.vx = rcos(work->angle) * 8;
            work->pos3.vz = rsin(work->angle) * 8;
        }
        break;
    case 5:
        if (work->step_time > 0) {
            switch (var_link[1]) {
            case 0:
            case 1:
                hindfight_ease_vec(&work->pos2, &work->pos3, 40);
                break;
            case 2:
            case 3:
                hindfight_ease_vec(&work->pos2, &work->pos3, 32);
                break;
            case 4:
                hindfight_ease_vec(&work->pos2, &work->pos3, 16);
                break;
            }
        } else if (work->count > 0) {
            work->count--;
            work->step = 5;
            switch (var_link[1]) {
            case 0:
            case 1:
                work->step_time = rand_below(32) + 30;
                break;
            case 2:
                work->step_time = rand_below(16) + 20;
                break;
            case 3:
                work->step_time = rand_below(16) + 20;
                break;
            case 4:
                work->step_time = rand_below(8) + 15;
                break;
            }
            if (work->angle >= 257 && work->angle <= 1791) {
                if (work->angle > 1024) {
                    work->way = 1;
                } else {
                    work->way = 0;
                }
                work->count = rand_below(4) * 2 + 4;
            } else if (work->angle >= 2561 && work->angle <= 3586) {
                if (!(gv_frame_count & 63) && !rand_below(2)) {
                    work->count = rand_below(4) * 2 + 4;
                    work->way = 1 - work->way;
                }
            }
            if (work->way) {
                work->angle += 256;
            } else {
                work->angle -= 256;
            }
            work->pos3.vx = rcos(work->angle) * 30000 / 4096;
            work->pos3.vz = rsin(work->angle) * 30000 / 4096;
            work->pos3.vy = (work->pos3.vy - 15000) / 2;
        } else {
            work->angle &= 0xFFF;
            work->count = rand_below(2);
            work->step_time = rand_below(16) + 60;
            if (work->way) {
                work->angle += 256;
            } else {
                work->angle -= 256;
            }
            work->step = 6;
        }
        break;
    case 6:
        if (work->step_time > 0) {
            hindfight_ease_vec(&work->pos2, &work->pos3, 16);
        } else {
            work->f8CC[2] = 1;
            work->step = 7;
            work->step_time = rand_below(16) + 60;
            a = work->angle;
            if (work->way) {
                a += rand_below(256);
            } else {
                a -= rand_below(256);
            }
            if (work->angle < 501 || work->angle > 1599) {
                work->angle = a;
            }
            work->pos3.vx = rcos(work->angle) * 20000 / 4096;
            work->pos3.vy = 10000;
            work->pos3.vz = rsin(work->angle) * 20000 / 4096;
        }
        break;
    case 7:
        if (work->step_time > 0) {
            hindfight_ease_vec(&work->pos2, &work->pos3, 4);
        } else {
            work->step = 8;
            switch (var_link[1]) {
            case 0:
            case 1:
                work->step_time = rand_below(8) + 32;
                work->count = rand_below(2) + 2;
                break;
            case 2:
                work->step_time = rand_below(8) + 32;
                work->count = rand_below(2) + 1;
                break;
            case 3:
                work->step_time = rand_below(4) + 32;
                work->count = rand_below(2) + 1;
                break;
            default:
                work->step_time = rand_below(4) + 16;
                work->count = rand_below(2) + 1;
                break;
            }
            work->pos3.vx = rcos(work->angle) * 25000 / 4096;
            work->pos3.vz = rsin(work->angle) * 25000 / 4096;
            work->pos3.vy = (work->pos3.vy + 10000) / 2;
            switch (work->f8C0++ % 4) {
            case 0:
                hindfight_sound(0, &work->sound_at, 132);
                break;
            case 1:
                hindfight_voice(work, 23);
                break;
            case 2:
                hindfight_sound(0, &work->sound_at, 132);
                break;
            case 3:
                hindfight_voice(work, 24);
                break;
            }
        }
        break;
    case 8:
        work->firing = 1;
        if (work->step_time > 0) {
            switch (var_link[1]) {
            case 0:
            case 1:
                hindfight_ease_vec(&work->pos2, &work->pos3, 64);
                break;
            case 2:
                hindfight_ease_vec(&work->pos2, &work->pos3, 64);
                break;
            case 3:
                hindfight_ease_vec(&work->pos2, &work->pos3, 64);
                break;
            default:
                hindfight_ease_vec(&work->pos2, &work->pos3, 32);
                break;
            }
        } else if (work->count > 0) {
            work->count--;
            work->step = 8;
            work->step_time = rand_below(8) + 32;
            work->way = rand_below(2);
            if (work->way) {
                turn = rand_around(128) - 512;
                work->angle -= turn;
            } else {
                turn = rand_around(128) - 512;
                work->angle += turn;
            }
            work->pos3.vx = rcos(work->angle) * 25000 / 4096 + 5000;
            work->pos3.vz = rsin(work->angle) * 25000 / 4096 + 5000;
            if (work->pos3.vz < 4000) {
                work->pos3.vy = (work->pos3.vy + 13000) / 2;
            } else {
                work->pos3.vy = (work->pos3.vy + 10000) / 2;
            }
        } else if (work->d[1] < work->d[0] / 5 && rand_below(4) < 3) {
            work->step = 5;
            work->step_time = rand_below(32) + 30;
            work->count = rand_below(4) * 4 + 4;
            work->angle &= 0xFFF;
            work->angle = (work->angle / 512 & 15) * 512 + 256;
            work->pos3.vx = rcos(work->angle) * 30000 / 4096;
            work->pos3.vz = rsin(work->angle) * 30000 / 4096;
            work->pos3.vy = (work->pos3.vy + 10000) / 2;
        } else {
            work->mode = 2;
            work->step = 0;
        }
        break;
    }
}

// The turn half a circle on (angle), kept out of 257 to 1,791 (256 or 1,792), the goal at 43 times its sine and cosine
// and halfway up to 10,000; step 5 for 100 frames, the way at random.
// Not built: kept as assembly until it matches (open-items.md).
void hindfight_turn_back(hind_work *work)
{
    hindfight_shake(work);
    work->step = 5;
    work->step_time = 100;
    work->way = rand_below(2);
    work->angle = (work->angle + 2048) & 0xFFF;
    if (work->angle >= 257 && work->angle <= 1791) {
        if (work->angle < 1024) {
            work->angle = 256;
        } else {
            work->angle = 1792;
        }
    }
    work->pos3.vx = rcos(work->angle) * 43;
    work->pos3.vy = (work->pos3.vy + 10000) / 2;
    work->pos3.vz = rsin(work->angle) * 43;
}

// The turn stepped on by the difficulty (64, 70, 72 or 74 a step, the way at times turned about), the goal at 32,000 up
// and the count's half plus 29 times the turn's sine and cosine; step 6.
void hindfight_turn_on(hind_work *work)
{
    int k;

    hindfight_shake(work);
    work->step = 6;
    work->step_time = rand_below(8) + 16;
    switch (var_link[1]) {
    case 0:
    case 1:
        if (work->count < 10 && !(work->count & 3) && !rand_below(2)) {
            work->way = 1 - work->way;
        }
        k = 64;
        break;
    case 2:
        if ((work->count == 5 || work->count == 10) && !rand_below(2)) {
            work->way = 1 - work->way;
        }
        k = 70;
        break;
    case 3:
        if ((work->count == 5 || work->count == 10) && !rand_below(2)) {
            work->way = 1 - work->way;
        }
        k = 72;
        break;
    default:
        if (work->count == 5 && !rand_below(2)) {
            work->way = 1 - work->way;
        }
        k = 74;
        break;
    }
    if (work->way) {
        work->angle += k;
    } else {
        work->angle -= k;
    }
    work->pos3.vx = rcos(work->angle) * (work->count / 2 + 29);
    work->pos3.vy = 32000;
    work->pos3.vz = rsin(work->angle) * (work->count / 2 + 29);
}

// Mode 0, the turning run: up to 13,000; over two thirds of the hits left, 24 turns aiming at the goal and back
// (hindfight_turn_on, hindfight_turn_back), else out to 30,000 at 25,000 up and on; then mode 2.
void hindfight_turning(hind_work *work)
{
    switch (work->step) {
    case 0:
        work->step = 4;
        work->step_time = 0;
        work->pos3 = work->pos;
        work->pos3.vy = 13000;
    case 4:
        if (work->step_time > 0) {
            hindfight_ease_vec(&work->pos2, &work->pos3, 32);
        } else {
            work->step = 7;
            work->step_time = 0;
        }
        break;
    case 5:
        if (work->step_time > 0) {
            hindfight_ease_vec(&work->pos2, &work->pos3, 128);
            work->firing = 1;
        } else if (work->d[0] * 2 / 3 < work->d[1]) {
            if (angle_diff_signed(work->angle, work->ctrl.turn.vy) > 0) {
                work->way = 1;
            } else {
                work->way = 0;
            }
            work->count = 24;
            hindfight_turn_on(work);
        } else {
            work->step = 8;
            work->step_time = rand_below(16) + 32;
            work->pos3.vx = rcos(work->angle) * 30000 / 4096;
            work->pos3.vy = 25000;
            work->pos3.vz = rsin(work->angle) * 30000 / 4096;
            work->angle = (work->angle + (rand_around(126) + 700) * (rand_below(2) * 2 - 1)) & 0xFFF;
        }
        break;
    case 6:
        if (work->count >= 10) {
            work->aim = work->pos3;
        }
        if (work->step_time > 0) {
            hindfight_ease_vec(&work->pos2, &work->pos3, 64);
        } else if (work->count > 0) {
            hindfight_turn_on(work);
            work->count--;
        } else {
            work->step = 7;
            work->step_time = 10;
        }
        break;
    case 7:
        if (work->step_time > 0) {
            hindfight_ease_vec(&work->pos2, &work->pos3, 32);
        } else {
            work->f8CC[0] = 1;
            hindfight_turn_back(work);
        }
        break;
    case 8:
        if (work->step_time > 0) {
            hindfight_ease_vec(&work->pos2, &work->pos3, 128);
        } else {
            work->mode = 2;
            work->step = 0;
        }
        break;
    }
}

// The Hind's move with 'b' 3: the aim, smoke under a third of hits; the first missile above 9,000 as missile_time runs
// out (sound 129 under two thirds); the phase, sway, height off the view's, the place eased to pos2, heading; sounds.
// Not built: kept as assembly until it matches (open-items.md).
void hindfight_act(hind_work *work)
{
    SVECTOR rot;
    SVECTOR goal;
    SVECTOR v;
    SVECTOR at;
    int step;
    int dy;
    int t;
    int dist;
    int k;
    int moved;
    int ax;
    int az;

    work->firing = 0;
    work->angle = (work->angle + 4096) & 0xFFF;
    work->aim.vx = gamed_player_pos.vx;
    work->aim.vy = gamed_player_pos.vy;
    work->aim.vz = gamed_player_pos.vz;
    work->sway_time++;
    work->step_time--;
    work->wait--;
    if (work->missile_time > 0) {
        work->missile_time--;
    }
    if (work->d[1] < work->d[0] / 3 && !(gv_frame_count & 3)) {
        hindfight_smoke(work);
    }
    if (work->mode != 4 && !work->phase && work->ctrl.pos.vy > 9000) {
        if (work->missile_time == 0) {
            work->missile_time = -1;
            work->phase = 1;
            work->mode = 0;
            work->step = 0;
        } else if (work->d[1] < work->d[0] * 2 / 3 && work->missile_time > 0) {
            hindfight_sound(0, &work->sound_at, 129);
            work->missile_time = -1;
            work->phase = 1;
            work->mode = 0;
            work->step = 0;
        }
    }
    switch (work->phase) {
    case 0:
        if (work->mode != 4 && work->hit) {
            work->kept_mode = work->mode;
            work->mode = 4;
            work->kept_step = work->step;
            work->step = 0;
        }
        switch (work->mode) {
        case 0:
            hindfight_turning(work);
            break;
        case 1:
            hindfight_strafe(work);
            break;
        case 2:
            hindfight_circle(work);
            break;
        case 4:
            hindfight_dodge(work);
            break;
        }
        break;
    case 1:
        if (!work->mode) {
            hindfight_missile_1(work);
        }
        break;
    case 2:
        if (!work->mode) {
            hindfight_missile_2(work);
        }
        break;
    case 3:
        work->fA74 = 1;
        GV_DestroyActor(&work->head);
        break;
    }
    t = work->sway_time;
    work->pos2.vx += rsin(t * 23) - rsin((t - 1) * 23);
    work->pos2.vz += rsin(t * 32) - rsin((t - 1) * 32);
    if (amissile_flying == 1) {
        work->f93C = 1;
    } else if (!work->phase && work->pos3.vy > 0) {
        if (work->pos2.vy > 20000) {
            work->pos2.vy = 20000;
        }
        if (camera_final.v.eye.vy < 10000) {
            if (!work->f93C) {
                work->f93C = 1;
                work->pos2.vy += 5000;
                work->pos.vy = work->pos2.vy;
            }
            work->pos2.vy -= (work->pos2.vy - 15000) / 16;
        } else {
            if (work->f93C == 1) {
                work->f93C = 0;
                work->pos2.vy -= 5000;
                work->pos.vy = work->pos2.vy;
            }
            work->pos2.vy -= (work->pos2.vy - 10000) / 16;
        }
    }
    if (GM_GameStatus & 0x50) {
        at.vx = (camera_final.v.eye.vx * 31 + work->pos.vx) / 32;
        at.vy = camera_final.v.eye.vy;
        at.vz = (camera_final.v.eye.vz * 31 + work->pos.vz) / 32;
    } else {
        at.vx = (gamed_player_pos.vx * 31 + work->pos.vx) / 32;
        at.vy = gamed_player_pos.vy;
        at.vz = (gamed_player_pos.vz * 31 + work->pos.vz) / 32;
    }
    dist = SquareRoot0(at.vx * at.vx + at.vy * at.vy + at.vz * at.vz);
    work->sound_at = at;
    moved = dist - work->sound_dist;
    work->sound_dist = dist;
    if (work->f900) {
        hindfight_ease(&work->pos.vx, &work->pos2.vx, &step, 4);
        v.vx = step / 2;
        hindfight_ease(&work->pos.vy, &work->pos2.vy, &dy, 4);
        v.vy = 0;
        hindfight_ease(&work->pos.vz, &work->pos2.vz, &step, 4);
        v.vz = -step / 2;
    } else {
        hindfight_ease(&work->pos.vx, &work->pos2.vx, &step, 32);
        v.vx = step / 2;
        hindfight_ease(&work->pos.vy, &work->pos2.vy, &dy, 16);
        v.vy = 0;
        hindfight_ease(&work->pos.vz, &work->pos2.vz, &step, 32);
        v.vz = -step / 2;
    }
    if (v.vx > 128) {
        v.vx = 128;
    } else if (v.vx < -128) {
        v.vx = -128;
    }
    if (v.vz > 128) {
        v.vz = 128;
    } else if (v.vz < -128) {
        v.vz = -128;
    }
    az = (work->aim.vz - work->pos.vz) >> 1;
    ax = (work->aim.vx - work->pos.vx) >> 1;
    rot.vx = 0;
    rot.vy = work->ctrl.rot.vy;
    rot.vz = 0;
    geom_place(&zero_vector, &rot);
    geom_transform(&v, &v, 1);
    goal.vx = v.vz;
    goal.vy = ratan2(ax, az) & 0xFFF;
    goal.vz = v.vx;
    switch (work->mode) {
    case 0:
        hindfight_ease_rot(&work->ctrl.turn, &goal, 64);
        break;
    case 1:
        hindfight_ease_rot(&work->ctrl.turn, &goal, 16);
        break;
    case 2:
        hindfight_ease_rot(&work->ctrl.turn, &goal, 32);
        break;
    case 4:
        switch (work->step) {
        case 4: {
            SVECTOR e;
            int off;

            e = goal;
            off = work->step_time / 10 * 512 - 256;
            e.vy += off;
            hindfight_ease_rot(&work->ctrl.turn, &e, 32);
        }
        case 5: {
            SVECTOR g;
            int off;

            g = goal;
            off = work->step_time / 10 * 256 - 128;
            g.vy -= off;
            hindfight_ease_rot(&work->ctrl.turn, &g, 32);
            break;
        }
        }
        break;
    }
    if (work->f900) {
        if (!(gv_frame_count & 15) || !rand_below(16)) {
            SVECTOR e;

            k = dist / 8;
            e = work->ctrl.pos;
            e.vx += rand_below(32768) % k;
            e.vy += rand_below(32768) % k / 4;
            e.vz += rand_below(32768) % (dist / 8);
            explosion_random(&e);
            sound_play_with(0, 63, 176);
            sound_play_with(0, 63, 41);
            if (rand_below(2)) {
                sound_play_with(0, 63, 39);
            }
            if (rand_below(2)) {
                sound_play_with(0, 63, 40);
            }
            work->ctrl.turn.vx += rand_around(512);
            work->ctrl.turn.vy += rand_around(512);
            work->motor = 255;
        }
        gamed_motor_on = rand_below(2);
        gamed_motor_level = work->motor;
        work->motor -= 8;
        hindfight_ease_rot(&work->ctrl.turn, &goal, 16);
    }
    if (work->sound_wait > 0 && --work->sound_wait == 0) {
        hindfight_sound(0, &at, work->sound_se);
    }
    if (work->f940 == -1) {
        work->f940 = 1;
        if (!gamed_over_state) {
            stagesnd_set_music(0x01000002);
        }
    }
    if (var_link[11] && !gamed_over_state) {
        if (!work->f940 && work->ctrl.pos.vy > 0) {
            work->f940 = 1;
            stagesnd_set_music(0x01FFFF03);
            if (!gamed_over_state) {
                stagesnd_set_music(0xFF0000FE);
            }
            work->f944 = 30;
        } else if (work->f940 == 1 && work->ctrl.pos.vy < 0) {
            work->f940 = 0;
            hindfight_sound(0, &work->ctrl.pos, 200);
            sound_play_with(0, 127, 204);
            if (!gamed_over_state) {
                stagesnd_set_music(0x01FFFF09);
            }
        }
    }
    if (work->f8CC[0] == 2) {
        work->f8CC[0] = 3;
        hindfight_sound_2(work->sound_dist, &at, 182);
    } else if (work->f8CC[0] == 3) {
        work->f8CC[0] = 4;
        hindfight_sound_2(work->sound_dist, &at, 183);
    } else if (work->f8CC[0] == 4) {
        work->f8CC[0] = 5;
        hindfight_sound_2(work->sound_dist, &at, 184);
    }
    if (work->phase >= 2) {
        if (mts_get_vbl_count() - work->f8D8 >= 12) {
            work->f8D8 = mts_get_vbl_count();
            if (work->view != HIND_VIEW_MISSILE_1) {
                hindfight_sound_2(work->sound_dist, &at, 186);
            } else {
                sound_play_with(0, 127, 186);
            }
        }
    } else if (mts_get_vbl_count() - work->f8D8 >= 8) {
        work->f8D8 = mts_get_vbl_count();
        switch (work->f8CC[0]) {
        case 0:
            hindfight_sound_2(work->sound_dist, &at, 181);
            break;
        case 1:
            hindfight_sound_2(work->sound_dist, &at, 181);
            if (abs(work->pos.vx) < 10000 && abs(work->pos.vz) < 10000) {
                work->f8CC[0] = 2;
                sound_play_with(0, 127, 179);
            }
            break;
        case 5:
            hindfight_sound_2(work->sound_dist, &at, 185);
            if (!moved) {
                work->f8CC[0] = 0;
            }
            break;
        }
    }
    if (mts_get_vbl_count() - work->f8DC >= 4) {
        work->f8DC = mts_get_vbl_count();
        if (work->firing == 1) {
            hindfight_sound_2(work->sound_dist, &at, 177);
        }
    }
    if (work->f8CC[1] == 1) {
        work->f8CC[1] = 0;
        hindfight_sound_2(work->sound_dist, &at, 176);
    }
    if (work->f8CC[2] == 1) {
        work->f8CC[2] = 0;
        hindfight_sound_2(0, &at, 180);
    }
    work->body.rots[1].vy -= work->r_turn[0];
    work->body.rots[2].vx -= work->r_turn[1];
}

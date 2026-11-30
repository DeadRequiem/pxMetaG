// The wolf dogs (s09a, s12b, s12c).
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "object.h"
#include "motion.h"
#include "target.h"
#include "control.h"
#include "map.h"
#include "light.h"
#include "geom.h"
#include "sound.h"
#include "message.h"
#include "gamed.h"
#include "gcl.h"
#include "gvd.h"
#include "util.h"
#include "prim.h"
#include "mark.h"
#include "line.h"
#include "pad.h"
#include "homing.h"
#include "display.h"
#include "opack.h"
#include "chanl.h"
#include "cache.h"
#include "blood.h"
#include "smokefx.h"
#include "statefx.h"

#define ABS(x) ((x) >= 0 ? (x) : -(x))

typedef struct {
    actor head;
    int map;
    int name;
    control ctrl[3];
    gm_object_full obj[3];
    int full_model[3];
    dg_kmd *kmd_low;
    dg_kmd *kmd_full;
    motion_ctrl motions[3];
    motion_joint joints[3][19];
    SVECTOR motion_rots[3][18];
    SVECTOR rots[3][18];
    SVECTOR goal[3];
    MATRIX lights[3][2];
    target *body_targets[3];
    target targets[3];
    homing_target *homings[3];
    short last_dog;
    short n_points[2];
    short point[2];
    short prev_point[2];
    SVECTOR route[2][32];
    char unknown_1486[0x1488 - 0x1486];
    int f1488[3];
    int cur_action[3];
    short pitch[3];
    char unknown_14A6[0x14A8 - 0x14A6];
    int zone[3];
    int f14B4;
    int mark_wait[3];
    int f14C4;
    int f14C8[3];
    int f14D4[3];
    int f14E0[3];
    int f14EC[3];
    int state[3];
    int prev_state[3];
    int sub[3];
    int player_dist[3];
    int pair_dist;
    SVECTOR dirs[3];
    int f1544[3];
    int wait[3];
    int frames[3];
    int f1568[3];
    int f1574[3];
    int f1580[3];
    int f158C[3];
    int f1598[3];
    int f15A4[3];
    int f15B0[3];
    int shown[3];
    int gone[3];
    char unknown_15D4[0x15DC - 0x15D4];
    int f15DC;
    int player_zone;
    char unknown_15E4[0x15E8 - 0x15E4];
    SVECTOR player_pos;
    char unknown_15F0[0x15F4 - 0x15F0];
    int f15F4;
    int f15F8;
    int f15FC;
    int f1600;
    int f1604;
    int f1608;
    int scene_step;
    int f1610;
    int f1614;
    int f1618;
    SVECTOR quads[3][4];
    dg_prim *prims[3];
    int f1688;
    SVECTOR noise;
    char unknown_1694[0x1698 - 0x1694];
    int actions[30];
    char unknown_1710[0x1740 - 0x1710];
    int f1740;
    int f1744;
    int f1748;
    SVECTOR f174C;
    SVECTOR f1754;
    SVECTOR cam_eye;
    SVECTOR cam_at;
    int saved_item;
    int saved_weapon;
    int vibrate;
    int f1778;
    int downs;
    int max_downs;
    int f1784;
    int f1788;
    SVECTOR f178C;
    int kerchief_proc;
    int f1798;
    int f179C;
    int f17A0;
    int f17A4;
    int f17A8;
    int f17AC;
    int box_proc;
    int boxes;
    char unknown_17B8[0x17D0 - 0x17B8];
    int f17D0[3];
    int f17DC[3];
} dog_work;

extern int map_shown;
extern int gamed_motor_on;
extern int gamed_motor_level;
extern SVECTOR gamed_player_pos;
extern SVECTOR zero_vector;
extern SVECTOR noise_pos;
extern gm_object *player_object;
extern SVECTOR dog_point;
extern int dog_flags;
extern SVECTOR dog_blood_move;          // {0, 0, 100}
extern SVECTOR dog_blood_turn;          // {-1024, 0, 0}
extern int GM_GameStatus;
extern dg_chanl D_800B416C;
extern short D_800B9F7A;                // within camera_cam
extern unsigned char dog_model[];       // "wolfdog"
extern unsigned char dog_motion2[];     // "wolfdog2"
extern unsigned char dog_shadow_tex[];  // "shadow"
extern unsigned char dog_low_model[];   // "dog_low"
extern char dog_file[];                 // "dog.c"

int GM_ConfigMotionControl(gm_object *obj, motion_ctrl *m, int name, motion_joint *a_joints, motion_joint *b_joints,
                           control *ctrl, SVECTOR *rots);
int GM_ConfigMotionAdjust(gm_object *obj, SVECTOR *adjust);
void *wolf_eye_new(MATRIX *follow, int *on);
extern SVECTOR dog_shadow_corners[2];        // dogs 0 and 1: {500, 0, 1000}, {-500, 0, 1000}
extern SVECTOR dog_shadow_corners_small[2];  // dog 2: half those

void dog_step_sound(dog_work *work, int i)
{
    int t;

    t = work->frames[i] % 32;
    switch (i) {
    case 0:
        if (t == 0) {
            sound_play_kind(&work->ctrl[0].pos, 160, 0);
        } else if (t == 15) {
            sound_play_kind(&work->ctrl[0].pos, 161, 0);
        }
        break;
    case 1:
        if (t == 0) {
            sound_play_kind(&work->ctrl[1].pos, 162, 0);
        } else if (t == 15) {
            sound_play_kind(&work->ctrl[1].pos, 163, 0);
        }
        break;
    case 2:
        if (t == 0 || t == 15) {
            sound_play_kind(&work->ctrl[2].pos, 166, 0);
        } else if (t == 7 || t == 23) {
            sound_play_kind(&work->ctrl[2].pos, 167, 0);
        }
        break;
    }
}

void dog_pant_sound(dog_work *work, int i)
{
    if (!(work->frames[i] & 7)) {
        switch (i) {
        case 0:
            sound_play_kind(&work->ctrl[0].pos, 164, 0);
            break;
        case 1:
            sound_play_kind(&work->ctrl[1].pos, 165, 0);
            break;
        }
    }
}

void dog_hide(dog_work *work, int i)
{
    work->shown[i] = 0;
    work->prims[i]->flags |= 0x100;
    work->obj[i].head.objs->flags |= 0x80;
}

void dog_show(dog_work *work, int i)
{
    work->shown[i] = 1;
    work->prims[i]->flags &= ~0x100;
    work->obj[i].head.objs->flags &= ~0x80;
}

void dog_vibrate(dog_work *work)
{
    if (work->vibrate > 0) {
        gamed_motor_on = 1;
        gamed_motor_level = 255;
        work->vibrate--;
    } else {
        work->vibrate = 0;
    }
}

void dog_apart(dog_work *work, int i)
{
    int s;

    s = work->state[i];
    if (s == 10 || s == 11 || s == 12 || s == 13) {
        return;
    }
    if (work->pair_dist > 500) {
        return;
    }
    if ((gamed_player_pos.vx > -3500 && gamed_player_pos.vx < 7000 && gamed_player_pos.vz > 2000 &&
         gamed_player_pos.vz < 7500) ||
        (gamed_player_pos.vx > -14000 && gamed_player_pos.vx < -4000 && gamed_player_pos.vz > -2000 &&
         gamed_player_pos.vz < 8000)) {
        if (ABS(work->ctrl[0].pos.vx - work->ctrl[1].pos.vx) < 500) {
            if (work->ctrl[0].pos.vx < work->ctrl[1].pos.vx) {
                if (!work->ctrl[0].touch) {
                    work->goal[0].vx -= 20;
                    work->ctrl[0].pos.vx -= 20;
                    work->wait[0] = rand_below(128) + 30;
                }
                if (!work->ctrl[1].touch) {
                    work->goal[1].vx += 20;
                    work->ctrl[1].pos.vx += 20;
                    work->wait[1] = rand_below(128) + 30;
                }
            } else {
                if (!work->ctrl[0].touch) {
                    work->goal[0].vx += 20;
                    work->ctrl[0].pos.vx += 20;
                    work->wait[0] = rand_below(128) + 30;
                }
                if (!work->ctrl[1].touch) {
                    work->goal[1].vx -= 20;
                    work->ctrl[1].pos.vx -= 20;
                    work->wait[1] = rand_below(128) + 30;
                }
            }
        }
    } else if (gamed_player_pos.vx > 2000 && gamed_player_pos.vx < 10000 && gamed_player_pos.vz > -2000 &&
               gamed_player_pos.vz < 1500) {
        if (ABS(work->ctrl[0].pos.vz - work->ctrl[1].pos.vz) < 500) {
            if (work->ctrl[0].pos.vz < work->ctrl[1].pos.vz) {
                if (!work->ctrl[0].touch) {
                    work->goal[0].vz -= 20;
                    work->ctrl[0].pos.vz -= 20;
                    work->wait[0] = rand_below(128) + 30;
                }
                if (!work->ctrl[1].touch) {
                    work->goal[1].vz += 20;
                    work->ctrl[1].pos.vz += 20;
                    work->wait[1] = rand_below(128) + 30;
                }
            } else {
                if (!work->ctrl[0].touch) {
                    work->goal[0].vz += 20;
                    work->ctrl[0].pos.vz += 20;
                    work->wait[0] = rand_below(128) + 30;
                }
                if (!work->ctrl[1].touch) {
                    work->goal[1].vz -= 20;
                    work->ctrl[1].pos.vz -= 20;
                    work->wait[1] = rand_below(128) + 30;
                }
            }
        }
    }
}

// The index in codes of the last message received whose first word is one of them; -1 for none.
int dog_message_which(unsigned short name, int n, unsigned short *codes)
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

void dog_zero_rots(dog_work *work, int n, int i)
{
    SVECTOR *v;
    int j;

    v = work->rots[i];
    for (j = 0; j < n; j++) {
        *v++ = zero_vector;
    }
}

int dog_zone(dog_work *work, int sub, int i)
{
    control *ctrl;

    ctrl = &work->ctrl[i];
    if (ctrl->pos.vx > -14000 && ctrl->pos.vx < -4000 && ctrl->pos.vz > -2000 && ctrl->pos.vz < 8000) {
        if (gamed_flags & 0x202) {
            work->sub[i] = sub;
            work->goal[i] = ctrl->pos;
            ctrl->turn.vy = work->dirs[i].vy;
            work->wait[i] = i * 60 + 20;
            return 1;
        }
        if (ctrl->pos.vz < 3000 && gamed_player_pos.vz > 2500 && work->state[i] != 3) {
            work->state[i] = 10;
            work->sub[i] = 0;
            return 1;
        }
        if (ctrl->pos.vz > 2000 && gamed_player_pos.vz < 2500) {
            work->state[i] = 11;
            work->sub[i] = 0;
            return 1;
        }
    } else if (ctrl->pos.vx > 2000 && ctrl->pos.vx < 10000 && ctrl->pos.vz > -2000 && ctrl->pos.vz < 1500) {
        if (gamed_flags & 0x202) {
            work->sub[i] = sub;
            work->goal[i] = ctrl->pos;
            ctrl->turn.vy = work->dirs[i].vy;
            work->wait[i] = i * 60 + 20;
            return 1;
        }
        if (ctrl->pos.vx < 6500 && gamed_player_pos.vx > 6000 && work->state[i] != 12 && work->state[i] != 3) {
            work->state[i] = 12;
            work->sub[i] = 0;
            work->f1598[i] = 0;
            return 1;
        }
        if (ctrl->pos.vx > 5500 && gamed_player_pos.vx < 6000 && work->state[i] != 13) {
            work->state[i] = 13;
            work->sub[i] = 0;
            work->f1598[i] = 0;
            return 1;
        }
    } else if (ctrl->pos.vx > -500 && ctrl->pos.vx < 3500 && ctrl->pos.vz > 500 && ctrl->pos.vz < 2000) {
        work->sub[i] = sub;
        work->goal[i] = ctrl->pos;
        ctrl->turn.vy = work->dirs[i].vy;
        work->wait[i] = i * 60 + 20;
        return 2;
    }
    return 0;
}

void dog_check_bark(dog_work *work, int i)
{
    int v;

    if (work->scene_step < 2 && !work->f1604) {
        v = var_link[15];
        if (((v == 22 || (v == 2 && (work->boxes & 1)) || (v == 3 && (work->boxes & 2)) ||
              (v == 4 && (work->boxes & 4))) &&
             work->f14C8[i] <= 0 && work->f1608 != 1) ||
            work->f1608 == 1) {
            work->f14C8[i] = rand_below(64) + 30;
            if (!work->f158C[i] && !work->f1598[i] && work->state[i] != 5) {
                work->f1598[i] = 1;
                work->state[i] = 5;
                work->sub[i] = 0;
                dog_zero_rots(work, 18, i);
            }
        } else if (!work->f158C[i] && work->f1598[i] == 1 && work->f15B0[i] <= 0 && work->f14C8[i] <= 0 &&
                   work->state[i] != 3) {
            work->f14C8[i] = rand_below(64) + 30;
            work->f1598[i] = 0;
            work->f15B0[i] = 0;
            work->state[i] = 3;
            work->sub[i] = 0;
            dog_zero_rots(work, 18, i);
        }
    }
}

void dog_count_press(dog_work *work)
{
    if (pads[0].press) {
        work->f1600++;
    } else {
        work->f1600 = 0;
    }
}

void dog_bite(dog_work *work, int i, int life)
{
    target *t;
    control *ctrl;
    int m;
    int a;

    if (gamed_flags & 0x580) {
        return;
    }
    t = &work->targets[i];
    t->life = life;
    ctrl = &work->ctrl[i];
    m = 1;
    a = ABS(ctrl->step.vx);
    if (a > m) {
        m = a;
    }
    a = ABS(ctrl->step.vy);
    if (a > m) {
        m = a;
    }
    a = ABS(ctrl->step.vz);
    if (a > m) {
        m = a;
    }
    if (m > 128) {
        t->hit_push.vx = ctrl->step.vx * 128 / m;
        t->hit_push.vy = ctrl->step.vy * 128 / m;
        t->hit_push.vz = ctrl->step.vz * 128 / m;
    } else {
        t->hit_push = ctrl->step;
    }
    GM_MoveTarget(t, &ctrl->pos);
    if (target_damage(t)) {
        sound_play_with(0, 63, 37);
    }
}

int dog_near(dog_work *work, int kind)
{
    if (kind == 0 || (kind == 1 && work->pair_dist < 2000)) {
        return 1;
    }
    return 0;
}

void dog_bite_player(dog_work *work, int i, int life)
{
    target *t;

    if (gamed_flags & 0x800580) {
        return;
    }
    t = &work->targets[i];
    t->life = life;
    t->hit_push.vx = rand_below(32);
    t->hit_push.vy = rand_below(32);
    t->hit_push.vz = rand_below(32);
    GM_MoveTarget(t, &gamed_player_pos);
    target_damage(t);
}

// rot faces from a towards b (vx and vy, vz 0); the distance on x and z.
int dog_face(SVECTOR *a, SVECTOR *b, SVECTOR *rot)
{
    SVECTOR d;
    int y;
    int len;

    vec_sub(b, a, &d);
    rot->vy = ratan2(d.vx, d.vz) & 0xFFF;
    y = d.vy;
    d.vy = 0;
    len = vec_length(&d);
    rot->vx = (ratan2(len, y) & 0xFFF) - 1024;
    rot->vz = 0;
    return len;
}

void dog_set_action(dog_work *work, int i, int action)
{
    if (work->sub[i] == 37 || work->state[i] == 12 || work->state[i] == 13) {
        work->ctrl[i].radius = -2;
    } else if (i != 2) {
        if (!work->f1604) {
            work->ctrl[i].radius = 550;
        }
    } else {
        work->ctrl[2].radius = 250;
    }
    switch (action) {
    case 0:
    case 2:
    case 3:
    case 4:
    case 5:
    case 6:
    case 7:
    case 8:
    case 9:
    case 17:
    case 18:
    case 19:
    case 21:
    case 22:
    case 23:
    case 24:
    case 25:
    case 28:
        work->shown[i] = 1;
        break;
    case 1:
    case 10:
    case 11:
    case 12:
    case 13:
    case 14:
    case 15:
    case 16:
    case 20:
    case 26:
    case 27:
        work->shown[i] = 0;
        break;
    }
    if (action == 1 || action == 12) {
        work->f14D4[i]++;
    } else {
        work->f14D4[i] = 0;
    }
}

void dog_look(dog_work *work, int i)
{
    SVECTOR v;
    int h;
    int a;

    work->f17D0[i] = work->rots[i][4].vx;
    work->f17DC[i] = work->rots[i][5].vx;
    a = work->cur_action[i];
    if (a == 11 || a == 20) {
        if (work->player_dist[i] > 4000) {
            work->rots[i][4].vx = 0;
            work->rots[i][5].vx = 0;
        } else {
            v.vx = work->obj[i].head.objs->parts[5].world.t[0];
            v.vy = work->obj[i].head.objs->parts[5].world.t[1];
            v.vz = work->obj[i].head.objs->parts[5].world.t[2];
            dog_face(&v, &gamed_player_pos, &v);
            h = v.vx / 2;
            work->rots[i][4].vx = (h + work->f17D0[i] * 15) / 16;
            work->rots[i][5].vx = (h + work->f17DC[i] * 15) / 16;
        }
    }
}

// The "!" or another mark over a dog's head, 60 frames apart at least; mark 6 with a sound.
void dog_alert_mark(dog_work *work, int i, int kind)
{
    if (work->mark_wait[i] <= 0) {
        work->mark_wait[i] = 60;
        switch (i) {
        case 0:
            mark_show(&work->obj[0].head.objs->parts[5].world, kind);
            if (kind == 6) {
                sound_play_at(&work->ctrl[0].pos, 132);
            }
            break;
        case 1:
            mark_show(&work->obj[1].head.objs->parts[5].world, kind);
            if (kind == 6) {
                sound_play_at(&work->ctrl[1].pos, 187);
            }
            break;
        case 2:
            mark_show_mid(&work->obj[2].head.objs->parts[5].world, kind);
            if (kind == 6) {
                sound_play_at(&work->ctrl[2].pos, 188);
            }
            break;
        }
    }
}

void dog_set_targets(dog_work *work, int i)
{
    SVECTOR size;
    SVECTOR bite;
    target *t;

    if (i == 2) {
        size.vx = 300;
        size.vy = 1000;
        size.vz = 300;
        bite.vx = 40;
        bite.vy = 200;
        bite.vz = 40;
    } else {
        size.vx = 500;
        size.vy = 1000;
        size.vz = 500;
        bite.vx = 500;
        bite.vy = 500;
        bite.vz = 500;
    }
    t = work->body_targets[i];
    target_set(t, 29, 2, &size);
    target_set_weapon(t, 1, -1, work->f14B4, 255, &zero_vector);
    target_set(&work->targets[i], 4, 2, &bite);
    target_set_weapon(&work->targets[i], 0, 2, 0, 0, &zero_vector);
}

// *v moved a part of the way to to: (*v * (n - 1) + to) / n.
void dog_ease(int *v, int to, int n)
{
    *v = (*v * (n - 1) + to) / n;
}

void dog_cone(dog_work *work, int i)
{
    control *ctrl;
    short *r;

    ctrl = &work->ctrl[i];
    r = ctrl->radar;
    r[0] = work->ctrl[i].rot.vy + work->rots[i][5].vy;
    if (i != 2) {
        r[1] = 4000;
        r[2] = 700;
    } else {
        r[1] = 5000;
        r[2] = 400;
    }
    r[3] = 0;
}

void dog_cone_fade(dog_work *work, int i)
{
    control *ctrl;

    ctrl = &work->ctrl[i];
    ctrl->radar[0] = work->ctrl[i].rot.vy + work->rots[i][5].vy;
    if (i != 2) {
        ctrl->radar[1] = work->f1574[i] * 4000 / 255;
    } else {
        ctrl->radar[1] = work->f1574[2] * 5000 / 255;
    }
}

void dog_play(dog_work *work, int action, int sub, int i)
{
    if (work->cur_action[i] != action) {
        dog_set_action(work, i, action);
        work->cur_action[i] = action;
        GM_ConfigObjectAction(&work->obj[i].head, work->actions[action], 0, 4);
    } else if (work->obj[i].head.action_state == 1) {
        if (action != 13) {
            work->f14EC[i] = -1;
        } else {
            work->f14EC[i] = 0;
        }
        work->sub[i] = sub;
    }
}

void dog_play_then(dog_work *work, int action, int next, int sub, int i)
{
    if (work->cur_action[i] != action) {
        work->cur_action[i] = action;
        GM_ConfigObjectAction(&work->obj[i].head, work->actions[action], 0, 4);
    } else if (work->obj[i].head.action_state == 1) {
        if (action != 13) {
            work->f14EC[i] = -1;
        } else {
            work->f14EC[i] = 0;
        }
        work->cur_action[i] = next;
        GM_ConfigObjectAction(&work->obj[i].head, work->actions[next], 0, 4);
        work->sub[i] = sub;
    }
}

void dog_play_rand(dog_work *work, int action, int sub_a, int sub_b, int i, int n)
{
    if (work->cur_action[i] != action) {
        dog_set_action(work, i, action);
        work->cur_action[i] = action;
        GM_ConfigObjectAction(&work->obj[i].head, work->actions[action], 0, 4);
    } else if (work->obj[i].head.action_state == 1) {
        if (action != 13) {
            work->f14EC[i] = -1;
        } else {
            work->f14EC[i] = 0;
        }
        if (rand_below(n)) {
            work->sub[i] = sub_a;
        } else {
            work->sub[i] = sub_b;
        }
    }
}

int dog_sees(dog_work *work, int i)
{
    control *ctrl;
    unsigned short *cone;

    if (!work->f1604 && gamed_player_pos.vx > -3500 && gamed_player_pos.vx < 7000 && gamed_player_pos.vz > 2000 &&
        gamed_player_pos.vz < 7500) {
        return 0;
    }
    ctrl = &work->ctrl[i];
    cone = (unsigned short *)ctrl->radar;
    if (ctrl->map->bits != map_shown) {
        return 0;
    }
    if (gamed_flags & 2) {
        return 0;
    }
    if (i != 2 ? work->player_dist[i] > 1000 : work->player_dist[2] > 1500) {
        if (cone[1] < work->player_dist[i]) {
            return 0;
        }
        if (angle_dist(cone[0], work->dirs[i].vy) > cone[2]) {
            return 0;
        }
    }
    if (line_test(ctrl->map->hzd, &gamed_player_pos, &ctrl->pos, 15, 2)) {
        return 0;
    }
    work->f15FC = 768;
    return 1;
}

void dog_set_all(dog_work *work, int state, int sub)
{
    int i;

    for (i = 0; i < 3; i++) {
        if (work->state[i] != 9) {
            work->state[i] = state;
            work->sub[i] = sub;
        }
    }
}

// Distance from dog i to the last noise, or -1 when it does not hear it; keeps the noise and its zone.
int dog_hears(dog_work *work, int i)
{
    SVECTOR diff;

    if (work->state[i] == 8) {
        return -1;
    }
    if (work->state[i] == 9) {
        return -1;
    }
    if (work->f15F4 & 1) {
        return -1;
    }
    if (!*(unsigned char *)&gamed_noise_level) {
        return -1;
    }
    if (vec_distance(&noise_pos, &work->ctrl[i].pos) > 30000) {
        return -1;
    }
    work->f1688 = zone_locate(work->ctrl[i].map->hzd, &noise_pos, -1);
    work->noise = noise_pos;
    vec_sub(&work->ctrl[i].pos, &noise_pos, &diff);
    return vec_length(&diff);
}

// Dog i's shadow: a quad on the floor along the line from part 16 to part 4.
void dog_shadow(dog_work *work, int i)
{
    SVECTOR out[2];
    SVECTOR a;
    SVECTOR b;
    MATRIX m;                           // set, never read
    control *ctrl;
    SVECTOR *q;
    gm_object_full *obj;

    m = prim_identity;
    obj = &work->obj[i];
    a.vx = obj->head.objs->parts[16].world.t[0];
    a.vy = 0;
    a.vz = obj->head.objs->parts[16].world.t[2];
    b.vx = obj->head.objs->parts[4].world.t[0];
    b.vy = 0;
    b.vz = obj->head.objs->parts[4].world.t[2];
    ctrl = &work->ctrl[i];
    dog_face(&a, &b, &b);
    geom_place(&zero_vector, &b);
    if (i != 2) {
        geom_transform(dog_shadow_corners, out, 2);
    } else {
        geom_transform(dog_shadow_corners_small, out, 2);
    }
    q = work->quads[i];
    q[0].vx = ctrl->pos.vx + out[0].vx;
    q[3].vx = ctrl->pos.vx - out[0].vx;
    q[0].vz = ctrl->pos.vz + out[0].vz;
    q[3].vz = ctrl->pos.vz - out[0].vz;
    q[1].vx = ctrl->pos.vx + out[1].vx;
    q[2].vx = ctrl->pos.vx - out[1].vx;
    q[1].vz = ctrl->pos.vz + out[1].vz;
    q[2].vz = ctrl->pos.vz - out[1].vz;
    q[0].vy = q[1].vy = q[2].vy = q[3].vy = ctrl->pos.vy - ctrl->height;
    ((POLY_FT4 *)work->prims[i]->packs[gv_buffer])->r0 = 70;
    ((POLY_FT4 *)work->prims[i]->packs[gv_buffer])->g0 = 70;
    ((POLY_FT4 *)work->prims[i]->packs[gv_buffer])->b0 = 70;
}

// *rot eased toward *to (each angle taken to 0..4095 first, the shorter way round): y by 1/n, x and z by 1/8.
void dog_turn_toward(SVECTOR *rot, SVECTOR *to, int n)
{
    SVECTOR d;
    int k;

    if (n) {
        rot->vx &= 0xFFF;
        rot->vy &= 0xFFF;
        rot->vz &= 0xFFF;
        to->vx &= 0xFFF;
        to->vy &= 0xFFF;
        to->vz &= 0xFFF;
        d.vx = to->vx - rot->vx;
        d.vy = to->vy - rot->vy;
        d.vz = to->vz - rot->vz;
        if (d.vx >= 2048) {
            rot->vx += 4096;
        }
        if (d.vy >= 2048) {
            rot->vy += 4096;
        }
        if (d.vz >= 2048) {
            rot->vz += 4096;
        }
        if (d.vx <= -2048) {
            to->vx += 4096;
        }
        if (d.vy <= -2048) {
            to->vy += 4096;
        }
        if (d.vz <= -2048) {
            to->vz += 4096;
        }
        k = n - 1;
        rot->vy = (rot->vy * k + to->vy) / n;
        n = 8;
        k = n - 1;
        rot->vx = (rot->vx * k + to->vx) / n;
        rot->vz = (rot->vz * k + to->vz) / n;
    }
}

// Blood from the player's body, with a bite sound (a rarer one 1 time in 16).
void dog_bleed_player(dog_work *work, int i)
{
    MATRIX m;
    SVECTOR rot;

    geom_set_matrix(&player_object->objs->parts[0].world);
    rot.vx = rand_below(2048);
    rot.vy = rand_below(4096);
    rot.vz = 0;
    geom_turn(&rot);
    ReadRotMatrix(&m);
    blood_new(&m, 2);
    if (!rand_below(16)) {
        if (rand_below(2)) {
            sound_play_at(&work->ctrl[i].pos, 179);
        } else {
            sound_play_at(&work->ctrl[i].pos, 180);
        }
    } else {
        if (rand_below(2)) {
            sound_play_at(&work->ctrl[i].pos, 185);
        } else {
            sound_play_at(&work->ctrl[i].pos, 186);
        }
    }
}

// Blood from dog i's part 6, with a yelp.
void dog_bleed(dog_work *work, int i)
{
    MATRIX m;
    SVECTOR rot;

    geom_set_matrix(&work->obj[i].head.objs->parts[6].world);
    rot.vx = rand_below(2048);
    rot.vy = rand_below(4096);
    rot.vz = 0;
    geom_turn(&rot);
    ReadRotMatrix(&m);
    blood_new(&m, 2);
    if (rand_below(2)) {
        sound_play_kind(&work->ctrl[i].pos, 185, 0);
    } else {
        sound_play_kind(&work->ctrl[i].pos, 186, 0);
    }
    work->f1610 = 0;
}

// Dog i walking by set points (sub-steps 0-27): (0, 0, -500), (3500, 0, 0), (9500, 0, 0), (9000, 0, 0); then
// state 6 (f15F8 == 1) or 3.
void dog_walk_route_1(dog_work *work, int i)
{
    SVECTOR rot;
    SVECTOR to;
    gm_object_full *obj;
    control *ctrl;
    int d;
    int r;

    obj = &work->obj[i];
    ctrl = &work->ctrl[i];
    switch (work->sub[i]) {
    case 0:
        work->sub[i] = 1;
        dog_zero_rots(work, 18, i);
    case 1:
        to.vx = 0;
        to.vy = 0;
        to.vz = -500;
        d = dog_face(&ctrl->pos, &to, &rot);
        rot.vx = 0;
        dog_turn_toward(&ctrl->turn, &rot, 2);
        if (d < 1000) {
            work->sub[i] = 5;
            sound_play_kind(&work->ctrl[i].pos, 133, 0);
        } else {
            dog_pant_sound(work, i);
            dog_play(work, 0, 1, i);
        }
        break;
    case 2:
        to.vx = 3500;
        to.vy = 0;
        to.vz = 0;
        d = dog_face(&ctrl->pos, &to, &ctrl->turn);
        ctrl->turn.vx = 0;
        if (d < 500) {
            work->sub[i] = 5;
            sound_play_kind(&work->ctrl[i].pos, 133, 0);
        } else {
            dog_pant_sound(work, i);
            dog_play(work, 0, 1, i);
        }
        break;
    case 5:
        to.vx = 9500;
        to.vy = 0;
        to.vz = 0;
        dog_face(&ctrl->pos, &to, &ctrl->turn);
        dog_play(work, 25, 14, i);
        if (!rand_below(16)) {
            smoke_drift(&obj->head.objs->parts[6].world);
        }
        break;
    case 14:
        to.vx = 9500;
        to.vy = 0;
        to.vz = 0;
        dog_face(&ctrl->pos, &to, &ctrl->turn);
        ctrl->rot = ctrl->turn;
        dog_play(work, 21, 17, i);
        break;
    case 17:
        to.vx = 9000;
        to.vy = 0;
        to.vz = 0;
        d = dog_face(&ctrl->pos, &to, &ctrl->turn);
        ctrl->rot = ctrl->turn;
        if (d < 1000) {
            work->sub[i] = 20;
            break;
        }
        r = work->frames[i] % 16;
        if (r == 0) {
            sound_play_at(&work->ctrl[i].pos, 182);
        } else if (r == 8) {
            if (rand_below(2)) {
                sound_play_at(&work->ctrl[i].pos, 179);
            } else {
                sound_play_at(&work->ctrl[i].pos, 180);
            }
        }
        dog_play(work, 22, 17, i);
        break;
    case 20:
        dog_play(work, 23, 27, i);
        break;
    case 27:
        if (work->f15F8 != 1) {
            work->state[i] = 3;
        } else {
            work->state[i] = 6;
        }
        work->sub[i] = 0;
        work->f1598[i] = 0;
        dog_check_bark(work, i);
        break;
    }
}

// As dog_walk_route_1, by (11000, 0, 0), (8500, 0, 0), (3000, 0, 0).
void dog_walk_route_2(dog_work *work, int i)
{
    SVECTOR rot;
    SVECTOR to;
    gm_object_full *obj;
    control *ctrl;
    int d;
    int r;

    obj = &work->obj[i];
    ctrl = &work->ctrl[i];
    switch (work->sub[i]) {
    case 0:
        work->sub[i] = 1;
        dog_zero_rots(work, 18, i);
    case 1:
        to.vx = 11000;
        to.vy = 0;
        to.vz = 0;
        d = dog_face(&ctrl->pos, &to, &rot);
        rot.vx = 0;
        dog_turn_toward(&ctrl->turn, &rot, 2);
        if (d < 1000) {
            work->sub[i] = 5;
            sound_play_kind(&work->ctrl[i].pos, 133, 0);
        } else {
            dog_pant_sound(work, i);
            dog_play(work, 0, 1, i);
        }
        break;
    case 2:
        to.vx = 8500;
        to.vy = 0;
        to.vz = 0;
        d = dog_face(&ctrl->pos, &to, &ctrl->turn);
        ctrl->turn.vx = 0;
        if (d < 500) {
            work->sub[i] = 5;
            sound_play_kind(&work->ctrl[i].pos, 133, 0);
        } else {
            dog_pant_sound(work, i);
            dog_play(work, 0, 1, i);
        }
        break;
    case 5:
        to.vx = 3000;
        to.vy = 0;
        to.vz = 0;
        dog_face(&ctrl->pos, &to, &ctrl->turn);
        dog_play(work, 25, 14, i);
        if (!rand_below(16)) {
            smoke_drift(&obj->head.objs->parts[6].world);
        }
        break;
    case 14:
        to.vx = 3000;
        to.vy = 0;
        to.vz = 0;
        dog_face(&ctrl->pos, &to, &ctrl->turn);
        ctrl->rot = ctrl->turn;
        dog_play(work, 21, 17, i);
        break;
    case 17:
        to.vx = 3000;
        to.vy = 0;
        to.vz = 0;
        d = dog_face(&ctrl->pos, &to, &ctrl->turn);
        ctrl->rot = ctrl->turn;
        if (d < 1000) {
            work->sub[i] = 20;
            break;
        }
        r = work->frames[i] % 16;
        if (r == 0) {
            sound_play_at(&work->ctrl[i].pos, 182);
        } else if (r == 8) {
            if (rand_below(2)) {
                sound_play_at(&work->ctrl[i].pos, 179);
            } else {
                sound_play_at(&work->ctrl[i].pos, 180);
            }
        }
        dog_play(work, 22, 17, i);
        break;
    case 20:
        dog_play(work, 23, 27, i);
        break;
    case 27:
        if (work->f15F8 != 1) {
            work->state[i] = 3;
        } else {
            work->state[i] = 6;
        }
        work->sub[i] = 0;
        work->f1598[i] = 0;
        dog_check_bark(work, i);
        break;
    }
}

// Dogs 0 and 1 walking by set points (sub-steps 0-37): dog i to (300 i - 10600, 0, -400), then (-7500, 0, 5600);
// then state 6 (f15F8 == 1) or 3.
void dog_walk_pair_1(dog_work *work, int i)
{
    SVECTOR rot;
    SVECTOR to;
    gm_object_full *obj;
    control *ctrl;
    int d;

    obj = &work->obj[i];
    ctrl = &work->ctrl[i];
    switch (work->sub[i]) {
    case 0:
        work->sub[i] = 1;
        dog_zero_rots(work, 18, i);
    case 1:
        to.vx = i * 300 - 10600;
        to.vy = 0;
        to.vz = -400;
        d = dog_face(&ctrl->pos, &to, &rot);
        rot.vx = 0;
        dog_turn_toward(&ctrl->turn, &rot, 2);
        switch (i) {
        case 0:
            if (d < 1000) {
                if (work->pair_dist < 2000) {
                    if (work->frames[i] % 32 == 0) {
                        sound_play_at(&work->ctrl[i].pos, 129);
                    }
                    dog_play(work, 2, 5, i);
                } else {
                    work->sub[i] = 5;
                }
            } else {
                if (work->frames[i] % 8 == 0) {
                    sound_play_kind(&work->ctrl[i].pos, 164, 0);
                }
                dog_play(work, 0, 1, i);
            }
            break;
        case 1:
            if (d < 1000) {
                work->sub[i] = 5;
                sound_play_kind(&work->ctrl[i].pos, 133, 0);
            } else {
                if (work->frames[i] % 8 == 0) {
                    sound_play_kind(&work->ctrl[i].pos, 165, 0);
                }
                dog_play(work, 0, 1, i);
            }
            break;
        }
        break;
    case 5:
        to.vx = -7500;
        to.vy = 0;
        to.vz = 5600;
        dog_face(&ctrl->pos, &to, &ctrl->turn);
        dog_play(work, 25, 14, i);
        if (!rand_below(16)) {
            smoke_drift(&obj->head.objs->parts[6].world);
        }
        break;
    case 14:
        work->sub[i] = 37;
        to.vx = -7500;
        to.vy = 0;
        to.vz = 5600;
        dog_face(&ctrl->pos, &to, &ctrl->turn);
        ctrl->rot = ctrl->turn;
        sound_play_kind(&work->ctrl[i].pos, 183, 0);
    case 37:
        dog_play(work, 5, 17, i);
        break;
    case 17:
        sound_play_kind(&work->ctrl[i].pos, 181, 0);
        if (work->f15F8 != 1) {
            work->state[i] = 3;
        } else {
            work->state[i] = 6;
        }
        work->sub[i] = 0;
        work->f1598[i] = 0;
        dog_check_bark(work, i);
        break;
    }
}

// Dogs 0 and 1 walking by set points (sub-steps 0-37): (-7000, 0, 5500), then dog i to (300 i - 10600, 0, -400);
// then state 6 (f15F8 == 1) or 3.
void dog_walk_pair_2(dog_work *work, int i)
{
    SVECTOR rot;
    SVECTOR to;
    gm_object_full *obj;
    control *ctrl;
    int d;

    obj = &work->obj[i];
    ctrl = &work->ctrl[i];
    switch (work->sub[i]) {
    case 0:
        work->sub[i] = 1;
        dog_zero_rots(work, 18, i);
    case 1:
        to.vx = -7000;
        to.vy = 0;
        to.vz = 5500;
        d = dog_face(&ctrl->pos, &to, &rot);
        rot.vx = 0;
        dog_turn_toward(&ctrl->turn, &rot, 2);
        switch (i) {
        case 0:
            if (d < 1000) {
                if (work->pair_dist < 2000) {
                    if (work->frames[i] % 32 == 0) {
                        sound_play_at(&work->ctrl[i].pos, 129);
                    }
                    dog_play(work, 2, 5, i);
                } else {
                    work->sub[i] = 5;
                }
            } else {
                if (work->frames[i] % 8 == 0) {
                    sound_play_kind(&work->ctrl[i].pos, 164, 0);
                }
                dog_play(work, 0, 1, i);
            }
            break;
        case 1:
            if (d < 1000) {
                work->sub[i] = 5;
                sound_play_kind(&work->ctrl[i].pos, 133, 0);
            } else {
                if (work->frames[i] % 8 == 0) {
                    sound_play_kind(&work->ctrl[i].pos, 165, 0);
                }
                dog_play(work, 0, 1, i);
            }
            break;
        }
        break;
    case 5:
        to.vx = i * 300 - 10600;
        to.vy = 0;
        to.vz = -400;
        dog_face(&ctrl->pos, &to, &ctrl->turn);
        dog_play(work, 25, 14, i);
        if (!rand_below(16)) {
            smoke_drift(&obj->head.objs->parts[6].world);
        }
        break;
    case 14:
        work->sub[i] = 37;
        to.vx = i * 300 - 10600;
        to.vy = 0;
        to.vz = -400;
        dog_face(&ctrl->pos, &to, &ctrl->turn);
        ctrl->rot = ctrl->turn;
        sound_play_kind(&work->ctrl[i].pos, 183, 0);
    case 37:
        dog_play(work, 5, 17, i);
        break;
    case 17:
        sound_play_kind(&work->ctrl[i].pos, 181, 0);
        if (work->f15F8 != 1) {
            work->state[i] = 3;
        } else {
            work->state[i] = 6;
        }
        work->sub[i] = 0;
        work->f1598[i] = 0;
        dog_check_bark(work, i);
        break;
    }
}

// A dog chasing the player through the map's zones (sub-steps 0-32): waits, runs, jumps at a standing player (20),
// bites a low one (27, two dogs taking turns), sniffs (11, 13); near him it holds back while the dogs are apart.
void dog_chase(dog_work *work, int i)
{
    SVECTOR rot;
    SVECTOR to;
    control *ctrl;
    gm_object_full *obj;
    hzd_handler *hzd;
    hzd_zone *z;
    int n;

    ctrl = &work->ctrl[i];
    obj = &work->obj[i];
    hzd = ctrl->map->hzd;
    switch (work->sub[i]) {
    case 0:
        work->sub[i] = 1;
        work->goal[i] = ctrl->pos;
        dog_zero_rots(work, 18, i);
        work->wait[i] = i * 20 + 20;
        ctrl->turn.vy = work->dirs[i].vy;
    case 1:
        if (work->player_dist[i] < 3000) {
            work->wait[i] = i * 20 + 20;
            work->sub[i] = 6;
            work->goal[i] = ctrl->pos;
            ctrl->turn.vy = work->dirs[i].vy;
            break;
        }
        if (work->wait[i]-- > 0) {
            ctrl->pos.vx = work->goal[i].vx;
            ctrl->pos.vz = work->goal[i].vz;
            if (work->frames[i] % 32 == 0) {
                sound_play_at(&work->ctrl[i].pos, 129);
            }
            ctrl->turn.vy = work->dirs[i].vy;
            dog_play(work, 2, 1, i);
        } else {
            work->sub[i] = 2;
            sound_play_kind(&work->ctrl[i].pos, 133, 0);
        }
        break;
    case 2:
        if (work->player_dist[i] < 5000) {
            work->wait[i] = i * 20 + 20;
            work->sub[i] = 6;
            work->goal[i] = ctrl->pos;
            ctrl->turn.vy = work->dirs[i].vy;
            break;
        }
        ctrl->pos.vx = work->goal[i].vx;
        ctrl->pos.vz = work->goal[i].vz;
        dog_play(work, 25, 4, i);
        if (!rand_below(16)) {
            smoke_drift(&obj->head.objs->parts[6].world);
        }
        break;
    case 4:
        ctrl->turn.vy = work->dirs[i].vy;
        work->sub[i] = 5;
        if (!work->f1604 && dog_zone(work, 6, i)) {
            break;
        }
    case 5:
        work->zone[i] = zone_locate(hzd, &ctrl->pos, work->zone[i]);
        work->f1688 = zone_locate(hzd, &gamed_player_pos, -1);
        z = &hzd->hzm->zones[zone_step(hzd, work->zone[i], work->f1688, &ctrl->pos)];
        if (i == 0 && work->pair_dist < 1000) {
            for (n = 0; n < 6; n++) {
                if (z->links[n] == 255) {
                    break;
                }
            }
            work->f1688 = z->links[rand_below(4096) % n];
            work->f1688 = zone_locate(hzd, &ctrl->pos, work->f1688);
            z = &hzd->hzm->zones[zone_step(hzd, work->zone[i], work->f1688, &ctrl->pos)];
        }
        to.vx = z->x;
        to.vy = z->y;
        to.vz = z->z;
        dog_face(&ctrl->pos, &to, &rot);
        rot.vx = 0;
        dog_turn_toward(&ctrl->turn, &rot, 8);
        if (work->player_dist[i] < 400 && dog_near(work, i)) {
            work->goal[i] = ctrl->pos;
            if (player_object->objs->parts[6].world.t[1] - player_object->objs->parts[12].world.t[1] > 700) {
                work->sub[i] = 20;
            } else {
                work->sub[i] = 27;
            }
            ctrl->turn.vy = work->dirs[i].vy;
            break;
        }
        if (work->frames[i] % 128 < 100 && work->player_dist[i] < i * 500 + 2000 &&
            ABS(work->ctrl[0].pos.vx - work->ctrl[1].pos.vx) > 500 &&
            ABS(work->ctrl[0].pos.vz - work->ctrl[1].pos.vz) > 500) {
            work->wait[i] = i * 40 + 40;
            work->sub[i] = 6;
            work->goal[i] = ctrl->pos;
            ctrl->turn.vy = work->dirs[i].vy;
            break;
        }
        dog_pant_sound(work, i);
        dog_play(work, 0, 4, i);
        break;
    case 6:
        if (work->wait[i]-- > 0) {
            ctrl->pos.vx = work->goal[i].vx;
            ctrl->pos.vz = work->goal[i].vz;
            if (work->frames[i] % 32 == 0) {
                sound_play_at(&work->ctrl[i].pos, 129);
            }
            ctrl->turn.vy = work->dirs[i].vy;
            dog_play(work, 2, 6, i);
            break;
        }
        if ((gamed_player_pos.vx > -3500 && gamed_player_pos.vx < 7000 && gamed_player_pos.vz > 2000 &&
             gamed_player_pos.vz < 7500) ||
            (gamed_player_pos.vx > -14000 && gamed_player_pos.vx < -4000 && gamed_player_pos.vz > -2000 &&
             gamed_player_pos.vz < 8000) ||
            (gamed_player_pos.vx > 2000 && gamed_player_pos.vx < 10000 && gamed_player_pos.vz > -2000 &&
             gamed_player_pos.vz < 1500)) {
            sound_play_kind(&work->ctrl[i].pos, 133, 0);
            ctrl->pos.vx = work->goal[i].vx;
            ctrl->pos.vz = work->goal[i].vz;
            ctrl->turn = work->dirs[i];
            ctrl->turn.vx = 0;
            work->sub[i] = 7;
            break;
        }
        work->frames[i] = 0;
        switch (rand_below(2)) {
        case 0:
            work->sub[i] = 11;
            break;
        case 1:
            work->sub[i] = 13;
            break;
        }
        break;
    case 7:
        if (!rand_below(16)) {
            smoke_drift(&obj->head.objs->parts[6].world);
        }
        dog_play(work, 25, 32, i);
        break;
    case 11:
        if (work->frames[i] < 8 && work->frames[i] % 3 == 0) {
            switch (i) {
            case 0:
                sound_play_kind(&work->ctrl[i].pos, 164, 0);
                break;
            case 1:
                sound_play_kind(&work->ctrl[i].pos, 165, 0);
                break;
            }
        } else if (work->frames[i] == 8) {
            sound_play_kind(&work->ctrl[i].pos, 183, 0);
        }
        dog_bite(work, i, 96);
        dog_play(work, 4, 17, i);
        if (work->player_dist[i] < 400 && dog_near(work, i)) {
            work->goal[i] = ctrl->pos;
            if (player_object->objs->parts[6].world.t[1] - player_object->objs->parts[12].world.t[1] > 700) {
                work->sub[i] = 20;
            } else {
                work->sub[i] = 27;
            }
            ctrl->turn.vy = work->dirs[i].vy;
        }
        break;
    case 13:
        dog_bite(work, i, 96);
        dog_play(work, 17, 17, i);
        if (work->player_dist[i] < 400 && dog_near(work, i)) {
            work->goal[i] = ctrl->pos;
            if (player_object->objs->parts[6].world.t[1] - player_object->objs->parts[12].world.t[1] > 700) {
                work->sub[i] = 20;
            } else {
                work->sub[i] = 27;
            }
            ctrl->turn.vy = work->dirs[i].vy;
        }
        break;
    case 17:
        work->zone[i] = zone_locate(hzd, &ctrl->pos, work->zone[i]);
        work->player_pos = gamed_player_pos;
        work->player_zone = zone_locate(hzd, &work->player_pos, -1);
        z = &hzd->hzm->zones[work->player_zone & 0xFF];
        for (n = 0; n < 6; n++) {
            if (z->links[n] == 255) {
                break;
            }
        }
        work->player_zone = z->links[rand_below(4096) % n];
        work->player_zone = zone_locate(hzd, &work->player_pos, work->player_zone);
        z = &hzd->hzm->zones[zone_step(hzd, work->zone[i], work->player_zone, &ctrl->pos)];
        to.vx = z->x;
        to.vy = z->y;
        to.vz = z->z;
        dog_face(&ctrl->pos, &to, &rot);
        rot.vx = 0;
        dog_turn_toward(&ctrl->turn, &rot, 8);
        dog_pant_sound(work, i);
        dog_play(work, 0, 4, i);
        break;
    case 20:
        ctrl->pos.vx = work->goal[i].vx;
        ctrl->pos.vz = work->goal[i].vz;
        ctrl->turn = work->dirs[i];
        ctrl->turn.vx = 0;
        dog_play(work, 19, 20, i);
        if (work->f1600 >= 2 || work->player_dist[i] > 200) {
            work->sub[i] = 4;
        }
        if (work->frames[i] % 16 == 0) {
            dog_bleed_player(work, i);
        }
        if (player_object->objs->parts[6].world.t[1] - player_object->objs->parts[12].world.t[1] < 900) {
            work->sub[i] = 4;
        }
        dog_bite_player(work, i, 16);
        break;
    case 27:
        if ((gv_frame_count % 32 < 16 && i == 0 && work->state[1] == 6 && work->sub[1] == 27) ||
            (gv_frame_count % 32 >= 16 && i == 1 && work->state[0] == 6 && work->sub[0] == 27)) {
            work->sub[i] = 4;
            break;
        }
        ctrl->pos.vx = work->goal[i].vx;
        ctrl->pos.vz = work->goal[i].vz;
        ctrl->turn = work->dirs[i];
        ctrl->turn.vx = 0;
        dog_play(work, 6, 27, i);
        if (work->f1600 >= 2 || work->player_dist[i] > 500) {
            work->sub[i] = 4;
        }
        if (work->frames[i] % 16 == 0) {
            dog_bleed_player(work, i);
        }
        if (player_object->objs->parts[6].world.t[1] - player_object->objs->parts[12].world.t[1] > 900) {
            work->sub[i] = 4;
        }
        dog_bite_player(work, i, 16);
        break;
    case 32:
        if (rand_below(2) && !(gamed_flags & 2)) {
            work->frames[i] = 0;
            work->sub[i] = 11;
            break;
        }
        work->zone[i] = zone_locate(hzd, &ctrl->pos, work->zone[i]);
        z = &hzd->hzm->zones[zone_step(hzd, work->zone[i], work->zone[i], &ctrl->pos)];
        to.vx = z->x;
        to.vy = z->y;
        to.vz = z->z;
        dog_face(&ctrl->pos, &to, &rot);
        rot.vx = 0;
        dog_turn_toward(&ctrl->turn, &rot, 8);
        dog_pant_sound(work, i);
        dog_play(work, 0, 0, i);
        break;
    }
}

// Dog i (0 or 1) patrolling its list of points (sub-steps 0-35), sniffing and resting on the way.
void dog_patrol(dog_work *work, int i)
{
    SVECTOR rot;
    control *ctrl;
    short *point;
    SVECTOR *route;
    int d;
    int sub;                            // set, never read

    ctrl = &work->ctrl[i];
    point = &work->point[i];
    route = work->route[i];
    sub = work->sub[i];
    d = dog_face(&ctrl->pos, &route[*point], &rot);
    rot.vx = work->pitch[i];
    if (work->sub[i] != 17) {
        dog_turn_toward(&ctrl->turn, &rot, 32);
    }
    if (d < 500) {
        work->prev_point[i] = *point;
        if (++*point >= work->n_points[i]) {
            *point = 0;
        }
        d = dog_face(&route[work->prev_point[i]], &route[*point], &rot);
        work->pitch[i] = rot.vx;
    }
    switch (work->sub[i]) {
    case 0:
        work->sub[i] = 1;
    case 1:
        work->rots[i][5].vy = rsin(work->f1544[i]) / 8;
        work->f1544[i] = work->f1544[i] + 16 + i * 2;
        dog_play_rand(work, 1, 1, 5, i, 16);
        work->goal[i] = ctrl->pos;
        break;
    case 5:
        if (d > 3000) {
            work->f1544[i] = 0;
            work->wait[i] = 0;
            work->sub[i] = 20;
            break;
        }
        work->f1544[i] = 0;
        work->wait[i] = 8;
    case 14:
        work->sub[i] = 17;
        work->wait[i]--;
    case 17:
        ctrl->pos.vx = work->goal[i].vx;
        ctrl->pos.vz = work->goal[i].vz;
        work->rots[i][5].vy = work->rots[i][5].vy * 7 / 8;
        work->f1544[i] = 0;
        dog_ease(&work->f1574[i], 128, 16);
        if (work->wait[i] > 0) {
            dog_play(work, 9, 14, i);
        } else if (rand_below(64)) {
            dog_play_rand(work, 9, 1, 5, i, 4);
        } else {
            dog_play_rand(work, 9, 1, 27, i, 2);
        }
        break;
    case 20:
        work->rots[i][5].vy = work->rots[i][5].vy * 7 / 8;
        work->f1544[i] = 0;
        dog_play(work, 8, 1, i);
        break;
    case 27:
        work->f1544[i] = 0;
        work->wait[i] = 60;
        dog_play_then(work, 14, 13, 32, i);
        break;
    case 32:
        sound_play_kind(&work->ctrl[i].pos, 184, 0);
    case 33:
        work->sub[i] = 34;
        work->wait[i]--;
        sound_play_kind(&work->ctrl[i].pos, 184, 0);
    case 34:
        if (work->wait[i] > 0 || work->player_dist[i] > 1000) {
            dog_play(work, 13, 33, i);
        } else {
            dog_play(work, 15, 35, i);
        }
        break;
    case 35:
        dog_play(work, 16, 1, i);
        break;
    }
}

// Dog i standing at its place for 32 to 47 frames, then back to state 0.
void dog_stand(dog_work *work, int i)
{
    SVECTOR rot;                        // set, never read
    control *ctrl;
    int x;                              // set, never read

    rot.vx = work->pitch[i];
    ctrl = &work->ctrl[i];
    x = work->rots[i][5].vy;
    switch (work->sub[i]) {
    case 0:
        work->sub[i] = 1;
        work->f1544[i] = 0;
        work->wait[i] = rand_below(16) + 32;
        work->goal[i].vx = ctrl->pos.vx;
        work->goal[i].vz = ctrl->pos.vz;
    case 1:
        work->sub[i] = 5;
        work->wait[i]--;
    case 5:
        ctrl->pos.vx = work->goal[i].vx;
        ctrl->pos.vz = work->goal[i].vz;
        if (work->wait[i] > 0) {
            dog_ease(&work->f1574[i], 16, 16);
            dog_play(work, 9, 1, i);
        } else {
            work->state[i] = 0;
            work->sub[i] = 0;
        }
        break;
    }
}

// An alerted dog (sub-steps 0-36): the "!" mark, a run through the zones at the player (while f1608 is 1, at
// dog_point and (8500, 0, -9500)), then growls; item 22 runs kerchief_proc once. Dog 2 tilts its head.
// Not built: kept as assembly until it matches (open-items.md).
void dog_alert_chase(dog_work *work, int i)
{
    SVECTOR rot;
    SVECTOR pt;
    SVECTOR to;
    control *ctrl;
    hzd_handler *hzd;
    hzd_zone *z;
    int n;
    int d;
    int sub;                            // set, never read

    d = -1;
    ctrl = &work->ctrl[i];
    sub = work->sub[i];
    hzd = ctrl->map->hzd;
    if (work->f1608 == 1) {
        work->noise = dog_point;
        to.vx = 8500;
        to.vy = 0;
        to.vz = -9500;
        work->player_dist[i] = dog_face(&ctrl->pos, &work->noise, &work->dirs[i]);
        d = dog_face(&ctrl->pos, &to, &rot);
    } else {
        work->noise = gamed_player_pos;
        to = work->noise;
    }
    if (work->f15B0[i] > 0) {
        work->f15B0[i]--;
    }
    switch (work->sub[i]) {
    case 0:
        work->sub[i] = 1;
        work->f1544[i] = rand_below(16) + 10;
        work->f15B0[i] = 60;
        dog_alert_mark(work, i, 6);
    case 1:
        if (!work->f1604 && i != 2 && work->player_dist[i] > 1500 && work->f1608 != 1 && dog_zone(work, 5, i)) {
            break;
        }
        work->zone[i] = zone_locate(hzd, &ctrl->pos, work->zone[i]);
        work->f1688 = zone_locate(hzd, &to, -1);
        z = &hzd->hzm->zones[zone_step(hzd, work->zone[i], work->f1688, &ctrl->pos)];
        if (i == 0 && work->pair_dist < 1000) {
            if (work->ctrl[i].touch) {
                work->sub[i] = 5;
                break;
            }
            for (n = 0; n < 6; n++) {
                if (z->links[n] == 255) {
                    break;
                }
            }
            work->f1688 = z->links[rand_below(4096) % n];
            work->f1688 = zone_locate(hzd, &ctrl->pos, work->f1688);
            z = &hzd->hzm->zones[zone_step(hzd, work->zone[i], work->f1688, &ctrl->pos)];
        }
        pt.vx = z->x;
        pt.vy = z->y;
        pt.vz = z->z;
        dog_face(&ctrl->pos, &pt, &rot);
        rot.vx = 0;
        dog_turn_toward(&ctrl->turn, &rot, 8);
        work->f1544[i]--;
        if (!work->f1608 && work->f1544[i] < 0 && work->player_dist[i] < i * 500 + 1500) {
            work->sub[i] = 5;
            work->f15B0[i] = 60;
            dog_alert_mark(work, i, 6);
            break;
        }
        if (work->f1608 == 1 && (work->player_dist[i] < i * 200 + 1500 || d < 4000)) {
            work->sub[i] = 5;
            work->f15B0[i] = 60;
            dog_alert_mark(work, i, 6);
            break;
        }
        dog_play(work, 12, 1, i);
        if (i != 2 && work->player_dist[i] < 5000 && work->f14D4[i] > 90) {
            work->sub[i] = 5;
        }
        break;
    case 5:
        ctrl->turn = work->dirs[i];
        ctrl->turn.vx = 0;
        dog_play(work, 10, 14, i);
        break;
    case 14:
        work->sub[i] = 15;
        if (work->frames[i] % 128 < 20) {
            work->f15B0[i] = 60;
            dog_alert_mark(work, i, 6);
        }
        work->f1610 = 0;
        if (D_800B7534.item == 22 && work->f1608 != 1 && work->kerchief_proc != -1) {
            GCL_ExecProc(work->kerchief_proc, 0);
            work->kerchief_proc = -1;
        }
    case 15:
        ctrl->turn = work->dirs[i];
        ctrl->turn.vx = 0;
        if (gv_frame_count % 16 == 0 && rand_below(2)) {
            switch (rand_below(4096) % 3) {
            case 0:
                sound_play_kind(&work->ctrl[i].pos, 176, 0);
                break;
            case 1:
                sound_play_kind(&work->ctrl[i].pos, 177, 0);
                break;
            case 2:
                sound_play_kind(&work->ctrl[i].pos, 178, 0);
                break;
            }
        }
        dog_play_rand(work, 11, 14, 17, i, 4);
        if (work->f1608 != 1 && --work->wait[i] < 0 && work->player_dist[i] > i * 500 + 5000) {
            work->sub[i] = 1;
            work->wait[i] = rand_below(128) + 30;
        }
        if (work->player_dist[i] < 1000 && work->f1778 != gamed_player_pos.vy) {
            work->sub[i] = 0;
        }
        break;
    case 17:
        ctrl->turn = work->dirs[i];
        ctrl->turn.vx = 0;
        if (i == 2 && work->frames[i] % 64 == 0 && !rand_below(4)) {
            work->sub[i] = 0;
        }
        if (work->frames[i] % 512 == 0 && !rand_below(8)) {
            work->sub[i] = 27;
        }
        dog_play_rand(work, 20, 14, 17, i, 4);
        if (work->f1608 != 1 && --work->wait[i] < 0 && work->player_dist[i] > i * 500 + 5000) {
            work->sub[i] = 1;
            work->wait[i] = rand_below(128) + 30;
        }
        if (work->player_dist[i] < 1000 && work->f1778 != gamed_player_pos.vy) {
            work->sub[i] = 0;
        }
        break;
    case 27:
        dog_play_then(work, 14, 13, 34, i);
        break;
    case 34:
        dog_ease(&work->f1574[i], 0, 32);
        if (work->player_dist[i] < i * 500 + 4000 && work->player_dist[i] > 1000) {
            if (!rand_below(16)) {
                dog_play_then(work, 13, 29, 35, i);
            } else {
                dog_play_then(work, 13, 13, 34, i);
            }
        } else {
            dog_play_then(work, 15, 16, 36, i);
        }
        break;
    case 35:
        dog_play_then(work, 29, 13, 34, i);
        break;
    case 36:
        dog_play(work, 16, 0, i);
        break;
    }
    if (i == 2 && (work->sub[i] == 15 || work->sub[i] == 17)) {
        work->f1798--;
        if (work->f1798 >= 40 && work->f1798 < 60) {
            work->rots[i][4].vz += 8;
            work->rots[i][5].vz += 8;
        }
        if (work->f1798 < 10) {
            work->rots[i][4].vz -= 16;
            work->rots[i][5].vz -= 16;
        }
        if (work->f1798 < 0) {
            work->f1798 = rand_below(512) + 256;
            dog_zero_rots(work, 18, i);
        }
    }
}

// Runs box_proc (if set) with boxes as its one argument.
void dog_run_box_proc(dog_work *work)
{
    script_args args;
    int argv[1];

    argv[0] = work->boxes;
    args.argc = 1;
    args.argv = argv;
    if (work->box_proc != -1) {
        GCL_ForceExecProc(work->box_proc, &args);
    }
}

// Dogs 0 and 1 hold their place; dog 2 (sub-steps 0-14) comes to a player in a cardboard box (items 2-4),
// pees on it (7, 9), marks that box in boxes, runs box_proc and puts all three dogs in state 5.
void dog_box_pee(dog_work *work, int i)
{
    SVECTOR rot;
    SVECTOR to;
    control *ctrl;
    hzd_handler *hzd;
    hzd_zone *z;
    int sub;                            // set, never read
    int turn;                           // set, never read

    ctrl = &work->ctrl[i];
    turn = work->rots[i][5].vy;
    sub = work->sub[i];
    hzd = ctrl->map->hzd;
    if (i != 2) {
        switch (work->sub[i]) {
        case 0:
            work->sub[i] = 1;
            work->goal[i] = ctrl->pos;
            dog_zero_rots(work, 18, i);
            ctrl->turn.vy = work->dirs[i].vy;
        case 1:
            ctrl->pos.vx = work->goal[i].vx;
            ctrl->pos.vz = work->goal[i].vz;
            if (work->frames[i] % 32 == 0) {
                sound_play_at(&ctrl->pos, 129);
            }
            dog_play(work, 2, 1, i);
            break;
        }
    } else {
        switch (work->sub[i]) {
        case 0:
            work->sub[i] = 1;
            GM_GameStatus |= 0x4A0000;
            work->goal[i] = ctrl->pos;
            dog_zero_rots(work, 18, i);
            ctrl->turn.vy = work->dirs[i].vy;
            work->wait[i] = 30;
            work->f1618 = -1;
        case 1:
            work->wait[i]--;
            if (D_800B7534.item == 2 || D_800B7534.item == 3 || D_800B7534.item == 4) {
                to = gamed_player_pos;
                to.vx = to.vx < 10000 ? to.vx + 800 : to.vx - 800;
                if (work->player_dist[i] > 900 && work->player_dist[i] < 1100) {
                    work->goal[i] = ctrl->pos;
                    if (work->wait[i] < 0) {
                        work->f179C = 0;
                        if (rand_below(2)) {
                            work->sub[i] = 7;
                        } else {
                            work->sub[i] = 9;
                        }
                    }
                    break;
                }
            } else {
                if (work->f1618 != -1) {
                    work->f1618--;
                    ctrl->pos = work->goal[i];
                    dog_play(work, 9, 1, i);
                    if (work->f1618 <= 0 && work->wait[i] < 0) {
                        work->sub[i] = 6;
                        ctrl->turn.vy = work->dirs[i].vy;
                        dog_bleed(work, i);
                        dog_bite_player(work, i, 16);
                        dog_flags &= ~1;
                    }
                    break;
                }
                if (work->player_dist[i] < 300) {
                    work->f1618 = 30;
                    work->goal[i] = ctrl->pos;
                    break;
                }
                if (work->player_dist[i] < 3000) {
                    ctrl->turn.vy = work->dirs[i].vy;
                    if (gv_frame_count % 8 == 0 && !rand_below(2)) {
                        sound_play_with(0, 63, 189);
                    }
                    dog_play(work, 12, 1, i);
                    break;
                }
                work->zone[i] = zone_locate(hzd, &ctrl->pos, work->zone[i]);
                work->f1688 = zone_locate(hzd, &gamed_player_pos, -1);
                z = &hzd->hzm->zones[zone_step(hzd, work->zone[i], work->f1688, &ctrl->pos)];
                to.vx = z->x;
                to.vy = z->y;
                to.vz = z->z;
            }
            dog_face(&ctrl->pos, &to, &rot);
            rot.vx = 0;
            dog_turn_toward(&ctrl->turn, &rot, 8);
            dog_play(work, 12, 1, i);
            if (gv_frame_count % 8 == 0 && !rand_below(4)) {
                sound_play_with(0, 63, 189);
            }
            break;
        case 6:
            ctrl->pos.vx = work->goal[i].vx;
            ctrl->pos.vz = work->goal[i].vz;
            ctrl->turn = work->dirs[i];
            ctrl->turn.vx = 0;
            dog_play(work, 6, 14, i);
            break;
        case 7: {
            MATRIX m;

            if (++work->f179C >= 39) {
                if (work->f179C == 39) {
                    sound_play_with(0, 127, 198);
                }
                m.t[0] = (gamed_player_pos.vx + ctrl->pos.vx) / 2;
                m.t[1] = (gamed_player_pos.vy + ctrl->pos.vy) / 2;
                m.t[2] = (gamed_player_pos.vz + ctrl->pos.vz) / 2;
                smoke_rise(&m);
            }
            work->cam_eye = ctrl->pos;
            work->cam_at = ctrl->pos;
            if (gamed_player_pos.vz < -8000) {
                work->cam_eye.vz += 2000;
            } else {
                work->cam_eye.vz -= 2000;
            }
            if (gamed_player_pos.vx < 10000) {
                work->cam_at.vx -= 1000;
            } else {
                work->cam_at.vx += 1000;
            }
            work->cam_eye.vy += 2500;
            work->f174C = work->cam_eye;
            work->f1754 = work->cam_at;
            ctrl->pos.vx = work->goal[i].vx;
            ctrl->pos.vz = work->goal[i].vz;
            ctrl->turn = work->dirs[i];
            ctrl->turn.vx = 0;
            ctrl->turn.vy -= 1024;
            dog_play(work, 26, 14, i);
            break;
        }
        case 9: {
            MATRIX m;

            if (++work->f179C >= 39) {
                if (work->f179C == 39) {
                    sound_play_with(0, 127, 198);
                }
                m.t[0] = (gamed_player_pos.vx + ctrl->pos.vx) / 2;
                m.t[1] = (gamed_player_pos.vy + ctrl->pos.vy) / 2;
                m.t[2] = (gamed_player_pos.vz + ctrl->pos.vz) / 2;
                smoke_rise(&m);
            }
            work->cam_eye = ctrl->pos;
            work->cam_at = ctrl->pos;
            if (gamed_player_pos.vz < -8000) {
                work->cam_eye.vz += 2000;
            } else {
                work->cam_eye.vz -= 2000;
            }
            if (gamed_player_pos.vx < 10000) {
                work->cam_at.vx -= 1000;
            } else {
                work->cam_at.vx += 1000;
            }
            work->cam_eye.vy += 2500;
            work->f174C = work->cam_eye;
            work->f1754 = work->cam_at;
            ctrl->pos.vx = work->goal[i].vx;
            ctrl->pos.vz = work->goal[i].vz;
            ctrl->turn = work->dirs[i];
            ctrl->turn.vx = 0;
            ctrl->turn.vy += 1024;
            dog_play(work, 27, 14, i);
            break;
        }
        case 14:
            if (D_800B7534.item == 2) {
                work->boxes |= 1;
            }
            if (D_800B7534.item == 3) {
                work->boxes |= 2;
            }
            if (D_800B7534.item == 4) {
                work->boxes |= 4;
            }
            dog_run_box_proc(work);
            work->state[i] = 5;
            work->sub[i] = 0;
            if (work->state[0] != 5) {
                work->state[0] = 5;
                work->sub[0] = 0;
            }
            if (work->state[1] != 5) {
                work->state[1] = 5;
                work->sub[1] = 0;
            }
            break;
        }
    }
}

// Dog i hit (sub-steps 0-14): a yelp and the hurt action, turning to the player when far; then state 6.
void dog_hurt(dog_work *work, int i)
{
    SVECTOR rot;
    control *ctrl;

    ctrl = &work->ctrl[i];
    switch (work->sub[i]) {
    case 0:
        work->sub[i] = 1;
        sound_play_kind(&ctrl->pos, 141, 0);
        work->homings[i]->flag = 0;
    case 1:
        work->f1574[i] = 0;
        dog_play(work, 24, 5, i);
        break;
    case 5:
        if (work->player_dist[i] > 3000) {
            dog_face(&ctrl->pos, &gamed_player_pos, &rot);
            rot.vx = 0;
            dog_turn_toward(&ctrl->turn, &rot, 8);
        }
        dog_play(work, 28, 14, i);
        break;
    case 14:
        work->state[i] = 6;
        work->sub[i] = 0;
        dog_check_bark(work, i);
        work->homings[i]->flag = 1;
        break;
    }
}

// Dog i knocked down (sub-steps 0-17): it blinks, then comes back at one of two places (by the player's x) up to
// max_downs times while f1608 is not 1; else it stays down (state 15).
void dog_down(dog_work *work, int i)
{
    control *ctrl;
    target *t;

    ctrl = &work->ctrl[i];
    t = work->body_targets[i];
    work->f1574[i] = 0;
    GM_ConfigControlAttribute(ctrl, 1);
    switch (work->sub[i]) {
    case 0:
        work->sub[i] = 1;
        t->size = zero_vector;
        sound_play_kind(&work->ctrl[i].pos, 145, 0);
        work->homings[i]->flag = 0;
    case 1:
        dog_play(work, 24, 5, i);
        break;
    case 5:
        work->sub[i] = 6;
        work->frames[i] = 0;
        var_link[83]++;
    case 6:
        work->obj[i].head.m_ctrl = 0;
        if (work->frames[i] % 4 < 2) {
            dog_hide(work, i);
        } else {
            dog_show(work, i);
        }
        if (work->frames[i] > 60) {
            if (work->downs >= work->max_downs || work->f1608 == 1) {
                dog_hide(work, i);
                work->body_targets[i]->class = (work->body_targets[i]->class & ~0x1D) | 1;
                work->state[i] = 15;
                work->sub[i] = 0;
                work->gone[i] = 1;
            } else {
                work->downs++;
                work->sub[i] = 14;
            }
        }
        break;
    case 14:
        if (gamed_player_pos.vx < -2800) {
            ctrl->pos.vx = 500;
            ctrl->pos.vy = 1200;
            ctrl->pos.vz = -1000;
        } else {
            ctrl->pos.vx = -5300;
            ctrl->pos.vy = 1200;
            ctrl->pos.vz = 1000;
        }
        work->sub[i] = 17;
        work->obj[i].head.m_ctrl = &work->motions[i];
        dog_show(work, i);
        work->body_targets[i]->class |= 0x1D;
        break;
    case 17:
        GM_ConfigControlAttribute(ctrl, 5);
        dog_show(work, i);
        dog_set_targets(work, i);
        if (work->f15F8 != 1) {
            work->state[i] = 3;
        } else {
            work->state[i] = 6;
        }
        work->sub[i] = 0;
        dog_check_bark(work, i);
        work->homings[i]->flag = 1;
        break;
    }
}

// Dogs roaming through the zones (sub-steps 0-43) toward the player's area or each other (dog f15DC), sniffing;
// a player in the yard (as dog_sees') starts a run at him (38-40) and growling (41-43). Dog 2 tilts its head.
void dog_roam(dog_work *work, int i)
{
    SVECTOR rot;
    SVECTOR to;
    control *ctrl;
    hzd_handler *hzd;
    hzd_zone *z;
    int n;

    ctrl = &work->ctrl[i];
    hzd = ctrl->map->hzd;
    switch (work->sub[i]) {
    case 0:
        work->sub[i] = 1;
    case 1:
        if (work->frames[i] % 64 == 0 && !rand_below(16)) {
            work->state[i] = 1;
            work->sub[i] = 0;
            break;
        }
        work->zone[i] = zone_locate(hzd, &ctrl->pos, work->zone[i]);
        if (!work->f1604 && gamed_player_pos.vx > -3500 && gamed_player_pos.vx < 7000 && gamed_player_pos.vz > 2000 &&
            gamed_player_pos.vz < 7500) {
            work->player_pos = gamed_player_pos;
        } else {
            work->player_zone = zone_locate(hzd, &work->player_pos, work->player_zone);
            if (work->f17A4 < 0) {
                if (work->f17A0 == 3 && !work->f1604) {
                    work->f17A4 = 300;
                }
                if (gv_frame_count % 128 == 0 && !rand_below(32)) {
                    work->f15DC = 1 - work->f15DC;
                    work->player_pos = work->ctrl[work->f15DC].pos;
                }
                if (!rand_below(2)) {
                    work->player_pos = work->ctrl[work->f15DC].pos;
                    z = &hzd->hzm->zones[work->player_zone & 0xFF];
                    for (n = 0; n < 6; n++) {
                        if (z->links[n] == 255) {
                            break;
                        }
                    }
                    work->player_zone = z->links[rand_below(4096) % n];
                }
            } else {
                work->f17A4--;
                work->player_pos.vx = 10555;
                work->player_pos.vy = 0;
                work->player_pos.vz = -7000;
            }
        }
        work->player_zone = zone_locate(hzd, &work->player_pos, work->player_zone);
        z = &hzd->hzm->zones[zone_step(hzd, work->zone[i], work->player_zone, &ctrl->pos)];
        to.vx = z->x;
        to.vy = z->y;
        to.vz = z->z;
        dog_face(&ctrl->pos, &to, &rot);
        rot.vx = 0;
        dog_turn_toward(&ctrl->turn, &rot, 8);
        if (work->f1604) {
            if (work->frames[i] % 16 == 0) {
                sound_play_kind(&work->ctrl[i].pos, 166, 0);
            } else if (work->frames[i] % 16 == 8) {
                sound_play_kind(&work->ctrl[i].pos, 167, 0);
            }
            if (gv_frame_count % 4 == 0 && !rand_below(8)) {
                sound_play_kind(&work->ctrl[i].pos, 189, 0);
            }
            dog_play(work, 0, 1, i);
            break;
        }
        if (gamed_player_pos.vx > -3500 && gamed_player_pos.vx < 7000 && gamed_player_pos.vz > 2000 &&
            gamed_player_pos.vz < 7500) {
            work->sub[i] = 38;
            break;
        }
        if (gv_frame_count % 4 == 0 && !rand_below(8)) {
            sound_play_kind(&work->ctrl[i].pos, 189, 0);
        }
        if (work->frames[i] % 8 == 0) {
            sound_play_kind(&work->ctrl[i].pos, 190, 0);
        }
        dog_play(work, 0, 1, i);
        break;
    case 5:
        work->sub[i] = 6;
        sound_play_kind(&work->ctrl[i].pos, 183, 0);
    case 6:
        dog_play(work, 5, 7, i);
        break;
    case 7:
        work->sub[i] = 1;
        sound_play_kind(&work->ctrl[i].pos, 181, 0);
        break;
    case 38:
        work->sub[i] = 39;
        work->noise = gamed_player_pos;
    case 39:
        work->zone[i] = zone_locate(hzd, &ctrl->pos, work->zone[i]);
        work->f1688 = zone_locate(hzd, &gamed_player_pos, -1);
        z = &hzd->hzm->zones[zone_step(hzd, work->zone[i], work->f1688, &ctrl->pos)];
        to.vx = z->x;
        to.vy = z->y;
        to.vz = z->z;
        dog_face(&ctrl->pos, &to, &rot);
        rot.vx = 0;
        dog_turn_toward(&ctrl->turn, &rot, 8);
        if (work->player_dist[i] < 2000) {
            work->sub[i] = 40;
            break;
        }
        dog_play(work, 12, 1, i);
        break;
    case 40:
        ctrl->turn = work->dirs[i];
        ctrl->turn.vx = 0;
        dog_play(work, 10, 41, i);
        work->f1798 = rand_below(128) + 60;
        break;
    case 41:
        work->sub[i] = 42;
    case 42:
        ctrl->turn = work->dirs[i];
        ctrl->turn.vx = 0;
        if (work->player_dist[i] > 4000 || (work->player_dist[i] < 1000 && work->f1778 != gamed_player_pos.vy)) {
            work->sub[i] = 1;
        }
        dog_play_rand(work, 11, 41, 43, i, 4);
        if (work->frames[i] % 32 == 0 && !rand_below(4)) {
            sound_play_kind(&work->ctrl[i].pos, 188, 0);
        }
        break;
    case 43:
        ctrl->turn = work->dirs[i];
        ctrl->turn.vx = 0;
        if (work->player_dist[i] > 4000 || (work->player_dist[i] < 1000 && work->f1778 != gamed_player_pos.vy)) {
            work->sub[i] = 1;
        }
        dog_play_rand(work, 20, 41, 43, i, 4);
        break;
    }
    if (i == 2 && (work->sub[2] == 41 || work->sub[2] == 42 || work->sub[2] == 43)) {
        work->f1798--;
        if (work->f1798 >= 40 && work->f1798 < 60) {
            work->rots[2][4].vz += 8;
            work->rots[2][5].vz += 8;
        }
        if (work->f1798 < 10) {
            work->rots[2][4].vz -= 16;
            work->rots[2][5].vz -= 16;
        }
        if (work->f1798 < 0) {
            work->f1798 = rand_below(512) + 256;
            dog_zero_rots(work, 18, 2);
        }
    }
}

// Dog i heard something: mark 5 over it, its zone found again, and state 2.
void dog_heard(dog_work *work, int i)
{
    dog_alert_mark(work, i, 5);
    work->f17AC = 150;
    work->zone[i] = zone_locate(work->ctrl[i].map->hzd, &work->ctrl[i].pos, -1);
    work->state[i] = 2;
    work->sub[i] = 0;
}

// State 2 (sub-steps 0-14): dog i goes through the zones to the noise's zone (f1688), sniffs there up to 150
// frames, then back to state 6 (f15F8 == 1) or 3.
void dog_seek_noise(dog_work *work, int i)
{
    SVECTOR rot;
    SVECTOR to;
    control *ctrl;
    hzd_handler *hzd;
    hzd_zone *z;

    ctrl = &work->ctrl[i];
    hzd = ctrl->map->hzd;
    work->zone[i] = zone_locate(hzd, &ctrl->pos, work->zone[i]);
    z = &hzd->hzm->zones[zone_step(hzd, work->zone[i], work->f1688, &ctrl->pos)];
    to.vx = z->x;
    to.vy = z->y;
    to.vz = z->z;
    work->rots[i][5].vy = work->rots[i][5].vy * 7 / 8;
    work->f1544[i] = 0;
    switch (work->sub[i]) {
    case 0:
        work->sub[i] = 1;
    case 1:
        dog_face(&ctrl->pos, &to, &rot);
        rot.vx = 0;
        dog_turn_toward(&ctrl->turn, &rot, 8);
        if (!work->f1604) {
            if (work->frames[i] % 32 == 0) {
                sound_play_kind(&work->ctrl[i].pos, 190, 0);
            }
        } else {
            if (work->frames[i] % 32 == 0) {
                sound_play_kind(&work->ctrl[i].pos, 188, 0);
            }
        }
        dog_play(work, 0, 1, i);
        if (zone_relation(hzd, work->zone[i], work->f1688) <= 0) {
            work->sub[i] = 5;
            work->wait[i] = 150;
        }
        break;
    case 5:
        dog_play(work, 0, 1, i);
        if (dog_face(&ctrl->pos, &noise_pos, &ctrl->turn) < 500 || work->wait[i] < 0) {
            work->sub[i] = 14;
        } else {
            work->wait[i]--;
        }
        break;
    case 14:
        if (work->wait[i] > 0) {
            work->wait[i]--;
            dog_face(&ctrl->pos, &work->noise, &ctrl->turn);
            ctrl->turn.vx = 0;
            dog_ease(&work->f1574[i], 128, 16);
            dog_play(work, 9, 5, i);
        } else {
            work->f15F4 = 0;
            if (work->f15F8 != 1) {
                work->state[i] = 3;
            } else {
                work->state[i] = 6;
            }
            work->sub[i] = 0;
        }
        break;
    }
}

// Dog i (0 or 1) going to a random point of its route through the zones (sub-steps 0-6), resting there; from two
// areas it takes states 10-13 instead. Dog 2 goes back to state 0.
void dog_wander(dog_work *work, int i)
{
    SVECTOR rot;
    SVECTOR to;
    control *ctrl;
    hzd_handler *hzd;
    hzd_zone *z;
    int n;

    ctrl = &work->ctrl[i];
    hzd = ctrl->map->hzd;
    work->rots[i][5].vy = work->rots[i][5].vy * 7 / 8;
    work->f1544[i] = 0;
    switch (work->sub[i]) {
    case 0:
        if (i != 2) {
            n = rand_below(4096) % work->n_points[i];
            work->prev_point[i] = n;
            work->point[i] = n + 1;
            if (work->point[i] >= work->n_points[i]) {
                work->point[i] = 0;
            }
            work->noise = work->route[i][work->point[i]];
            work->f15A4[i] = zone_locate(ctrl->map->hzd, &work->noise, -1);
            work->sub[i] = 1;
        } else {
            work->state[i] = 0;
            work->sub[i] = 0;
            break;
        }
    case 1:
        if (gv_frame_count % 16 == 0 && !work->f1604 && i != 2) {
            if (dog_zone(work, 5, i) == 1) {
                break;
            }
            work->sub[i] = 1;
        }
        work->zone[i] = zone_locate(ctrl->map->hzd, &ctrl->pos, work->zone[i]);
        z = &hzd->hzm->zones[zone_step(hzd, work->zone[i], work->f15A4[i], &ctrl->pos)];
        if (i == 0 && work->pair_dist < 1000) {
            work->sub[i] = 5;
            break;
        }
        to.vx = z->x;
        to.vy = z->y;
        to.vz = z->z;
        dog_face(&ctrl->pos, &to, &rot);
        rot.vx = 0;
        if (!work->f1604 && i != 2) {
            if (ctrl->pos.vx > -14000 && ctrl->pos.vx < -4000 && ctrl->pos.vz > -2000 && ctrl->pos.vz < 8000) {
                if (ctrl->pos.vz < 3000 && to.vz > 2400) {
                    work->state[i] = 10;
                    work->sub[i] = 0;
                    break;
                }
                if (ctrl->pos.vz > 2000 && to.vz < 2600) {
                    work->state[i] = 11;
                    work->sub[i] = 0;
                    break;
                }
            }
            if (ctrl->pos.vx > 2000 && ctrl->pos.vx < 10000 && ctrl->pos.vz > -2000 && ctrl->pos.vz < 1500) {
                if (ctrl->pos.vx < 6500 && to.vx > 5900) {
                    work->state[i] = 12;
                    work->sub[i] = 0;
                    break;
                }
                if (ctrl->pos.vx > 5500 && to.vx < 6100) {
                    work->state[i] = 13;
                    work->sub[i] = 0;
                    break;
                }
            }
        }
        dog_turn_toward(&ctrl->turn, &rot, rand_below(2) + 1);
        dog_play(work, 1, 1, i);
        if (zone_relation(hzd, work->zone[i], work->f15A4[i]) <= 0) {
            work->state[i] = 0;
            work->sub[i] = 0;
        }
        if (work->f14D4[i] > 90) {
            work->sub[i] = 5;
        }
        break;
    case 5:
        work->goal[i].vx = ctrl->pos.vx;
        work->goal[i].vz = ctrl->pos.vz;
        work->sub[i] = 6;
        work->f1568[i] = rand_below(32) + 60;
    case 6:
        ctrl->pos.vx = work->goal[i].vx;
        ctrl->pos.vz = work->goal[i].vz;
        work->rots[i][5].vy = work->rots[i][5].vy * 7 / 8;
        dog_play(work, 9, 6, i);
        if (!work->f1604 && i != 2) {
            if (--work->f1568[i] < 0) {
                work->sub[i] = 1;
                work->f1568[i] = rand_below(32) + 60;
            } else {
                dog_zone(work, 6, i);
            }
        }
        break;
    }
}

// While GM_GameStatus bit 1 is set, every dog up to last_dog not in states 8-13 to state 4 (f158C 200), and 1.
int dog_alarm(dog_work *work)
{
    int i;

    if (!(GM_GameStatus & 2)) {
        return 0;
    }
    for (i = 0; i < work->last_dog + 1; i++) {
        if (work->state[i] != 8 && work->state[i] != 9 && work->state[i] != 12 && work->state[i] != 13 &&
            work->state[i] != 10 && work->state[i] != 11) {
            work->f158C[i] = 200;
            work->state[i] = 4;
            work->sub[i] = 0;
        }
    }
    return 1;
}

// Alarm (state 4, sub-steps 0-14): dog i cowers with its head down until f158C falls to 60 (dog 2: 85), then barks
// and gets up; then every dog still up to state 5 at set places while f1608, else this one to state 3.
void dog_cower(dog_work *work, int i)
{
    if (work->sub[i] != 5 && work->sub[i] != 14 && work->f158C[i] <= i / 2 * 25 + 60) {
        work->sub[i] = 5;
        dog_zero_rots(work, 18, i);
        if (!work->f1604) {
            sound_play_kind(&work->ctrl[i].pos, 132, 0);
        } else {
            sound_play_kind(&work->ctrl[i].pos, 134, 0);
        }
    }
    switch (work->sub[i]) {
    case 0:
        work->sub[i] = 1;
        work->f1544[i] = 0;
        dog_zero_rots(work, 18, i);
        work->goal[i].vx = work->ctrl[i].pos.vx;
        work->goal[i].vz = work->ctrl[i].pos.vz;
        sound_play_kind(&work->ctrl[i].pos, 141, 0);
    case 1:
        work->f1574[i] = 128;
        if (work->f1544[i] < 16) {
            work->f1544[i]++;
        }
        work->rots[i][4].vx = work->f1544[i] * 32;
        work->rots[i][5].vx = work->f1544[i] * 32;
        work->ctrl[i].pos.vx = work->goal[i].vx;
        work->ctrl[i].pos.vz = work->goal[i].vz;
        dog_play(work, 2, 1, i);
        break;
    case 5:
        dog_play(work, 16, 14, i);
        break;
    case 14:
        if (work->f1608) {
            for (i = 0; i < 3; i++) {
                if (!work->gone[i]) {
                    work->state[i] = 5;
                    work->sub[i] = 0;
                    if (work->ctrl[i].pos.vx < 6000 || work->ctrl[i].pos.vz > -1500) {
                        work->ctrl[i].pos.vx = i * 500 + 8500;
                        work->ctrl[i].pos.vy = 1000;
                        work->ctrl[i].pos.vz = i * 500 - 1500;
                    }
                }
            }
        } else {
            work->f15F4 = 0;
            work->state[i] = 3;
            work->sub[i] = 0;
        }
        break;
    }
}

// Dog i's frame: its control (held while state 8 and touching a wall, raised in sub-step 37), object, light, target
// and shadow; its breath from part 6, and Zs when f14EC reaches 30.
void dog_update(dog_work *work, int i)
{
    control *ctrl;
    gm_object_full *obj;
    target *t;

    if (!work->f1604) {
        ctrl = &work->ctrl[i];
        obj = &work->obj[i];
        t = work->body_targets[i];
        if (work->state[i] == 8) {
            if (work->ctrl[i].touch || work->f14E0[i] == 1) {
                work->f14E0[i] = 1;
                ctrl->step.vx = 0;
                ctrl->step.vz = 0;
                ctrl->pos.vy = ctrl->height;
            }
        } else {
            work->f14E0[i] = 0;
        }
        if (work->sub[i] == 37) {
            ctrl->step.vx = ctrl->step.vx;
            ctrl->step.vz = ctrl->step.vz;
            ctrl->height = obj->head.height * 3 / 2;
            GM_ActControl(ctrl);
            ctrl->pos.vy = ctrl->height;
        } else {
            GM_ActControl(ctrl);
            ctrl->height = obj->head.height;
            if (ctrl->radius == -2) {
                ctrl->pos.vy = ctrl->height;
                work->f1488[i] = 0;
            } else if (work->f1488[i] < 0 && ctrl->level_hit) {
                work->f1488[i] = 0;
            }
            work->f1488[i] -= 32;
            ctrl->step.vy = work->f1488[i];
        }
        object_act(&obj->head);
        if (D_800B7534.item == 6) {
            obj->head.objs->flags |= 0x100;
        }
        DG_GetLightMatrix2(&ctrl->pos, work->lights[i]);
        GM_MoveTarget(t, &ctrl->pos);
        GM_PushTarget(t);
        if (work->f14EC[i] == -1) {
            if (work->frames[i] % 64 == 0 && work->state[i] != 9) {
                smoke_drift(&obj->head.objs->parts[6].world);
            }
        } else {
            work->f14EC[i]++;
            if (work->f14EC[i] > 30 && gv_frame_count % 4 == 0) {
                smoke_drift_slow(&obj->head.objs->parts[6].world);
            }
            if (work->f14EC[i] == 30) {
                statefx_zzz(&ctrl->pos);
            }
        }
        dog_shadow(work, i);
    }
}

// Dog 2's frame, as dog_update's for a half-size dog: its step halved, its height kept low in some areas during
// actions 24 and 28, its object scaled by half.
void dog_update_small(dog_work *work, int i)
{
    VECTOR scale;
    control *ctrl;
    target *t;
    gm_object_full *obj;

    ctrl = &work->ctrl[i];
    t = work->body_targets[i];
    ctrl->step.vx /= 2;
    ctrl->step.vy /= 2;
    ctrl->step.vz /= 2;
    obj = &work->obj[i];
    if (work->state[2] != 14) {
        if (!work->f1604 && ctrl->pos.vx > 3800 && ctrl->pos.vx < 14200 && ctrl->pos.vz > -14200 &&
            ctrl->pos.vz < -9800) {
            ctrl->pos.vz = -9800;
        }
        if (!work->f1604 && ctrl->pos.vx > -12200 && ctrl->pos.vx < -1800 && ctrl->pos.vz > 11800 &&
            ctrl->pos.vz < 16200) {
            ctrl->pos.vz = 11800;
        }
    }
    if (!work->f1604 &&
        ((ctrl->pos.vx > -500 && ctrl->pos.vx < 3500 && ctrl->pos.vz > 0 && ctrl->pos.vz < 3500) ||
         (ctrl->pos.vx > -11000 && ctrl->pos.vx < -7000 && ctrl->pos.vz > 0 && ctrl->pos.vz < 5000) ||
         (ctrl->pos.vx > 3000 && ctrl->pos.vx < 10000 && ctrl->pos.vz > -2500 && ctrl->pos.vz < 3500)) &&
        (work->cur_action[i] == 24 || work->cur_action[i] == 28)) {
        if (obj->head.height > 200) {
            ctrl->height = 200;
        } else {
            ctrl->height = obj->head.height;
        }
    } else if (work->cur_action[i] == 5 || work->cur_action[i] == 0) {
        ctrl->height = obj->head.height / 3;
    } else {
        ctrl->height = obj->head.height / 2;
    }
    GM_ActControl(ctrl);
    if (ctrl->radius == -2) {
        ctrl->pos.vy = ctrl->height;
        work->f1488[i] = 0;
    } else if (work->f1488[i] < 0 && ctrl->level_hit == 1) {
        work->f1488[i] = 0;
    }
    work->f1488[i] -= 32;
    ctrl->step.vy = work->f1488[i];
    object_act(&obj->head);
    scale.vx = 2048;
    scale.vy = 2048;
    scale.vz = 2048;
    ScaleMatrix(&obj->head.objs->world, &scale);
    if (D_800B7534.item == 6) {
        obj->head.objs->flags |= 0x100;
    }
    DG_GetLightMatrix2(&ctrl->pos, work->lights[i]);
    GM_MoveTarget(t, &ctrl->pos);
    GM_PushTarget(t);
    if (work->f14EC[i] == -1) {
        if (!rand_below(16) && work->state[i] != 9) {
            smoke_drift_slow(&obj->head.objs->parts[6].world);
        }
    } else {
        work->f14EC[i]++;
        if (work->f14EC[i] > 30 && gv_frame_count % 4 == 0) {
            smoke_drift_slow(&obj->head.objs->parts[6].world);
        }
        if (work->f14EC[i] == 30) {
            statefx_zzz(&ctrl->pos);
        }
    }
    dog_shadow(work, i);
}

// Blood from dog i's part `part`, moved by dog_blood_move and turned by dog_blood_turn; blood_new's mode.
void dog_bleed_part(dog_work *work, int part, int mode, int i)
{
    MATRIX m;

    geom_set_matrix(&work->obj[i].head.objs->parts[part].world);
    geom_move(&dog_blood_move);
    geom_turn(&dog_blood_turn);
    ReadRotMatrix(&m);
    blood_new(&m, mode);
}

// Dog i hit by a weapon (at least 60 frames apart): a sound by its kind, blood, then state 8 (the state before
// kept) or 9 (no life left). Not in states 8, 9, nor (but for dog 2) in states 12, 13 or sub-step 37.
void dog_hit(dog_work *work, int i)
{
    target *t;

    t = work->body_targets[i];
    if ((t->damaged & 4) && work->f1580[i] <= 0 && work->state[i] != 8 && work->state[i] != 9) {
        work->f1580[i] = 60;
        if (work->state[2] == 14 && (dog_flags & 1)) {
            dog_flags = (dog_flags & ~1) | 2;
        }
        if (i == 2 || (work->state[i] != 12 && work->state[i] != 13 && work->sub[i] != 37)) {
            if (t->hit_kind == 4) {
                sound_play_at(&work->ctrl[i].pos, 52);
            } else if (t->hit_kind == 3) {
                sound_play_at(&work->ctrl[i].pos, 53);
            }
            dog_bleed_part(work, rand_below(8), 2, i);
            dog_zero_rots(work, 18, i);
            if (t->life < 0) {
                work->state[i] = 9;
                work->sub[i] = 0;
            } else {
                work->prev_state[i] = work->state[i];
                work->state[i] = 8;
                work->sub[i] = 0;
            }
            return;
        }
    }
    t->damaged &= ~4;
}

// The pup scene's camera (steps 1-6 in scene_step): the scope and camera and weapons 4 and 9 put away, the view from
// cam_eye to cam_at while the player is in a box, until dog 2 goes or is hurt; then they come back.
void dog_box_camera(dog_work *work)
{
    switch (work->scene_step) {
    case 1:
        break;
    case 2:
        work->cam_eye = work->ctrl[2].pos;
        work->cam_eye.vy = 2500;
        work->cam_at = gamed_player_pos;
        work->saved_item = D_800B7534.item;
        work->saved_weapon = D_800B7534.weapon;
        work->scene_step = 3;
        if (D_800B7534.item == 1 || D_800B7534.item == 12) {
            D_800B7534.item = -1;
        }
        if (D_800B7534.weapon == 9 || D_800B7534.weapon == 4) {
            D_800B7534.weapon = -1;
        }
        if (!(gamed_flags & 2) && (D_800B7534.item == 2 || D_800B7534.item == 3 || D_800B7534.item == 4)) {
            display_look_at(&D_800B416C, &work->cam_eye, &work->cam_at, 320);
        }
    case 3:
        work->f1610 = 1;
        if (work->player_dist[2] < 2500) {
            work->scene_step = 4;
        }
        if (!(gamed_flags & 2) && (D_800B7534.item == 2 || D_800B7534.item == 3 || D_800B7534.item == 4)) {
            display_look_at(&D_800B416C, &work->cam_eye, &work->cam_at, 320);
        }
        break;
    case 4:
        if (!(gamed_flags & 2) && (D_800B7534.item == 2 || D_800B7534.item == 3 || D_800B7534.item == 4)) {
            display_look_at(&D_800B416C, &work->cam_eye, &work->cam_at, 320);
        }
        if (work->player_dist[2] > 2500 || work->f1610 != 1) {
            work->scene_step = 5;
            work->f1614 = 60;
        }
        break;
    case 5:
        work->scene_step = 6;
        if (work->saved_weapon == 9 || work->saved_weapon == 4) {
            D_800B7534.weapon = work->saved_weapon;
            work->f1614 = 0;
        }
        if (work->saved_item == 1 || work->saved_item == 12) {
            D_800B7534.item = work->saved_item;
            work->f1614 = 0;
        }
    case 6:
        if (--work->f1614 < 0) {
            GM_GameStatus &= ~0x4A0000;
            work->scene_step = 1;
            dog_flags &= ~1;
        }
        break;
    }
}

// Dog i's state routine (states 0-14); dog 2 roams in states 0 and 6 and is only hurt in 9.
void dog_run_state(dog_work *work, int i)
{
    switch (work->state[i]) {
    case 0:
        work->f1598[i] = 0;
        if (i == 2) {
            dog_roam(work, i);
        } else {
            dog_patrol(work, i);
        }
        break;
    case 1:
        work->f1598[i] = 0;
        dog_stand(work, i);
        break;
    case 2:
        work->f1598[i] = 0;
        dog_seek_noise(work, i);
        break;
    case 3:
        work->f1598[i] = 0;
        work->f15F8 = 0;
        work->f15FC = 0;
        dog_wander(work, i);
        break;
    case 4:
        work->f15F8 = 0;
        work->f15FC = 0;
        work->f1598[i] = 0;
        dog_cower(work, i);
        break;
    case 5:
        work->f15F8 = 0;
        work->f15FC = 0;
        dog_alert_chase(work, i);
        break;
    case 14:
        work->f15F8 = 0;
        work->f15FC = 0;
        dog_box_pee(work, i);
        break;
    case 6:
        work->f1598[i] = 0;
        if (i == 2) {
            dog_roam(work, i);
        } else {
            dog_chase(work, i);
        }
        break;
    case 8:
        work->f1598[i] = 0;
        dog_hurt(work, i);
        break;
    case 9:
        work->f1598[i] = 0;
        if (i == 2) {
            dog_hurt(work, i);
        } else {
            dog_down(work, i);
        }
        break;
    case 10:
        dog_walk_pair_1(work, i);
        break;
    case 11:
        dog_walk_pair_2(work, i);
        break;
    case 12:
        dog_walk_route_1(work, i);
        break;
    case 13:
        dog_walk_route_2(work, i);
        break;
    }
}

// obj's model swapped for kmd's (its first 18 parts), the packets freed first.
void dog_set_model(dg_obj *obj, dg_kmd *kmd)
{
    dg_part *part;
    int i;

    opack_free_obj(obj, 0);
    opack_free_obj(obj, 1);
    obj->model = (dg_model *)kmd;
    part = obj->parts;
    for (i = 0; i < 18; i++) {
        part->model = &kmd->parts[i];
        part->polys = kmd->parts[i].n_polys;
        part++;
    }
}

// Messages happy and trap (the dogs to set places), the pup scene's start, each dog's timers, sight of the player,
// state routine, look, model, frame and hit test (gone ones parked); step sounds, the alert's end, a late bark.
void dog_act(dog_work *work)
{
    SVECTOR diff;
    unsigned short codes[3];
    control *ctrl;
    int pass;
    int alarm;
    int seen;
    int state;
    int awake;
    int n;
    int i;

    if (work->f17A8 < 100) {
        work->f17A8++;
    }
    GM_CurrentMap = work->map;
    dog_box_camera(work);
    dog_count_press(work);
    if (work->f1784 == 1) {
        pass = 2;
    } else {
        pass = gv_frame_count % 3;
    }
    codes[0] = name_code((unsigned char *)"happy");
    codes[1] = name_code((unsigned char *)"unhappy");
    codes[2] = name_code((unsigned char *)"trap");
    switch (dog_message_which(work->name, 3, codes)) {
    case 0:
        work->f1608 = 1;
        if (work->f17A8 < 10) {
            work->scene_step = 1;
            for (i = 0; i < 3; i++) {
                if (!work->gone[i]) {
                    work->state[i] = 5;
                    work->sub[i] = 0;
                    work->ctrl[i].pos.vx = rand_around(1024) + 10000;
                    work->ctrl[i].pos.vy = 1000;
                    work->ctrl[i].pos.vz = -rand_below(1024);
                }
            }
        }
        break;
    case 1:
        break;
    case 2:
        work->f1608 = 1;
        work->scene_step = 1;
        for (i = 0; i < 3; i++) {
            if (!work->gone[i]) {
                work->state[i] = 5;
                work->sub[i] = 0;
                if (work->ctrl[i].pos.vx < 6000 || work->ctrl[i].pos.vz > -1500) {
                    work->ctrl[i].pos.vx = i * 500 + 8500;
                    work->ctrl[i].pos.vy = 1000;
                    work->ctrl[i].pos.vz = i * 500 - 1500;
                }
            }
        }
        break;
    }
    if (work->f1608 == 1 && work->scene_step == 1 && (dog_flags & 1)) {
        n = 1;
        switch (work->state[2]) {
        case 0:
        case 1:
        case 2:
        case 3:
        case 5:
        case 7:
            break;
        case 4:
        case 6:
        case 8:
        case 9:
        case 10:
        case 11:
        case 12:
        case 13:
        case 14:
            n = 0;
            break;
        }
        if (n) {
            work->scene_step = 2;
            work->f1610 = 0;
            work->state[0] = 14;
            work->sub[0] = 0;
            work->state[1] = 14;
            work->sub[1] = 0;
            work->state[2] = 14;
            work->sub[2] = 0;
        } else {
            dog_flags = (dog_flags & ~1) | 2;
        }
    }
    alarm = dog_alarm(work);
    vec_sub(&work->ctrl[0].pos, &work->ctrl[1].pos, &diff);
    work->pair_dist = vec_length(&diff);
    seen = 0;
    if (work->f14C4 > 0) {
        work->f14C4--;
    }
    work->f17A0 = 0;
    for (i = 0; i < work->last_dog + 1; i++) {
        if (work->f1580[i] > 0) {
            work->f1580[i]--;
        }
        if (work->f14C8[i] > 0) {
            work->f14C8[i]--;
        }
        state = work->state[i];
        if (work->gone[i]) {
            dog_hide(work, i);
            work->homings[i]->flag = 0;
            if (!work->f1784 && !work->f1788) {
                if (work->f1604) {
                    if (work->f17AC > 0) {
                        work->f17AC--;
                        work->ctrl[i].pos = noise_pos;
                    } else if (gv_frame_count % 256 < 128) {
                        work->ctrl[i].pos = gamed_player_pos;
                    } else if (gv_frame_count % 4096 < 3072) {
                        work->ctrl[i].pos.vx = 11000;
                        work->ctrl[i].pos.vy = 0;
                        work->ctrl[i].pos.vz = 12000;
                    } else {
                        work->ctrl[i].pos.vx = 9000;
                        work->ctrl[i].pos.vy = 0;
                        work->ctrl[i].pos.vz = -8000;
                    }
                } else if (gv_frame_count % 256 < 128) {
                    work->ctrl[i].pos = gamed_player_pos;
                } else {
                    work->ctrl[i].pos.vx = 9000;
                    work->ctrl[i].pos.vy = 0;
                    work->ctrl[i].pos.vz = -8000;
                }
            } else if (gv_frame_count % 256 < 128) {
                work->ctrl[i].pos = gamed_player_pos;
            } else {
                work->ctrl[i].pos = work->f178C;
            }
        } else {
            awake = 0;
            dog_cone_fade(work, i);
            dog_ease(&work->f1574[i], 255, 8);
            if (state != 8 && state != 9 && state != 10 && state != 11 && state != 12 && state != 13) {
                awake = 1;
                dog_check_bark(work, i);
            }
            if (work->obj[i].head.objs->on_screen || pass == i || !awake || work->scene_step) {
                ctrl = &work->ctrl[i];
                work->f17A0++;
                work->player_dist[i] = dog_face(&ctrl->pos, &gamed_player_pos, &work->dirs[i]);
                if (awake) {
                    if (work->f158C[i] > 0) {
                        work->f158C[i]--;
                    }
                    if (work->f158C[i] == 1) {
                        work->f1598[i] = 0;
                    }
                    if (!alarm && !work->f1604) {
                        if (dog_sees(work, i) == 1) {
                            seen++;
                            if (!work->f158C[i] && !work->f1598[i] && state != 6 && work->f1608 != 1 &&
                                work->f15F8 != 1 && !work->scene_step) {
                                work->f15F8 = 1;
                                dog_alert_mark(work, i, 0);
                                if (i != 2) {
                                    work->f1740 = 20;
                                    work->f1744 = i;
                                }
                                if (work->f14C4 <= 0) {
                                    sound_play_at(&ctrl->pos, 83);
                                    work->f14C4 = 30;
                                }
                                work->state[i] = 6;
                                work->sub[i] = 0;
                                work->vibrate = 10;
                            }
                        } else if (state != 6 && work->f15F8 == 1) {
                            work->state[i] = 6;
                            work->sub[i] = 0;
                        }
                    }
                }
                dog_run_state(work, i);
                dog_look(work, i);
                if ((GM_GameStatus & 0x50) || D_800B9F7A) {
                    if (work->full_model[i] != 1) {
                        work->full_model[i] = 1;
                        dog_set_model(work->obj[i].head.objs, work->kmd_full);
                    }
                } else if (work->full_model[i]) {
                    work->full_model[i] = 0;
                    dog_set_model(work->obj[i].head.objs, work->kmd_low);
                }
                if (i == 2) {
                    dog_update_small(work, i);
                } else {
                    dog_apart(work, i);
                    dog_update(work, i);
                }
                dog_hit(work, i);
            }
        }
        if (work->mark_wait[i] > -10) {
            work->mark_wait[i]--;
        }
    }
    for (i = 0; i < 3; i++) {
        work->frames[i]++;
        if (work->cur_action[i] == 1 || work->cur_action[i] == 12) {
            dog_step_sound(work, i);
        }
    }
    if (work->state[0] != 9 && work->state[1] != 9 && work->state[2] != 9 && work->f15F8 == 1 && seen <= 0 &&
        !(gamed_flags & 2) && --work->f15FC < 0 && work->state[0] != 10 && work->state[1] != 10 &&
        work->state[0] != 11 && work->state[1] != 11 && work->state[0] != 12 && work->state[1] != 12 &&
        work->state[0] != 13 && work->state[1] != 13) {
        work->f15F8 = 0;
        work->f15FC = 0;
        dog_set_all(work, 3, 0);
    }
    work->f1778 = gamed_player_pos.vy;
    dog_vibrate(work);
    if (work->f1740 > 0 && --work->f1740 == 0) {
        sound_play_kind(&work->ctrl[work->f1744].pos, 130, 0);
    }
}

void dog_die(dog_work *work)
{
    dg_prim *prim;
    int i;

    for (i = 0; i < work->last_dog + 1; i++) {
        control_free(&work->ctrl[i]);
        GM_FreeObject(&work->obj[i].head);
        prim = work->prims[i];
        if (prim) {
            chanl_dequeue_prim(prim);
            prim_free(prim);
        }
        GM_FreeTarget(work->body_targets[i]);
        GM_ResetHomingTarget(work->homings[i]);
    }
}

// The shadow's quad: semi-transparent, the texture's place and page.
void dog_shadow_pack(POLY_FT4 *p, dg_texture *tex)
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

// An option's next value as a vector; 0 if none.
int dog_parse_vector(unsigned char *opt, SVECTOR *v)
{
    unsigned char *p;

    p = parse_next();
    if (!p) {
        return 0;
    }
    parse_vector(p, (short *)v);
    return 1;
}

// An option's values as ints; how many.
int dog_parse_ints(unsigned char *opt, int *out)
{
    unsigned char *p;
    int *q;
    int n;

    n = 0;
    q = out;
    while ((p = parse_next())) {
        *q = parse_int(p);
        q++;
        n++;
    }
    return n;
}

static __inline__ dg_prim *dog_get_prim(int flags, int n, int chanl, SVECTOR *v, void *extra)
{
    dg_prim *prim;

    prim = prim_make(flags, n, chanl, v, extra);
    if (prim) {
        chanl_queue_prim(prim);
        prim->groups = GM_CurrentMap;
    }
    return prim;
}

// Options h kerchief_proc, o box_proc, b boxes, s f1604, c f1784, r the routes (map entries; their count is
// last_dog, up to 2), l f14B4 (256), d max_downs (2), p f178C; each dog's control, place, object and shadow.
int dog_init(dog_work *work, int name, int map)
{
    int vals[3];
    map_record *mr;
    unsigned char *opt;
    control *ctrl;
    gm_object_full *obj;
    hzd_entry *entry;
    SVECTOR *pts;
    dg_prim *prim;
    dg_texture *tex;
    hzd_handler *hzd;
    int i;
    int k;
    int n;

    work->map = map;
    GM_CurrentMap = map;
    work->name = name;
    mr = map_from_bits(work->map);
    if ((opt = GCL_GetOption('h'))) {
        work->kerchief_proc = parse_int(opt);
    } else {
        work->kerchief_proc = -1;
    }
    if ((opt = GCL_GetOption('o'))) {
        work->box_proc = parse_int(opt);
    } else {
        work->box_proc = -1;
    }
    if ((opt = GCL_GetOption('b'))) {
        work->boxes = parse_int(opt);
    } else {
        work->boxes = 0;
    }
    if ((opt = GCL_GetOption('s'))) {
        work->f1604 = parse_int(opt);
    } else {
        work->f1604 = 0;
    }
    if ((opt = GCL_GetOption('c'))) {
        work->f1784 = parse_int(opt);
        if (work->f1784 != 1) {
            work->f1784 = 0;
        }
    } else {
        work->f1784 = 0;
    }
    if (!work->f1604 && !work->f1784) {
        if ((opt = GCL_GetOption('r'))) {
            work->last_dog = dog_parse_ints(opt, vals);
        }
        if (work->last_dog > 2) {
            work->last_dog = 2;
        }
    } else {
        work->last_dog = 2;
    }
    if ((opt = GCL_GetOption('l'))) {
        work->f14B4 = parse_int(opt);
    } else {
        work->f14B4 = 256;
    }
    if ((opt = GCL_GetOption('d'))) {
        work->max_downs = parse_int(opt);
    } else {
        work->max_downs = 2;
    }
    if (work->max_downs < 0 || work->f1604 == 1 || work->f1784) {
        work->state[0] = 15;
        work->sub[0] = 0;
        work->gone[0] = 1;
        work->ctrl[0].pos = gamed_player_pos;
        work->state[1] = 15;
        work->sub[1] = 0;
        work->gone[1] = 1;
        work->ctrl[1].pos = gamed_player_pos;
    }
    if ((opt = GCL_GetOption('p'))) {
        dog_parse_vector(opt, &work->f178C);
        work->f1788 = 1;
    } else {
        work->f1788 = 0;
    }
    obj = 0;
    for (i = 0; i < work->last_dog + 1; i++) {
        ctrl = &work->ctrl[i];
        if (InitControl(ctrl, name, map) < 0) {
            return -1;
        }
        if (!work->f1784 || i == 2) {
            GM_ConfigControlAttribute(ctrl, 5);
        } else {
            GM_ConfigControlAttribute(ctrl, 0);
        }
        if (work->f1604 != 1) {
            GM_ConfigControlHazard(ctrl, -1, -2, 1000);
        } else if (i == 2) {
            GM_ConfigControlHazard(ctrl, -1, -2, 1000);
        } else {
            GM_ConfigControlHazard(ctrl, -1, -2, -1);
        }
        if (work->f1604 != 1 && i == 2) {
            ctrl->wall_mask = 1;
        } else {
            ctrl->wall_mask = 2;
        }
        GM_ConfigControlInterp(ctrl, 4);
        if (i != 2) {
            if (work->f1604 != 1 && !work->f1784) {
                if (mr->hzd->hzm->n_entries < vals[i] + 1) {
                    vals[i] = 0;
                }
                entry = &mr->hzd->hzm->entries[vals[i]];
                work->n_points[i] = entry->f00;
                if (work->n_points[i] <= 0) {
                    return -1;
                }
                if (work->n_points[i] >= 32) {
                    return -1;
                }
                pts = (SVECTOR *)entry->f04;
                for (k = 0; k < work->n_points[i]; k++) {
                    work->route[i][k].vx = pts->vx;
                    work->route[i][k].vy = pts->vz;
                    work->route[i][k].vz = pts->vy;
                    pts++;
                }
                n = rand_below(4096) % work->n_points[i];
                work->prev_point[i] = n;
                work->point[i] = n + 1;
                if (work->point[i] >= work->n_points[i]) {
                    work->point[i] = 0;
                }
                ctrl->pos = work->route[i][work->point[i]];
            }
        } else {
            work->f15DC = rand_below(2);
            ctrl->pos = work->ctrl[work->f15DC].pos;
        }
        dog_cone(work, i);
        obj = &work->obj[i];
        switch (work->f1604) {
        case 0:
            GM_InitObject(obj, name_code(dog_model), 553, name_code(dog_model));
            GM_ConfigObjectJoint(&obj->head);
            GM_ConfigMotionControl(&obj->head, &work->motions[i], name_code(dog_model),
                                   work->joints[i], 0, ctrl, work->motion_rots[i]);
            GM_ConfigObjectLight(&obj->head, work->lights[i]);
            break;
        case 1:
            GM_InitObject(obj, name_code(dog_model), 553, name_code(dog_motion2));
            GM_ConfigObjectJoint(&obj->head);
            GM_ConfigMotionControl(&obj->head, &work->motions[i], name_code(dog_motion2),
                                   work->joints[i], 0, ctrl, work->motion_rots[i]);
            GM_ConfigObjectLight(&obj->head, work->lights[i]);
            break;
        }
        if ((work->body_targets[i] = target_alloc())) {
            dog_set_targets(work, i);
        }
        work->homings[i] = GM_SetHomingTarget(&obj->head.objs->parts[5].world, ctrl);
        work->homings[i]->flag = 1;
        prim = dog_get_prim(18, 1, 0, work->quads[i], 0);
        work->prims[i] = prim;
        if (!prim) {
            return -1;
        }
        prim->ot_offset = 100;
        tex = text_get(name_code(dog_shadow_tex));
        if (!tex) {
            return -1;
        }
        dog_shadow_pack((POLY_FT4 *)prim->packs[0], tex);
        dog_shadow_pack((POLY_FT4 *)prim->packs[1], tex);
        dog_shadow(work, i);
        if (!work->f1784) {
            work->state[i] = 0;
            work->sub[i] = 0;
            work->f1598[i] = 0;
            work->gone[i] = 0;
        } else if (i == 2) {
            work->state[i] = 0;
            work->sub[i] = 0;
        } else {
            work->body_targets[i]->class = (work->body_targets[i]->class & ~0x1D) | 1;
            work->homings[i]->flag = 0;
        }
        work->f1544[i] = rand_below(4096);
        work->f1488[i] = 0;
        work->pitch[i] = 0;
        work->cur_action[i] = 2;
        work->f1574[i] = 255;
        work->frames[i] = rand_below(4096);
        work->f158C[i] = 0;
        work->f14E0[i] = 0;
        GM_ConfigMotionAdjust(&obj->head, work->rots[i]);
        if (i == 2) {
            hzd = ctrl->map->hzd;
            work->player_pos = work->ctrl[work->f15DC].pos;
            work->player_zone = zone_locate(hzd, &work->player_pos, -1);
            work->zone[i] = zone_locate(hzd, &ctrl->pos, -1);
        }
        if (!work->f1604) {
            wolf_eye_new(&work->obj[i].head.objs->parts[5].world, &work->shown[i]);
        } else {
            GM_GameStatus |= 0x100;
        }
        work->f15B0[i] = 0;
        work->mark_wait[i] = 0;
        work->f14C8[i] = rand_below(64) + 30;
        work->f14EC[i] = -1;
        work->f1580[i] = 0;
        work->full_model[i] = 1;
    }
    work->kmd_full = (dg_kmd *)obj->head.objs->model;
    work->kmd_low = GV_GetCache(cache_id(name_code(dog_low_model), 'k'));
    work->f14C4 = 0;
    work->f15F4 = 0;
    work->f15F8 = 0;
    work->f1608 = 0;
    work->f1748 = 0;
    work->vibrate = 0;
    work->scene_step = 0;
    work->downs = 0;
    work->f1740 = 0;
    work->f1744 = 0;
    work->f17A4 = 0;
    work->f17A8 = 0;
    work->f17AC = 0;
    switch (work->f1604) {
    case 0:
        for (i = 29; i >= 0; i--) {
            work->actions[i] = i;
        }
        break;
    case 1:
        for (i = 29; i >= 0; i--) {
            work->actions[i] = -1;
        }
        work->actions[1] = 1;
        work->actions[2] = 2;
        work->actions[9] = 3;
        work->actions[16] = 6;
        work->actions[24] = 4;
        work->actions[0] = 0;
        work->actions[28] = 5;
        break;
    }
    return 0;
}

// The wolfdogs (from the script).
void *dog_new(int name, int where)
{
    dog_work *work;

    work = actor_new(5, sizeof(dog_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)dog_act, (actor_routine)dog_die, dog_file);
        if (dog_init(work, name, where) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}

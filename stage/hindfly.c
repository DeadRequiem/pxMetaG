// The Hind's flight with 'b' 2 (s11b, s11g, s11h; run by hind_act): guns off until bullet_on, three modes of moves
// about the player, voices, cut-ins and rotor sounds. A file of ours: the code after hind.c has no file name.
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "control.h"
#include "object.h"
#include "camera.h"
#include "geom.h"
#include "line.h"
#include "sound.h"
#include "strctrl.h"
#include "gamed.h"
#include "gcl.h"
#include "util.h"
#include "mts_new.h"
#include "hind.h"

extern int GM_GameStatus;
extern SVECTOR gamed_player_pos;
extern SVECTOR zero_vector;

void *cinema_new(int time, int dark);

void hindfly_sound(SVECTOR *pos, int se);
void hindfly_voice(hind_work *work, int n);
void hindfly_cut_in(hind_work *work);
void hindfly_aim_near(hind_work *work);
int hindfly_view_blocked(hind_work *work);
void hindfly_ease(long *cur, long *goal, int *step, int n);
void hindfly_ease_vec(VECTOR *cur, VECTOR *goal, int n);
void hindfly_ease_rot(SVECTOR *cur, SVECTOR *goal, int n);
void hindfly_mode_0(hind_work *work);
void hindfly_mode_1(hind_work *work);
void hindfly_mode_2(hind_work *work);
void hindfly_act(hind_work *work);

// A sound at pos.
void hindfly_sound(SVECTOR *pos, int se)
{
    sound_play_kind(pos, se, 1);
}

// Voice n of the 'v' option, unless the game is over, the guns are off or a stream plays.
void hindfly_voice(hind_work *work, int n)
{
    if (work->over != 1 && !work->guns_off && strctrl_status() == -1) {
        VoxStream(work->voices[n], 0);
    }
}

// The cut-in (cinema_new, 90 frames): part 2's vertices swapped for the work's own, some of the player's items and
// weapons taken, voices 0 to 3 in turn; f5D8 the side away from the Hind's x.
void hindfly_cut_in(hind_work *work)
{
    if (work->over != 1 && !work->guns_off) {
        work->f5F0 = 90;
        cinema_new(90, 0);
        work->fA70 = ((dg_kmd *)work->body.head.objs->model)->parts[2].vertices;
        ((dg_kmd *)work->body.head.objs->model)->parts[2].vertices = work->f970;
        work->held_item = D_800B7534.item;
        work->held_weapon = D_800B7534.weapon;
        if (D_800B7534.item == 1 || D_800B7534.item == 12 || D_800B7534.item == 5 || D_800B7534.item == 6) {
            D_800B7534.item = -1;
        }
        if (D_800B7534.weapon == 9 || D_800B7534.weapon == 4) {
            D_800B7534.weapon = -1;
        }
        switch (work->f8C4++ % 4) {
        case 0:
            hindfly_voice(work, 0);
            break;
        case 1:
            hindfly_voice(work, 1);
            break;
        case 2:
            hindfly_voice(work, 2);
            break;
        case 3:
            hindfly_voice(work, 3);
            break;
        }
        if (work->ctrl.pos.vx > 0) {
            work->f5D8 = -1;
        } else {
            work->f5D8 = 1;
        }
    }
}

// The aim: near the player (500 times -2 to 1 in each axis).
void hindfly_aim_near(hind_work *work)
{
    work->aim.vx = gamed_player_pos.vx + rand_around(2) * 500;
    work->aim.vy = gamed_player_pos.vy + rand_around(2) * 500;
    work->aim.vz = gamed_player_pos.vz + rand_around(2) * 500;
}

// 1 if a wall lies between the player and halfway to where the Hind is drawn.
int hindfly_view_blocked(hind_work *work)
{
    SVECTOR mid;

    mid.vx = (gamed_player_pos.vx + work->shown.vx) / 2;
    mid.vy = (gamed_player_pos.vy + work->shown.vy) / 2;
    mid.vz = (gamed_player_pos.vz + work->shown.vz) / 2;
    return line_test(work->ctrl.map->hzd, &gamed_player_pos, &mid, 5, 4) != 0;
}

// cur eased an n'th of the way to goal; the step taken into step.
void hindfly_ease(long *cur, long *goal, int *step, int n)
{
    int v;

    v = (*cur * (n - 1) + *goal) / n;
    *step = *cur - v;
    *cur = v;
}

void hindfly_ease_vec(VECTOR *cur, VECTOR *goal, int n)
{
    cur->vx = (cur->vx * (n - 1) + goal->vx) / n;
    cur->vy = (cur->vy * (n - 1) + goal->vy) / n;
    cur->vz = (cur->vz * (n - 1) + goal->vz) / n;
}

// The turn cur eased an n'th of the way to goal, both folded first the short way round.
void hindfly_ease_rot(SVECTOR *cur, SVECTOR *goal, int n)
{
    SVECTOR d;
    int k;

    k = n - 1;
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
    cur->vx = (cur->vx * k + goal->vx) / n;
    cur->vy = (cur->vy * k + goal->vy) / n;
    cur->vz = (cur->vz * k + goal->vz) / n;
}

// Mode 0: up to 20,000 over where it is, out to x 55,000 to 71,383 on the side away from it, about there a time or
// two, in to x 20,000 at 7,000 up by the player's z; then mode 2.
void hindfly_mode_0(hind_work *work)
{
    switch (work->step) {
    case 0:
        work->step = 1;
        work->step_time = 8;
        work->pos3 = work->pos;
    case 1:
        if (work->step_time > 0) {
            hindfly_ease_vec(&work->pos2, &work->pos3, 16);
        } else {
            work->step = 2;
            work->step_time = rand_below(16) + 60;
            work->pos3 = work->pos;
            work->pos3.vy = 20000;
        }
        break;
    case 2:
        if (work->step_time > 0) {
            hindfly_ease_vec(&work->pos2, &work->pos3, 64);
        } else {
            work->f8CC[0] = 1;
            work->step = 3;
            work->step_time = rand_below(32) + 90;
            work->count = rand_below(2);
            if (work->pos3.vx < 0) {
                work->pos3.vx = rand_below(16384) + 55000;
                work->pos3.vy = rand_below(4096) + 20000;
                work->pos3.vz = 8000 - rand_below(4096);
            } else {
                work->pos3.vx = -(rand_below(16384) + 55000);
                work->pos3.vy = 20000;
                work->pos3.vz = 12000 - rand_below(4096);
            }
            work->home = work->pos3;
        }
        break;
    case 3:
        if (work->step_time > 0) {
            hindfly_ease_vec(&work->pos2, &work->pos3, 128);
        } else {
            if (work->count < 0) {
                work->step = 4;
                work->step_time = rand_below(128) + 128;
                if (work->pos3.vx < 0) {
                    work->pos3.vx = -20000;
                }
                if (work->pos3.vx > 0) {
                    work->pos3.vx = 20000;
                }
                work->pos3.vy = 7000;
                work->pos3.vz = gamed_player_pos.vz + rand_around(4096);
                if (work->pos3.vz > 12000) {
                    work->pos3.vz = 12000 - rand_around(4096);
                }
            } else {
                work->step = 3;
                work->step_time = rand_below(16) + 10;
                work->pos3.vx = work->home.vx + rand_around(8192);
                work->pos3.vy = work->home.vy + rand_around(8192);
                work->pos3.vz = work->home.vz + rand_around(8192);
            }
            work->count--;
        }
        break;
    case 4:
        if (work->step_time > 0) {
            hindfly_ease_vec(&work->pos2, &work->pos3, 32);
        } else {
            work->mode = 2;
            work->step = 0;
        }
        break;
    }
}

// Mode 1: up to 20,000, to x 2,000 z -15,000 at 9,000, then about x 2,000 z -2,000 at 12,000 with voices 4-7, aiming on
// even counts after wait, until (1 in 4) mode 0; a hit under firing (gamed_flags 0x800000), the cut-in and mode 0.
void hindfly_mode_1(hind_work *work)
{
    switch (work->step) {
    case 0:
        work->step = 1;
        work->step_time = 8;
        work->pos3 = work->pos;
    case 1:
        if (work->step_time > 0) {
            hindfly_ease_vec(&work->pos2, &work->pos3, 16);
        } else {
            work->step = 2;
            work->step_time = rand_below(16) + 60;
            work->pos3 = work->pos;
            work->pos3.vy = 20000;
        }
        break;
    case 2:
        if (work->step_time > 0) {
            hindfly_ease_vec(&work->pos2, &work->pos3, 64);
        } else {
            work->step = 3;
            work->step_time = rand_below(32) + 150;
            work->count = rand_below(4) * 2 + 8;
            work->pos3.vx = rand_around(4096) + 2000;
            work->pos3.vy = rand_below(1024) + 9000;
            work->pos3.vz = rand_around(2048) - 15000;
        }
        break;
    case 3:
        if (work->firing == 1 && (gamed_flags & 0x800000)) {
            work->firing = 0;
            work->mode = 0;
            work->step = 0;
            hindfly_cut_in(work);
        } else if (work->step_time > 0) {
            hindfly_ease_vec(&work->pos2, &work->pos3, 128);
        } else {
            switch (work->f8C0++ % 4) {
            case 0:
                hindfly_voice(work, 4);
                break;
            case 1:
                hindfly_voice(work, 5);
                break;
            case 2:
                hindfly_voice(work, 6);
                break;
            case 3:
                hindfly_voice(work, 7);
                break;
            }
            if (rand_below(4)) {
                if (!(work->count & 1) && work->wait < 0) {
                    hindfly_aim_near(work);
                    work->firing = 1;
                } else {
                    work->firing = 0;
                    work->f954 = rand_below(8) + 8;
                }
                work->step = 3;
                work->step_time = rand_below(32) + 150;
                work->pos3.vx = rand_around(4096) + 2000;
                work->pos3.vy = rand_below(4096) + 12000;
                work->pos3.vz = rand_around(2048) - 2000;
            } else {
                work->firing = 0;
                work->f954 = rand_below(8) + 8;
                work->mode = 0;
                work->step = 0;
            }
            work->count--;
        }
        break;
    }
}

// Mode 2: at home's x over the player's z, up 1,500 a move (5,000 again above 8,000), aiming on even counts; at the end
// or blocked, mode 0 (half the time) or 1 (1 in 8), else 2-3 more; a hit under firing (0x100) after wait, the cut-in.
void hindfly_mode_2(hind_work *work)
{
    switch (work->step) {
    case 0:
        work->step = 1;
        work->step_time = 8;
        work->pos3 = work->pos;
        work->home = work->pos;
        work->count = rand_below(4) + 4;
        hindfly_aim_near(work);
    case 1:
        if (work->firing == 1 && (gamed_flags & 0x100) && work->wait < 0) {
            work->firing = 0;
            work->f954 = rand_below(2) + 4;
            work->step_time = -1;
            work->count = -1;
            work->wait = 60;
            hindfly_cut_in(work);
        }
        if (work->step_time > 0) {
            hindfly_ease_vec(&work->pos2, &work->pos3, 128);
        } else {
            work->home.vy += 1500;
            if (work->home.vy > 8000) {
                work->home.vy = rand_around(4096) + 5000;
            }
            if (work->count < 0 || hindfly_view_blocked(work)) {
                if (!rand_below(2)) {
                    work->firing = 0;
                    work->f954 = rand_below(4) + 4;
                    if (!rand_below(8)) {
                        switch (rand_below(8)) {
                        case 0:
                        case 1:
                        case 2:
                        case 3:
                        case 4:
                        case 5:
                            hindfly_voice(work, 11);
                            break;
                        case 6:
                            hindfly_voice(work, 12);
                            break;
                        case 7:
                            hindfly_voice(work, 16);
                            break;
                        }
                    }
                    if (rand_below(8)) {
                        work->mode = 0;
                        work->step = 0;
                    } else {
                        work->mode = 1;
                        work->step = 0;
                    }
                } else {
                    switch (rand_below(4)) {
                    case 0:
                        hindfly_voice(work, 10);
                        break;
                    case 1:
                        hindfly_voice(work, 9);
                        break;
                    }
                    work->step = 2;
                    work->step_time = rand_below(32) + 60;
                    work->pos3.vx = work->home.vx;
                    work->pos3.vy = work->home.vy + rand_below(4096);
                    work->pos3.vz = gamed_player_pos.vz + rand_around(8192);
                    if (work->pos3.vz > 12000) {
                        work->pos3.vz = 12000 - rand_around(4096);
                    }
                }
            } else {
                if (!(work->count & 1) && work->wait < 0) {
                    hindfly_aim_near(work);
                    work->firing = 1;
                } else {
                    work->firing = 0;
                    work->f954 = rand_below(4) + 4;
                }
                work->step = 1;
                work->step_time = rand_below(32) + 60;
                work->pos3.vx = work->home.vx;
                work->pos3.vy = work->home.vy + rand_around(2048);
                work->pos3.vz = gamed_player_pos.vz + rand_around(8192);
                if (work->pos3.vz > 12000) {
                    work->pos3.vz = 12000 - rand_around(4096);
                }
            }
            work->count--;
        }
        break;
    case 2:
        if (work->step_time > 0) {
            hindfly_ease_vec(&work->pos2, &work->pos3, 128);
        } else {
            work->step = 1;
            work->step_time = rand_below(32) + 60;
            work->count = rand_below(2) + 2;
            work->pos3.vx = work->home.vx;
            work->pos3.vy = work->home.vy - rand_below(8192);
            work->pos3.vz = gamed_player_pos.vz + rand_around(8192);
            if (work->pos3.vz > 12000) {
                work->pos3.vz = 12000 - rand_around(4096);
            }
        }
        break;
    }
}

// The Hind's move with 'b' 2: voice 8 and the end when destroyed; the aim, the mode (0-2), a sway, the place eased to
// pos2, the heading and rotors; rotor sounds every 8 frames seven eighths of the way to the player, a gun's every 4.
void hindfly_act(hind_work *work)
{
    SVECTOR rot;
    SVECTOR goal;
    SVECTOR v;
    SVECTOR at;
    int step;
    int dy;
    int t;

    if (work->destroyed == 1) {
        hindfly_voice(work, 8);
        GV_DestroyActor(&work->head);
    }
    work->aim.vx = gamed_player_pos.vx;
    work->aim.vy = gamed_player_pos.vy;
    work->aim.vz = gamed_player_pos.vz;
    work->sway_time++;
    work->step_time--;
    work->wait--;
    work->stream = strctrl_status();
    switch (work->mode) {
    case 0:
        hindfly_mode_0(work);
        break;
    case 1:
        hindfly_mode_1(work);
        break;
    case 2:
        hindfly_mode_2(work);
        break;
    }
    t = work->sway_time;
    work->pos2.vy += (rsin(t * 64) - rsin((t - 1) * 64)) / 2;
    work->pos2.vx += rsin(t * 23) - rsin((t - 1) * 23);
    work->pos2.vz += rsin(t * 32) - rsin((t - 1) * 32);
    if (GM_GameStatus & 0x10) {
        at.vx = (camera_final.v.eye.vx * 7 + work->pos.vx) / 8;
        at.vy = camera_final.v.eye.vy;
        at.vz = (camera_final.v.eye.vz * 7 + work->pos.vz) / 8;
    } else {
        at.vx = (gamed_player_pos.vx * 7 + work->pos.vx) / 8;
        at.vy = gamed_player_pos.vy;
        at.vz = (gamed_player_pos.vz * 7 + work->pos.vz) / 8;
    }
    hindfly_ease(&work->pos.vx, &work->pos2.vx, &step, 40);
    v.vx = step;
    hindfly_ease(&work->pos.vy, &work->pos2.vy, &dy, 26);
    v.vy = 0;
    hindfly_ease(&work->pos.vz, &work->pos2.vz, &step, 40);
    v.vz = -step;
    goal.vy = ratan2((gamed_player_pos.vx - work->pos.vx) >> 1, (gamed_player_pos.vz - work->pos.vz) >> 1) & 0xFFF;
    goal.vx = 0;
    goal.vz = 0;
    hindfly_ease_rot(&work->ctrl.turn, &goal, 128);
    rot.vx = 0;
    rot.vy = work->ctrl.rot.vy;
    rot.vz = 0;
    geom_place(&zero_vector, &rot);
    geom_transform(&v, &v, 1);
    work->ctrl.turn.vx = v.vz;
    work->ctrl.turn.vz = v.vx;
    work->body.rots[1].vy -= work->r_turn[0];
    if (work->body.rots[1].vy < 0) {
        work->body.rots[1].vy += 4096;
    }
    work->body.rots[2].vx -= work->r_turn[1];
    if (work->body.rots[2].vx < 0) {
        work->body.rots[2].vx += 4096;
    }
    if (mts_get_vbl_count() - work->f8D8 >= 8) {
        work->f8D8 = mts_get_vbl_count();
        if (!work->guns_off) {
            if (work->f5F0 > 0) {
                sound_play_with(0, 63, 181);
            } else {
                switch (work->f8CC[0]) {
                case 0:
                    hindfly_sound(&at, 181);
                    break;
                case 1:
                    work->f8CC[0] = 2;
                    sound_play_with(0, 127, 179);
                    hindfly_sound(&at, 181);
                    break;
                case 2:
                    work->f8CC[0] = 3;
                    hindfly_sound(&at, 182);
                    break;
                case 3:
                    work->f8CC[0] = 4;
                    hindfly_sound(&at, 183);
                    break;
                case 4:
                    work->f8CC[0] = 0;
                    hindfly_sound(&at, 184);
                    break;
                }
            }
        } else {
            sound_play_with(0, 8, 181);
        }
    }
    if (!work->f958 && mts_get_vbl_count() - work->f8DC >= 4) {
        work->f8DC = mts_get_vbl_count();
        if (!work->guns_off && work->firing == 1) {
            hindfly_sound(&at, 177);
        }
    }
}

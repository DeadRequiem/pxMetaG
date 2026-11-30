// Sniper Wolf's think code (s10a, s10ar and s12a): her states, her route, her shots and her cut-in. It reads
// Meryl's place (melthnk.c's) where she is in the stage.
#include "sdk.h"
#include "actor.h"
#include "gvd.h"
#include "pad.h"
#include "display.h"
#include "dg.h"
#include "chanl.h"
#include "control.h"
#include "object.h"
#include "motion.h"
#include "target.h"
#include "line.h"
#include "geom.h"
#include "camera.h"
#include "blood.h"
#include "bullet.h"
#include "anime.h"
#include "sound.h"
#include "stagesnd.h"
#include "gamed.h"
#include "gcl.h"
#include "util.h"
#include "mark.h"
#include "wolf2.h"

#define ABS(x) ((x) >= 0 ? (x) : -(x))

extern int gv_frame_count;
extern int GM_GameStatus;
extern int gamed_over_state;
extern SVECTOR zero_vector;
extern SVECTOR gamed_player_pos;
extern gm_object *player_object;
int GM_ConfigMotionAdjust(gm_object *obj, SVECTOR *adjust);
int GM_ConfigMotionControl(gm_object *obj, motion_ctrl *m, int name, motion_joint *a_joints, motion_joint *b_joints,
                           control *ctrl, SVECTOR *rots);
void *rfsight_new_demo(void);
// In each stage's data:
extern SVECTOR wolfthnk_blood_offset;   // (0, 0, 100)
extern SVECTOR wolfthnk_blood_turn;     // (-1024, 0, 0)
extern SVECTOR wolfthnk_muzzle;         // (10, -800, -120) from the rifle's part
extern SVECTOR wolfthnk_flash;          // (10, -2000, -70) on from the muzzle
extern SVECTOR melthnk_pos;             // Meryl's place, each frame

// Blood 100 out from part n, turned a quarter turn.
void wolfthnk_blood(wolf2_work *work, int part, int mode)
{
    MATRIX m;

    geom_set_matrix(&work->obj.head.objs->parts[part].world);
    geom_move(&wolfthnk_blood_offset);
    geom_turn(&wolfthnk_blood_turn);
    ReadRotMatrix(&m);
    blood_new(&m, mode);
}

// Whether the map stops the line from her rifle's part halfway to her aim.
int wolfthnk_blocked_near(wolf2_work *work)
{
    SVECTOR from;
    SVECTOR mid;

    from.vx = work->obj.head.objs->parts[4].world.t[0];
    from.vy = work->obj.head.objs->parts[4].world.t[1];
    from.vz = work->obj.head.objs->parts[4].world.t[2];
    mid.vx = (work->aim.vx + from.vx) / 2;
    mid.vy = (work->aim.vy + from.vy) / 2;
    mid.vz = (work->aim.vz + from.vz) / 2;
    return line_test(work->ctrl.map->hzd, &from, &mid, 5, 4) != 0;
}

// Whether the map stops the line from her aim back to halfway.
int wolfthnk_blocked_far(wolf2_work *work)
{
    SVECTOR from;
    SVECTOR mid;

    from.vx = work->obj.head.objs->parts[4].world.t[0];
    from.vy = work->obj.head.objs->parts[4].world.t[1];
    from.vz = work->obj.head.objs->parts[4].world.t[2];
    mid.vx = (work->aim.vx + from.vx) / 2;
    mid.vy = (work->aim.vy + from.vy) / 2;
    mid.vz = (work->aim.vz + from.vz) / 2;
    return line_test(work->ctrl.map->hzd, &work->aim, &mid, 5, 4) != 0;
}

// A shot (sound 179) from her rifle turned to her aim, with a flash, if the line is clear or 'q' 2 or fA04 or f718 1;
// with f718 1, while the player lives, it is made at the player's place, and with 'd' takes the weapon and item.
void wolfthnk_fire(wolf2_work *work)
{
    MATRIX m;
    MATRIX m2;
    SVECTOR from;
    SVECTOR rot;

    if (gamed_flags & 0x800180) {
        return;
    }
    if (work->f9E8 != 2 && work->fA04 != 1 && work->f718 != 1) {
        if (wolfthnk_blocked_far(work) == 1) {
            return;
        }
        if (wolfthnk_blocked_near(work) == 1) {
            return;
        }
    }
    work->f71C = 0;
    work->shots--;
    from.vx = work->obj.head.objs->parts[4].world.t[0];
    from.vy = work->obj.head.objs->parts[4].world.t[1];
    from.vz = work->obj.head.objs->parts[4].world.t[2];
    wolf2_turn_to(work->laser_len, &from, &work->aim, &rot);
    m = work->obj.head.objs->parts[4].world;
    RotMatrixYXZ_gte(&rot, &m);
    m2 = m;
    geom_set_matrix(&m2);
    geom_move(&wolfthnk_muzzle);
    ReadRotMatrix(&m);
    rot.vx = 1024;
    rot.vy = 0;
    rot.vz = 0;
    if (work->f718 != 1) {
        anime_small_flash(&m);
        geom_set_matrix(&m);
        geom_move(&wolfthnk_flash);
        geom_turn(&rot);
        ReadRotMatrix(&m);
        if (work->kind == 0) {
            bullet_new_full(512, &m, 2, 0, 1, 10, 128, 300000, 5000);
        } else {
            bullet_new_full(1024, &m, 2, 0, 1, 10, 128, 300000, 5000);
        }
    } else {
        rot.vx = 512;
        rot.vy = 0;
        rot.vz = 0;
        if (var_link[11] && !gamed_over_state) {
            work->fA70 = 1;
            geom_place(&gamed_player_pos, &rot);
            ReadRotMatrix(&m);
            if (work->f9C8 != -1) {
                bullet_new_full(2048, &m, 2, 0, 1, 10, 0, 500, 2000);
                if (work->f9C8 != -1) {
                    work->saved_item = var_link[15];
                    work->saved_weapon = var_link[14];
                    if (D_800B7534.item == 1 || D_800B7534.item == 12 || D_800B7534.item == 5 ||
                        D_800B7534.item == 6) {
                        D_800B7534.item = -1;
                    }
                    if (D_800B7534.weapon == 9 || D_800B7534.weapon == 4) {
                        D_800B7534.weapon = -1;
                    }
                    work->f9CC = 1;
                }
            } else {
                bullet_new_full(2048, &m, 2, 0, 1, 10, 64, 500, 2000);
            }
        }
    }
    sound_play_with(0, 19, 179);
    wolf2_clear(work->adjust, 16);
}

// 1 once in 8, every 32 frames, while she glints.
int wolfthnk_glint_chance(wolf2_work *work)
{
    if (work->glinted == 1 && !(gv_frame_count & 0x1F) && rand_below(8) == 0) {
        return 1;
    }
    return 0;
}

void wolfthnk_clear_hits(wolf2_work *work)
{
    if (work->fA2C <= 0) {
        work->body->damaged &= ~4;
        work->body2->damaged &= ~4;
        work->f748 = 0;
    }
}

// The distance from a place to her aim (in steps of 16).
int wolfthnk_aim_dist(wolf2_work *work, SVECTOR *pos)
{
    int dx;
    int dy;
    int dz;

    dx = (pos->vx - work->aim.vx) >> 4;
    dy = (pos->vy - work->aim.vy) >> 4;
    dz = (pos->vz - work->aim.vz) >> 4;
    return SquareRoot0(dx * dx + dy * dy + dz * dz) << 4;
}

// Starts the action, or once it has reached its end goes to mode next.
void wolfthnk_action(wolf2_work *work, int action, int next)
{
    if (work->action != action) {
        work->action = action;
        GM_ConfigObjectAction(&work->obj.head, action, 0, 4);
    } else if (work->obj.head.action_state == 1) {
        work->mode = next;
    }
}

// Starts the action once the one now has reached its end.
void wolfthnk_action_after(wolf2_work *work, int action)
{
    if (work->obj.head.action_state == 1) {
        work->action = action;
        GM_ConfigObjectAction(&work->obj.head, action, 0, 4);
    }
}

void wolfthnk_set_action(wolf2_work *work, int action)
{
    work->action = action;
    GM_ConfigObjectAction(&work->obj.head, action, 0, 4);
}

// Starts action a, then at its end action b and mode next.
void wolfthnk_action_then(wolf2_work *work, int a, int b, int next)
{
    if (work->action != a) {
        work->action = a;
        GM_ConfigObjectAction(&work->obj.head, a, 0, 4);
    } else if (work->obj.head.action_state == 1) {
        work->action = b;
        GM_ConfigObjectAction(&work->obj.head, b, 0, 4);
        work->mode = next;
    }
}

// Her bar once, with its music unless the game is over.
void wolfthnk_start_bar(wolf2_work *work)
{
    if (!work->bar_state && !work->no_lives) {
        work->bar_state = 1;
        if (!gamed_over_state) {
            stagesnd_set_music(0x1000002);
        }
    }
}

// Seen down a scope zoomed past 900 with her on screen and the line to her aim clear: with the PSG1 a count from
// 150; at 30 sound 131 and a mark over her part 6, at 1 mode next (unless her mode is 0 or 34).
void wolfthnk_scoped(wolf2_work *work, int next)
{
    if (wolfthnk_blocked_near(work) == 1) {
        return;
    }
    if (camera_cam.screen_dist < 900) {
        return;
    }
    if (work->obj.head.objs->on_screen) {
        if (work->scoped == 0 && D_800B7534.weapon == 9) {
            work->scoped = 1;
            work->glint_time = 150;
        }
        if (work->obj.head.objs->on_screen) {
            if (work->glint_time != 0) {
                if (--work->glint_time == 30) {
                    sound_play_with(0, 127, 131);
                    mark_show(&work->obj.head.objs->parts[6].world, 0);
                }
                if (work->glint_time == 1) {
                    if (work->mode != 0 && work->mode != 34) {
                        work->mode = next;
                    }
                    work->glint_time = 0;
                }
            }
            if (work->obj.head.objs->on_screen) {
                return;
            }
        }
    }
    work->scoped = 0;
}

// The route's next point (1 in 4 the way turns: see open-items.md), kept within the points; unless keep, she turns a
// quarter one way or the other by which side of her it lies.
void wolfthnk_next_point(wolf2_work *work, int keep)
{
    int step;

    if (rand_below(4) == 0) {
        if (work->back == 1) {
            work->back = 0;
        }
        if (work->back == 0) {
            work->back = 1;
        }
    }
    step = 1;
    if (work->back == 1) {
        step = -1;
    }
    work->next_point = work->point + step;
    if (work->n_points - 1 < work->next_point) {
        work->next_point = work->n_points - 2;
        work->back = 1;
    }
    if (work->next_point < 0) {
        work->next_point = 1;
        work->back = 0;
    }
    if (work->points[work->next_point].vx > work->ctrl.pos.vx) {
        if (!keep) {
            work->ctrl.turn.vy -= 1024;
        }
    } else if (!keep) {
        work->ctrl.turn.vy += 1024;
    }
    work->point = work->next_point;
}

// Faces point 32, then a quarter turn by which side of her the next point lies, unless keep.
void wolfthnk_face_point(wolf2_work *work, int keep)
{
    int dx;
    int dz;
    int dir;

    dz = work->points[32].vz - work->ctrl.pos.vz;
    dx = work->points[32].vx - work->ctrl.pos.vx;
    dir = ratan2(dx, dz) & 0xFFF;
    work->ctrl.turn.vy = dir;
    if (work->ctrl.pos.vx < work->points[work->next_point].vx) {
        if (!keep) {
            work->ctrl.turn.vy = dir - 1024;
        }
    } else if (!keep) {
        work->ctrl.turn.vy = dir + 1024;
    }
}

// Which way along x (100 at a time, up to four) the line from 1000 above her to halfway to her aim clears sooner:
// 1 towards -x, 2 towards +x, 3 alike (always for 'k' 0), 0 if either way stays blocked or neither needs a move.
int wolfthnk_clear_side(wolf2_work *work)
{
    SVECTOR to;
    SVECTOR from;
    SVECTOR mid;
    int step;
    int a;
    int b;

    step = 100;
    if (work->kind == 0) {
        return 3;
    }
    from = work->ctrl.pos;
    from.vy += 1000;
    mid.vx = (work->aim.vx + from.vx) / 2;
    mid.vy = (work->aim.vy + from.vy) / 2;
    mid.vz = (work->aim.vz + from.vz) / 2;
    to = mid;
    for (a = 0; a < 4; a++) {
        if (!line_test(work->ctrl.map->hzd, &from, &to, 5, 2)) {
            break;
        }
        to.vx -= step;
        from.vx -= step;
    }
    from = work->ctrl.pos;
    from.vy += 1000;
    to = mid;
    for (b = 0; b < 4; b++) {
        if (!line_test(work->ctrl.map->hzd, &from, &to, 5, 2)) {
            break;
        }
        to.vx += step;
        from.vx += step;
    }
    if (a == 4 || b == 4) {
        return 0;
    }
    if (a != 0 && a == b) {
        return 3;
    }
    if (a < b) {
        return 1;
    }
    if (b < a) {
        return 2;
    }
    return 0;
}

// Her states by mode: along the route from point to point (18 to 21), aiming down the scope and firing (22 to 29,
// 0 to 5, 34), reloading, moving between cover, hurt and down (6 to 17, 30 to 33).
// Not built: kept as assembly until it matches (open-items.md).
void wolfthnk_state(wolf2_work *work)
{
    SVECTOR pos;
    SVECTOR rot;
    SVECTOR v;
    SVECTOR d;
    int dx;
    int dy;
    int dz;
    int r;

    switch (work->mode) {
    case 18:
        work->aim = gamed_player_pos;
        wolf2_size_a(work);
        work->f720 = rand_below(4);
        work->f9A8 = 0;
        wolf2_clear(work->adjust, 16);
        work->f6F4 = 0;
        work->f6F8 = 0;
        wolfthnk_next_point(work, 1);
        work->mode = 19;
        pos = work->points[work->point];
        dx = (pos.vx - work->aim.vx) >> 4;
        dy = (pos.vy - work->aim.vy) >> 4;
        dz = (pos.vz - work->aim.vz) >> 4;
        wolf2_turn_to(SquareRoot0(dx * dx + dy * dy + dz * dz) << 4, &work->aim, &pos, &rot);
        rot.vx -= 1024;
        geom_place(&pos, &rot);
        v = zero_vector;
        v.vz = -1500;
        geom_transform(&v, &v, 1);
        work->points[32] = v;
    case 19:
        wolfthnk_face_point(work, 1);
        d.vx = ABS(work->ctrl.pos.vx - work->points[32].vx);
        d.vz = ABS(work->ctrl.pos.vz - work->points[32].vz);
        if (d.vx < 200) {
            work->ctrl.turn = zero_vector;
            work->ctrl.rot = zero_vector;
            if ((work->kind == 1 && work->points[32].vx > -4000 && work->points[32].vx < 7000) ||
                (rand_below(16) == 0 && work->point_values[work->point] != 1)) {
                work->mode = 18;
                break;
            }
            switch (work->point_values[work->point]) {
            case 0:
                sound_play_with(0, 31, 9);
                wolf2_set_mode(work, 6);
                wolfthnk_action_then(work, 3, 0, 0);
                break;
            case 1:
                sound_play_with(0, 31, 9);
                wolf2_set_mode(work, 7);
                wolfthnk_set_action(work, 11);
                break;
            case 2:
                work->f6F8 = 0;
                work->mode = 20;
                wolf2_size_b(work);
                wolfthnk_set_action(work, 13);
                break;
            case 3:
                work->mode = 30;
                break;
            }
        } else {
            wolfthnk_action(work, 25, 19);
        }
        break;
    case 30:
        work->f9A8 = 1;
        wolfthnk_action_then(work, 3, 0, 31);
        work->f6F4 = rand_below(32) + 150;
        break;
    case 31:
        wolfthnk_set_action(work, 0);
        if (work->f6F4-- <= 0) {
            work->mode = 33;
        }
        break;
    case 20:
        work->mode = 21;
        wolf2_size_b(work);
    case 21:
        pos = work->points[work->point];
        dx = (pos.vx - gamed_player_pos.vx) / 16;
        dy = (pos.vy - gamed_player_pos.vy) / 16;
        dz = (pos.vz - gamed_player_pos.vz) / 16;
        wolf2_turn_to(SquareRoot0(dx * dx + dy * dy + dz * dz) << 4, &gamed_player_pos, &pos, &rot);
        rot.vx -= 1024;
        geom_place(&pos, &rot);
        v = zero_vector;
        v.vz = -1000;
        geom_transform(&v, &v, 1);
        dx = (v.vx - work->ctrl.pos.vx) / 16;
        dy = (v.vy - work->ctrl.pos.vy) / 16;
        dz = (v.vz - work->ctrl.pos.vz) / 16;
        if ((SquareRoot0(dx * dx + dy * dy + dz * dz) << 4) > 1100) {
            work->mode = 18;
        } else {
            work->ctrl.pos = v;
            work->laser_on = 0;
            r = rand_below(1024);
            wolf2_set_wait(work);
            if (work->f6F8 == 30) {
                if (rand_below(8) == 0) {
                    work->mode = 18;
                }
            } else if (r < 513 && work->f6F8 >= 240) {
                work->f6F8 = 0;
                work->f6E4 = 1;
                work->f6F4++;
                switch (wolfthnk_clear_side(work)) {
                case 0:
                    work->mode = 18;
                    break;
                case 1:
                    work->mode = 22;
                    sound_play_with(0, 31, 9);
                    wolf2_size_a(work);
                    break;
                case 2:
                    work->mode = 26;
                    sound_play_with(0, 31, 9);
                    wolf2_size_a(work);
                    break;
                case 3:
                    if (rand_below(2) == 0) {
                        work->mode = 22;
                    } else {
                        work->mode = 26;
                    }
                    sound_play_with(0, 31, 9);
                    wolf2_size_a(work);
                    break;
                }
            } else if (work->f6F4 >= r) {
                work->mode = 18;
                wolf2_size_a(work);
            }
        }
        wolfthnk_set_action(work, 13);
        break;
    case 22:
        work->laser_on = 1;
        wolfthnk_action(work, 14, 23);
        break;
    case 23:
        wolfthnk_scoped(work, 18);
        if (work->wait-- < 0 || wolfthnk_glint_chance(work)) {
            work->mode = 24;
        }
        wolfthnk_set_action(work, 15);
        break;
    case 24:
        work->laser_on = 0;
        wolfthnk_fire(work);
        work->mode = 25;
        wolfthnk_set_action(work, 16);
        break;
    case 25:
        wolfthnk_action(work, 17, 20);
        break;
    case 26:
        work->laser_on = 1;
        wolfthnk_action(work, 18, 27);
        break;
    case 27:
        wolfthnk_scoped(work, 18);
        if (work->wait-- < 0 || wolfthnk_glint_chance(work)) {
            work->mode = 28;
        }
        wolfthnk_set_action(work, 19);
        break;
    case 28:
        work->laser_on = 0;
        wolfthnk_fire(work);
        work->mode = 29;
        wolfthnk_set_action(work, 20);
        break;
    case 29:
        wolfthnk_action(work, 21, 20);
        break;
    case 6:
        work->f6F4 = 1;
        wolfthnk_action_then(work, 3, 0, 0);
        break;
    case 7:
        work->f6F4 = 1;
        wolfthnk_set_action(work, 11);
        wolf2_set_mode(work, 1);
        break;
    case 0:
        work->fA2C = -1;
        wolf2_size_d(work);
        work->laser_on = 1;
        wolfthnk_scoped(work, 4);
        if (work->wait-- < 0 || wolfthnk_glint_chance(work)) {
            work->mode = 2;
        } else {
            wolfthnk_set_action(work, 0);
        }
        break;
    case 1:
        wolf2_size_c(work);
        if (!wolfthnk_blocked_near(work)) {
            work->wait = 30;
        }
        work->mode = 34;
    case 34:
        work->laser_on = 1;
        wolfthnk_scoped(work, 5);
        if (work->wait-- < 0 || wolfthnk_glint_chance(work)) {
            work->mode = 3;
        } else {
            wolfthnk_set_action(work, 11);
        }
        break;
    case 2:
        wolfthnk_action_after(work, 1);
        work->laser_on = 0;
        wolfthnk_fire(work);
        if (work->shots <= 0) {
            work->mode = 16;
            work->shots = work->f6E0;
        } else if (rand_below(2) == 0) {
            work->mode = 4;
        } else {
            work->f6F4 = 1;
            wolf2_set_mode(work, 0);
        }
        break;
    case 3:
        wolfthnk_action_after(work, 12);
        work->laser_on = 0;
        wolfthnk_fire(work);
        if (work->shots <= 0) {
            work->mode = 17;
            work->shots = work->f6E0;
        } else {
            work->mode = 5;
        }
        break;
    case 16:
        wolfthnk_action(work, 24, 0);
        break;
    case 17:
        wolfthnk_action(work, 23, 1);
        break;
    case 4:
        work->laser_on = 0;
        wolfthnk_action(work, 2, 18);
        break;
    case 5:
        work->laser_on = 0;
        work->mode = 18;
        break;
    case 8:
        wolfthnk_action(work, 7, 18);
        break;
    case 9:
        if (work->fA4C != -1) {
            GM_GameStatus |= 0x10000000;
        }
        if (work->action != 10) {
            work->action = 10;
            GM_ConfigObjectAction(&work->obj.head, 10, 0, 0);
        } else if (work->obj.head.action_state == 1) {
            work->action = 9;
            GM_ConfigObjectAction(&work->obj.head, 9, 0, 0);
            work->f6F4 = 90;
            work->mode = 11;
        }
        break;
    case 10:
    case 33:
        wolfthnk_action(work, 2, 18);
        break;
    case 12:
        if (rand_below(16) < 2) {
            wolfthnk_action(work, 6, 15);
        } else {
            wolfthnk_action(work, 6, 4);
        }
        break;
    case 13:
        if (work->fA4C != -1) {
            GM_GameStatus |= 0x10000000;
        }
        work->f6F4 = 90;
        wolfthnk_action_then(work, 8, 9, 11);
        break;
    case 15:
        work->f6F4 = 1;
        wolf2_set_mode(work, 0);
        wolfthnk_set_action(work, 0);
        break;
    case 11:
        wolfthnk_action(work, 9, 11);
        work->placed = 1;
        if (work->f6F4 > 0) {
            work->f6F4--;
            if (work->fA4C != -1 && var_link[11] && !gamed_over_state) {
                GCL_ForceExecProc(work->fA4C, 0);
            }
        }
        break;
    }
}

void wolfthnk_run_state(wolf2_work *work)
{
    if (work->f6D0 == 0) {
        wolfthnk_state(work);
    }
}

// Her 'd' procedure with the player's place.
void wolfthnk_run_d(wolf2_work *work)
{
    script_args args;
    int vals[3];

    args.argc = 3;
    args.argv = vals;
    vals[0] = gamed_player_pos.vx;
    vals[1] = gamed_player_pos.vy;
    vals[2] = gamed_player_pos.vz;
    GCL_ExecProc(work->f9C8, &args);
}

// Her cut-in: sound 135 every 60 frames, the player's button 0x1000 held off, and channel 1's view from fA18 a 32nd
// of the way to the player, swaying.
void wolfthnk_cut(wolf2_work *work)
{
    SVECTOR eye;
    SVECTOR at;
    SVECTOR pos;

    if (gv_frame_count % 60 == 0) {
        sound_play_with(0, 63, 135);
    }
    pos = gamed_player_pos;
    pads[0].press = pads[0].status &= ~0x1000;
    pos.vy += (rsin(gv_frame_count * 64) - rsin(gv_frame_count * 31) / 2 - rsin(gv_frame_count * 131) / 2) / 16;
    pos.vx += (rsin(gv_frame_count * 23) - rsin(gv_frame_count * 45) / 2 - rsin(gv_frame_count * 145) / 2) / 16;
    eye = work->fA18;
    at.vx = (work->fA18.vx * 31 + pos.vx) / 32;
    at.vy = (work->fA18.vy * 31 + pos.vy) / 32;
    at.vz = (work->fA18.vz * 31 + pos.vz) / 32;
    display_look_at(&chanl_channels[1], &eye, &at, 3721);
    camera_final.v.eye = eye;
    camera_final.v.target = at;
    camera_cam.shake = 0;
    camera_cam.screen_dist = 3721;
}

// Each frame: her targets, the scope's veil and glint, the shot through 'd' and its cut-in (the player held until 150,
// then 'd' run and her gone), a hit's blood and sounds, the dead model when her lives run out ('k' not 0).
void wolfthnk_think(wolf2_work *work)
{
    target *body;
    target *body2;
    SVECTOR pos;
    MATRIX m1;
    MATRIX m2;
    unsigned long *ot;
    int f;

    work->glinted = 0;
    m1 = work->obj.head.objs->parts[work->fA5C].world;
    m2 = work->obj.head.objs->parts[work->fA60].world;
    body = work->body;
    body2 = work->body2;
    if (work->kind == 0 && D_800B7534.weapon == 3) {
        body->class = (body->class & ~0x15) | 1;
        body2->class = (body2->class & ~0x15) | 1;
        work->fA54 = 90;
    } else if (work->fA54 > 0) {
        work->fA54--;
    } else {
        work->fA54 = 0;
        body->class |= 0x15;
        body2->class |= 0x15;
    }
    if (work->kind == 0 || work->f9C8 == -1) {
        GM_GameStatus &= ~0x10000000;
    }
    GM_GameStatus |= 0x100;
    if (work->f6EC > 0) {
        work->f6EC--;
    }
    if (work->f9C8 != -1) {
        if (work->f9CC == 2) {
            if (work->f9F0 != 1) {
                work->f9F0 = 1;
                rfsight_new_demo();
                GM_GameStatus |= 0x4A0000;
            }
            wolfthnk_cut(work);
            if (!(gamed_flags & 0x800000) || D_800B7534.item == 2 || D_800B7534.item == 3 ||
                D_800B7534.item == 4) {
                work->f9CC = 3;
            }
        }
        if (work->f9CC >= 3) {
            work->f9CC++;
            wolfthnk_cut(work);
            pad_fixed.pad[0] = 0;
            pad_fixed.pad[1] = 0;
            f = work->f9CC;
            if (f == 40) {
                pad_fixed.pad[0] = 64;
            } else if (f == 70) {
                pad_fixed.pad[0] = 4096;
            } else if (f == 85) {
                pad_fixed.pad[0] = 64;
            } else if (f == 119) {
                sound_play_with(0, 63, 16);
            } else if (f == 149) {
                if (work->saved_weapon == 9 || work->saved_weapon == 4) {
                    D_800B7534.weapon = work->saved_weapon;
                }
                if (work->saved_item == 1 || work->saved_item == 12 || work->saved_item == 5 ||
                    work->saved_item == 6) {
                    D_800B7534.item = work->saved_item;
                }
                pad_fixed.pad[0] = 12;
            } else if (f >= 150) {
                GM_GameStatus &= ~0x40000000;
                wolfthnk_run_d(work);
                GV_DestroyActor(&work->head);
            }
        }
        if (work->f9CC == 1 && var_link[11] && !gamed_over_state) {
            work->f9CC = 2;
            pad_fixed.pad[0] = 0;
            pad_fixed.pad[1] = 0;
            GM_GameStatus |= 0x40000000;
            if (gamed_player_pos.vx < 13000) {
                work->fA18.vx = 7464;
            } else {
                work->fA18.vx = -10536;
            }
            work->fA18.vy = 8000;
            work->fA18.vz = -14000;
        }
    }
    if (gv_frame_count % 15 == 0 && rand_below(2) == 0) {
        work->aim.vx = player_object->objs->parts[4].world.t[0];
        work->aim.vy = player_object->objs->parts[4].world.t[1];
        work->aim.vz = player_object->objs->parts[4].world.t[2];
        if (work->f9E8 == 2) {
            if (wolfthnk_blocked_far(work)) {
                work->fA04 = 1;
                work->aim = melthnk_pos;
            } else {
                work->fA04 = 0;
            }
        }
    }
    work->laser_len = wolfthnk_aim_dist(work, &work->ctrl.pos);
    if (work->lives > 0 && gamed_player_pos.vz < work->f9D0 && ~(gamed_flags & 0x800000) &&
        D_800B7534.weapon != 9 && var_link[11] && !gamed_over_state) {
        GM_GameStatus |= 0x10000000;
        if (D_800B7534.item == 1 || D_800B7534.item == 12 || D_800B7534.item == 5 || D_800B7534.item == 6) {
            D_800B7534.item = -1;
        }
        if (D_800B7534.weapon == 9 || D_800B7534.weapon == 4) {
            D_800B7534.weapon = -1;
        }
        work->f718 = 1;
        work->wait = 0;
        work->ctrl.rot = work->points[33];
        work->body->damaged &= ~4;
        work->body2->damaged &= ~4;
        if (work->fA08 == 0) {
            work->fA08 = 1;
        }
        if (work->f9C8 == -1 || work->fA70 == 0) {
            wolfthnk_fire(work);
        }
        if (work->fA08 == 1) {
            work->fA08 = 2;
        }
    } else {
        if (work->no_lives == 1 && work->fA6C == 0) {
            goto laser;
        }
        if (work->f9C8 != -1) {
            work->dot->flags |= 0x100;
            work->laser->flags |= 0x100;
            body->class |= 0x200;
            body2->class |= 0x200;
            body->damaged |= 4;
            body2->damaged |= 4;
            GM_MoveTarget(body, &pos);
            GM_MoveTarget(body2, &pos);
            body->center.vx = work->body_offset.vx + m1.t[0];
            body->center.vy = work->body_offset.vy + m1.t[1];
            body->center.vz = work->body_offset.vz + m1.t[2];
            body2->center.vx = work->body2_offset.vx + m2.t[0];
            body2->center.vy = work->body2_offset.vy + m2.t[1];
            body2->center.vz = work->body2_offset.vz + m2.t[2];
            return;
        }
        work->f718 = 0;
        switch (work->stage) {
        case 0:
            wolfthnk_start_bar(work);
            work->stage = 1;
            break;
        case 1:
            wolfthnk_run_state(work);
            break;
        }
        if (work->lives <= 0) {
            pos.vx = 0;
            pos.vy = -10000;
            pos.vz = 0;
            body->class |= 0x200;
            body2->class |= 0x200;
            GM_MoveTarget(body, &pos);
            GM_MoveTarget(body2, &pos);
            work->glint = zero_vector;
            return;
        }
        wolf2_aim(work, work->wait, work->aim_dx, work->aim_dy);
    }
laser:
    wolf2_laser(work);
    if (D_800B7534.weapon == 9) {
        if (work->glint.vx > 0) {
            ot = chanl_channels[1].ot[gv_buffer];
            addPrim(ot, &work->veil->tile[gv_buffer]);
            addPrim(ot, &work->veil->mode[gv_buffer]);
        }
        setRGB0(&work->veil->tile[gv_buffer], work->glint.vx, work->glint.vy, work->glint.vz);
        work->glint.vx -= work->glint.vx / 8;
        work->glint.vy -= work->glint.vy / 8;
        work->glint.vz -= work->glint.vz / 8;
        if (work->glint.vx > 0 && work->glint.vx < 32) {
            work->glint.vx--;
        }
        if (work->glint.vy > 0 && work->glint.vy < 32) {
            work->glint.vy--;
        }
        if (work->glint.vz > 0 && work->glint.vz < 32) {
            work->glint.vz--;
        }
    } else {
        work->glint = zero_vector;
    }
    if (D_800B7534.weapon == 4) {
        pos.vx = 0;
        pos.vy = -10000;
        pos.vz = 0;
        body->class |= 0x200;
        body2->class |= 0x200;
        GM_MoveTarget(body, &pos);
        GM_MoveTarget(body2, &pos);
    } else {
        body->class &= ~0x200;
        body2->class &= ~0x200;
        pos.vx = work->obj.head.objs->parts[0].world.t[0];
        pos.vy = work->obj.head.objs->parts[0].world.t[1] + work->body_offset.vy;
        pos.vz = work->obj.head.objs->parts[0].world.t[2];
        GM_MoveTarget(body, &pos);
        pos.vy = work->obj.head.objs->parts[0].world.t[1] + work->body2_offset.vy;
        GM_MoveTarget(body2, &pos);
    }
    body->center.vx = work->body_offset.vx + m1.t[0];
    body->center.vy = work->body_offset.vy + m1.t[1];
    body->center.vz = work->body_offset.vz + m1.t[2];
    body2->center.vx = work->body2_offset.vx + m2.t[0];
    body2->center.vy = work->body2_offset.vy + m2.t[1];
    body2->center.vz = work->body2_offset.vz + m2.t[2];
    if ((((body->damaged & 4) || (body2->damaged & 4)) && work->f748 == 0 && work->fA54 == 0) ||
        (work->no_lives == 1 && work->fA6C == 0)) {
        work->fA6C = 1;
        work->fA2C = 60;
        work->laser_on = 0;
        if (body->damaged & 4) {
            wolfthnk_blood(work, 6, 2);
        } else {
            wolfthnk_blood(work, 14, 2);
        }
        wolf2_clear(work->adjust, 16);
        work->f748 = 1;
        work->lives--;
        work->life -= work->hit_damage;
        switch (work->mode) {
        case 0:
        case 2:
        case 6:
        case 10:
        case 16:
            if (work->lives <= 0) {
                if (!gamed_over_state) {
                    stagesnd_set_music(0x1000001);
                }
                work->mode = 13;
                work->dot->flags |= 0x100;
                work->laser->flags |= 0x100;
                if (!work->no_lives) {
                    sound_play_with(0, 31, 130);
                }
            } else {
                work->mode = 12;
                if (rand_below(2)) {
                    sound_play_with(0, 31, 128);
                } else {
                    sound_play_with(0, 31, 129);
                }
            }
            break;
        default:
            if (work->lives <= 0) {
                if (!gamed_over_state) {
                    stagesnd_set_music(0x1000001);
                }
                work->mode = 9;
                work->dot->flags |= 0x100;
                work->laser->flags |= 0x100;
                if (!work->no_lives) {
                    sound_play_with(0, 31, 130);
                }
            } else {
                if (rand_below(2)) {
                    sound_play_with(0, 31, 128);
                } else {
                    sound_play_with(0, 31, 129);
                }
                work->mode = 8;
            }
            break;
        }
        if (work->lives <= 0 && work->kind != 0) {
            GM_FreeObject(&work->obj.head);
            GM_FreeObject(&work->rifle.head);
            GM_InitObject(&work->obj, name_code((unsigned char *)"snp_ded0"), 557,
                          name_code((unsigned char *)"sniper"));
            GM_ConfigObjectJoint(&work->obj.head);
            GM_ConfigMotionControl(&work->obj.head, &work->m, name_code((unsigned char *)"sniper"), work->joints, 0,
                                   &work->ctrl, work->rots);
            GM_ConfigObjectLight(&work->obj.head, work->light);
            GM_InitObject(&work->rifle, name_code((unsigned char *)"rifle"), 109, 0);
            GM_ConfigObjectLight(&work->rifle.head, work->light);
            GM_ConfigObjectRoot(&work->rifle.head, &work->obj.head, 4);
            work->rifle.head.objs->flags |= 0x80;
        }
    }
    wolfthnk_clear_hits(work);
    work->f6F0--;
    work->f6F8++;
    if (work->fA2C > 0) {
        work->fA2C--;
    }
}

// Her start: with her place given only her extra turns and actions 9 then 11; else her counters cleared, mode 18,
// and her place a random point of the route, less 1000 on z.
void wolfthnk_init(wolf2_work *work)
{
    if (work->placed == 1) {
        GM_ConfigMotionAdjust(&work->obj.head, work->adjust);
        wolf2_clear(work->adjust, 16);
        wolfthnk_action(work, 9, 11);
        return;
    }
    work->f6EC = 30;
    work->action = 26;
    work->stage = 0;
    work->f9A8 = 0;
    work->f6F8 = 0;
    work->f6F4 = 0;
    work->scoped = 0;
    work->glint_time = 0;
    work->f6E4 = 0;
    work->f748 = 0;
    work->f71C = 0;
    work->placed = 0;
    work->points[33] = zero_vector;
    work->f718 = 0;
    work->f9EC = 0;
    work->f9F4 = 0;
    work->laser_on = 0;
    work->fA08 = 0;
    work->fA04 = 0;
    work->f9CC = 0;
    work->bar_state = 0;
    work->glint = zero_vector;
    work->body_offset = zero_vector;
    work->body2_offset = zero_vector;
    work->cut = 0;
    work->fA2C = 0;
    work->cinema = 0;
    work->full_frames = 0;
    work->fA54 = 0;
    work->mode = 18;
    GM_ConfigMotionAdjust(&work->obj.head, work->adjust);
    wolf2_clear(work->adjust, 16);
    wolfthnk_set_action(work, 0);
    work->f9A4 = 0;
    work->point = rand_below(4096) % work->n_points;
    work->next_point = work->point + 1;
    if (work->next_point >= work->n_points) {
        work->next_point = work->point - 1;
    }
    work->ctrl.pos = work->points[work->point];
    work->fA70 = 0;
    work->ctrl.pos.vz -= 1000;
}

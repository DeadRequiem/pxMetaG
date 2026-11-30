// Helpers the player's states share: its status and flag bits, its actions, the first-person view, weapons and
// items put away, life, the attack and weapon hits, the buttons that start the next state, and the messages it
// takes. The name is ours; the file goes on to snake_do_events (event.c's assertion).
#include "sdk.h"
#include "actor.h"
#include "control.h"
#include "object.h"
#include "gamed.h"
#include "gcl.h"
#include "geom.h"
#include "floor.h"
#include "line.h"
#include "util.h"
#include "approach.h"
#include "matrix.h"
#include "camera.h"
#include "motion.h"
#include "target.h"
#include "message.h"
#include "sd.h"
#include "sound.h"
#include "strctrl.h"
#include "pad.h"
#include "snake.h"
#include "bakudan.h"
#include "blood.h"

extern SVECTOR zero_vector;             // its file is not known (docs/open-items.md)
extern int GM_GameStatus;               // gamed.c's
extern int gamed_alert_phase;
extern int gamed_over_state;
extern int player_shadow_off;
extern int snake_unarmed_actions;                  // the weapons' action tables (seven lists each)
extern snake_view snake_view_start;
extern SVECTOR snake_wall_c4_from[2];
extern void *snake_stance_states[];
extern unsigned short weapon_kinds[];     // each weapon's kind bits ([-1]: none)
extern unsigned short item_kinds[];     // each item's kind bits ([-1]: none)

void gamed_game_over(void);
void snake_hit_clear(target *t);
void camera_trap_clear(void);
int GM_ConfigMotionAdjust(gm_object *obj, SVECTOR *adjust);

int snake_low_ceiling_at(int y, hzd_handler *hzd, SVECTOR *pos, int limit);
int snake_floor_slope(snake_work *work, int d);
void snake_view_reset(snake_work *work);
void snake_first_person_off(snake_work *work);
int snake_action_done(snake_work *work, int n);
void snake_release_held(snake_work *work, int bits);
void snake_target_on(snake_work *work);
int snake_line_ahead(snake_work *work, SVECTOR from, int z, int flags, int mask);

// Action numbers by stance, one list for each weapon's kind; snake_unarmed_actions's entries point at them.
unsigned char snake_poses_unarmed[8] = {2, 6, 16, 22, 26, 129, 88, 89};
unsigned char snake_poses_socom[8] = {0, 0, 15, 22, 25, 31, 40, 41};
unsigned char snake_poses_famas[8] = {1, 5, 15, 22, 25, 31, 40, 41};
unsigned char snake_poses_grenade[8] = {3, 3, 16, 22, 26, 129, 88, 89};
unsigned char snake_poses_c4[8] = {90, 90, 16, 22, 43, 53, 88, 89};
unsigned char snake_poses_nikita[8] = {76, 76, 78, 85, 25, 87, 40, 41};
unsigned char snake_poses_claymore[8] = {95, 95, 99, 100, 26, 102, 88, 89};
unsigned char snake_lying_actions[4] = {20, 21, 84, 0};
int snake_crawlspace_view = 980;
SVECTOR snake_place_point = {150, 0, 50, 0};
SVECTOR snake_bleed_move = {0, 0, 100, 0};
SVECTOR snake_bleed_turn = {-1024, 0, 0, 0};

snake_work *snake_actor;
int snake_pad_dir;                         // an angle to turn to, < 0 none
int snake_wall_dir;
unsigned char *snake_wall_code;
hzd_floor *snake_floor_hits;                  // the floor under the player
int snake_wall_press;
int snake_slide_dir;
int snake_place_rec;
unsigned char snake_names_used[64];           // slots in use (1); snake_name_take takes one, snake_name_free frees it

// Sets the state run each frame, from its first frame.
void snake_set_state(snake_work *work, void *handler)
{
    work->state = handler;
    work->state_time = 0;
    work->fA36 = 0;
    work->fA34 = 0;
    work->ctrl.turn.vx = (gamed_flags & 0x40) ? work->fA26 : 0;
    work->ctrl.turn.vz = 0;
}

// Starts an action unless it runs already.
void snake_set_action(snake_work *work, int action, int b)
{
    if (work->body.head.action != action) {
        GM_ConfigObjectAction(&work->body.head, action, 0, b);
    }
}

// Starts an overriding action unless it runs already.
void snake_set_override(snake_work *work, int action, int b, int mask)
{
    if (work->body.head.override != action) {
        GM_ConfigObjectOverride(&work->body.head, action, 0, b, mask);
    }
}

// The player's status bits (gamed_flags).
int snake_status_test(int bits)
{
    return (gamed_flags & bits) != 0;
}

void snake_status_set(int bits)
{
    gamed_flags |= bits;
}

void snake_status_clear(int bits)
{
    gamed_flags &= ~bits;
}

void snake_flags_set(snake_work *work, int bits)
{
    work->flags |= bits;
}

void snake_flags_clear(snake_work *work, int bits)
{
    work->flags &= ~bits;
}

int snake_flags_test(snake_work *work, int bits)
{
    return (work->flags & bits) != 0;
}

// With no life left or the game ending (gamed_over_state): no trap checks, and the status and flag bits that stop it.
void snake_stop_when_dead(snake_work *work)
{
    if (var_link[11] == 0 || gamed_over_state != 0) {
        work->ctrl.skip |= 2;
        snake_status_set(0x20008000);
        snake_flags_set(work, 0x400000);
        GM_GameStatus |= 0x10080000;
        if (gamed_over_state != -2) {
            snake_flags_set(work, 48);
        }
    }
}

// Lets go of what an attack holds.
void snake_release_held(snake_work *work, int bits)
{
    if (work->f8E4) {
        work->f8E4->damaged &= ~bits;
        work->f8E4 = 0;
        work->fA50 = 0;
        work->body_target->size.vx = 300;
    }
}

// Which of four sides angle b lies on from angle a (1 to 4), 0 when b < 0.
int snake_angle_side(int a, int b)
{
    int d;

    if (b < 0) {
        return 0;
    }
    d = (b - a) & 0xFFF;
    if (d < 2048) {
        if (d < 256) {
            return 1;
        }
        if (d > 1280) {
            return 3;
        }
        return 4;
    }
    if (d > 3840) {
        return 1;
    }
    if (d < 2816) {
        return 3;
    }
    return 2;
}

// Keeps angle a within 1024 of snake_wall_dir, when that is set and its flag byte allows.
int snake_away_from_wall(snake_work *work, int a)
{
    int d;

    if (snake_wall_dir >= 0 && !(*snake_wall_code & 0x40)) {
        d = (a - snake_wall_dir) & 0xFFF;
        if (d < 1024) {
            a = snake_wall_dir + 1024;
        }
        if (d >= 3073) {
            a = snake_wall_dir - 1024;
        }
    }
    return a;
}

// From from[0] to from[1]: -1 when nothing is in the way, else how far the hit is (from[0] then holds the step to it).
int snake_line_dist(SVECTOR *from, hzd_handler *hzd, int flags, int mask)
{
    if (line_test(hzd, from, from + 1, flags, mask) == 0) {
        return -1;
    }
    line_hit_point(from + 1);
    vec_sub(from + 1, from, from);
    return vec_length(from);
}

// The floor's and the ceiling's heights at pos (-32767 and 32767 when there is none).
void snake_floor_heights(hzd_handler *hzd, SVECTOR *pos, int *heights)
{
    int f;

    f = floor_find(hzd, pos, 3);
    floor_hit_heights(heights);
    if (!(f & 1)) {
        heights[0] = -32767;
    }
    if (!(f & 2)) {
        heights[1] = 32767;
    }
}

// Whether a floor or ceiling is near snake_place_point from part 4, turned as the player (1, snake_place_rec its
// record) or not (2).
// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
int snake_can_place(snake_work *work, int mask)
{
    SVECTOR pos;
    int heights[2];
    hzd_floor *recs[2];
    int k;

    pos.vx = work->body.head.objs->parts[4].world.t[0];
    pos.vy = work->body.head.objs->parts[4].world.t[1];
    pos.vz = work->body.head.objs->parts[4].world.t[2];
    k = -1;
    geom_place(&pos, &work->ctrl.rot);
    geom_transform(&snake_place_point, &pos, 1);
    snake_floor_heights(work->ctrl.map->hzd, &pos, heights);
    if (floor_hit_flags() & mask) {
        return 2;
    }
    floor_hit_recs(recs);
    if (pos.vy - heights[0] < 350) {
        k = 0;
    } else if (heights[1] - pos.vy < 125) {
        k = 1;
    }
    if (k >= 0) {
        if (recs[k] == 0) {
            snake_place_rec = 0;
        } else {
            snake_place_rec = (int)recs[k] & 0x7FFFFFFF;
        }
        return 1;
    }
    return 2;
}

// A point y ahead, held back by what is in the way; whether its ceiling is lower than limit above it.
int snake_low_ceiling_at(int y, hzd_handler *hzd, SVECTOR *pos, int limit)
{
    int heights[2];
    SVECTOR v[2];
    MATRIX m;

    pos->vz = y;
    pos->vy = 0;
    pos->vx = 0;
    geom_transform(pos, pos, 1);
    ReadRotMatrix(&m);
    v[0].vx = m.t[0];
    v[0].vy = m.t[1];
    v[0].vz = m.t[2];
    v[1] = *pos;
    if (snake_line_dist(v, hzd, 12, 1) >= 0) {
        *pos = v[1];
    }
    snake_floor_heights(hzd, pos, heights);
    return heights[1] - pos->vy < limit;
}

// Whether the points y1 ahead and y2 behind (and halfway) have low ceilings: 1 blocked.
int snake_no_room(snake_work *work, int check, int y1, int y2, int limit)
{
    SVECTOR v[2];
    control *c;
    int hit;

    hit = 0;
    c = &work->ctrl;
    if (snake_low_ceiling_at(y1, work->ctrl.map->hzd, &v[0], limit)) {
        return 1;
    }
    if (check == 0) {
        return 0;
    }
    if (snake_low_ceiling_at(y2, work->ctrl.map->hzd, &v[1], limit)) {
        if (snake_floor_hits == 0 || snake_floor_hits->box.h0 == 2) {
            return 1;
        }
        if (snake_line_dist(v, work->ctrl.map->hzd, 3, 1) < 0) {
            return 1;
        }
        hit = 1;
    }
    if (hit == 0 && snake_low_ceiling_at((y1 + y2) / 2, c->map->hzd, &v[0], limit)) {
        return 1;
    }
    return 0;
}

// The floor's slope d ahead, as an angle.
int snake_floor_slope(snake_work *work, int d)
{
    SVECTOR v;
    SVECTOR w;
    int h;
    int a;

    v.vy = 0;
    v.vx = 0;
    v.vz = d;
    geom_transform(&v, &v, 1);
    h = floor_height_at(&v, snake_floor_hits) - work->ctrl.floor;
    w.vx = h;
    w.vz = SquareRoot0(d * d - h * h);
    a = -vec_dir(&w);
    if (a < -2048) {
        a += 4096;
    }
    return a;
}

// Tilts the body towards the floor's slope (adjust 1, 4 and 9).
void snake_tilt_to_slope(snake_work *work)
{
    int a;

    if (snake_floor_hits) {
        a = snake_floor_slope(work, 500) / 2;
    } else {
        a = 0;
    }
    work->adjust[1].vx = approach_half(work->adjust[1].vx, a);
    work->adjust[4].vx = approach_half(work->adjust[4].vx, -a);
    work->adjust[9].vx = approach_half(work->adjust[9].vx, -a);
}

// Leans towards an angle, 128 at most.
void snake_lean_turn(snake_work *work, int angle)
{
    int d;

    d = angle_diff_signed(angle, work->ctrl.rot.vy);
    if (d > 128) {
        d = 128;
    } else if (d < -128) {
        d = -128;
    }
    work->ctrl.turn.vz = d;
}

// An action number of the weapon's first list, by stance (0 to 2).
int snake_stance_action(snake_work *work, int n)
{
    if (n == 0) {
        return work->actions[0][0];
    }
    if (n == 1) {
        return work->actions[0][2];
    }
    if (n == 2) {
        return work->actions[0][3];
    }
    return -1;
}

void snake_view_reset(snake_work *work)
{
    work->view = snake_view_start;
}

// Into the first-person view (camera mode 1).
void snake_first_person_on(snake_work *work)
{
    if (camera_cam.mode == 0) {
        if (work->pad->dir == -1) {
            work->fA1C = -6;
        } else {
            work->fA1C = -3;
        }
    }
    camera_cam.mode = 1;
    work->fA52 = 0;
    snake_status_set(0x8001);
    sd_set_cli(0x01FFFF20, 0);
}

// Out of the first-person view.
void snake_first_person_off(snake_work *work)
{
    if (camera_cam.mode == 1) {
        work->fA1C = 6;
    }
    camera_cam.mode = 0;
    work->fA52 = 0;
    snake_status_clear(9);
    snake_flags_clear(work, 0x8000);
    if (!snake_status_test(2)) {
        sd_set_cli(0x01FFFF21, 0);
    }
}

void snake_crawlspace_on(snake_work *work)
{
    snake_flags_set(work, 2048);
    work->fA24 = 460;
    camera_cam.mode = 1;
    work->fA1C = -6;
    work->view.s[2] = 320;
    work->view.s[4] = snake_crawlspace_view;
    work->view.s[6] = snake_crawlspace_view;
    sd_set_cli(0x01FFFF20, 0);
}

void snake_crawlspace_off(snake_work *work)
{
    snake_flags_clear(work, 2048);
    work->fA24 = 450;
    camera_cam.mode = 0;
    work->fA1C = 6;
    snake_view_reset(work);
    sd_set_cli(0x01FFFF21, 0);
}

// Shows the body when leaving the first-person view, hides it when entering, once fA1C counts to 0.
void snake_view_body(snake_work *work)
{
    short t;

    t = work->fA1C;
    if (t == 0) {
        return;
    }
    if (t > 0) {
        if (camera_cam.mode == 0 && (work->fA1C = t - 1) == 0) {
            work->body.head.objs->flags &= ~0x80;
            if (!snake_status_test(4)) {
                snake_status_clear(0x8000);
            }
        }
    } else if (camera_cam.mode != 0 && (work->fA1C = t + 1) == 0) {
        work->body.head.objs->flags |= 0x80;
    }
}

// The view's pitch from the head's matrix (camera_subject).
void snake_view_from_head(snake_work *work)
{
    MATRIX m;
    MATRIX n;
    SVECTOR r;
    MATRIX *p;

    p = &work->body.head.objs->parts[6].world;
    ReadRotMatrix(&m);
    matrix_transpose(&m, &n);
    MulMatrix0(&n, p, &n);
    matrix_angles_zyx(&n, &r);
    SetRotMatrix(&m);
    camera_subject.rot2.vx = r.vx / 16 * 16;
}

// Turns towards snake_pad_dir, 64 a frame.
void snake_turn_to_pad(snake_work *work)
{
    int r;

    if (snake_pad_dir >= 0) {
        r = work->ctrl.turn.vy;
        if (angle_diff_signed(r, snake_pad_dir) != 0) {
            work->ctrl.turn.vy = approach_step(angle_near_to(r, snake_pad_dir), snake_pad_dir, 64);
        }
    }
}

// Turns towards snake_pad_dir with the turning actions, and stops them there.
void snake_turn_in_place(snake_work *work)
{
    int r;
    int d;

    r = work->ctrl.turn.vy;
    d = angle_diff_signed(r, snake_pad_dir);
    if (d == 0) {
        snake_status_clear(16);
        snake_set_action(work, work->actions[0][1], 4);
        return;
    }
    snake_set_action(work, (d < 0) ? work->actions[1][8] : work->actions[1][9], 4);
    work->ctrl.turn.vy = approach_step(angle_near_to(r, snake_pad_dir), snake_pad_dir, 64);
}

// The action of motion slot n (1 the first) when it is on its last frame, else -1.
int snake_action_done(snake_work *work, int n)
{
    motion_slot *s;
    int a;

    if (n == 1) {
        s = &work->m.a;
    } else {
        s = &work->m.b;
    }
    if (n == 1) {
        a = work->body.head.action;
    } else {
        a = work->body.head.override;
    }
    if (s->left + s->frame == 1) {
        return a;
    }
    return -1;
}

// The parts the action leaves to the overriding one.
void snake_set_mask(snake_work *work, int mask)
{
    if (mask != work->m.a.mask) {
        work->m.b.mask = ~mask;
        work->m.a.mask = mask;
        if (mask == 0xFFFF && snake_action_done(work, 2) >= 0) {
            work->m.blend = 4;
            work->m.b.repeat = 2;
        }
    }
}

void snake_bleed(snake_work *work, int n)
{
    MATRIX m;
    int k;

    geom_set_matrix(&work->body.head.objs->parts[6].world);
    geom_move(&snake_bleed_move);
    geom_turn(&snake_bleed_turn);
    ReadRotMatrix(&m);
    k = -1;
    switch (n) {
    case 3:
        k = 0;
        break;
    case 1:
    case 4:
        k = 1;
        break;
    case 2:
        k = 2;
        break;
    }
    if (k >= 0) {
        blood_new(&m, k);
    }
}

// Puts the weapon away (var_link[14] -1).
void snake_weapon_clear(snake_work *work)
{
    work->weapon = -1;
    var_link[14] = -1;
    if (work->weapon_actor) {
        GV_DestroyActorQuick(work->weapon_actor);
    }
    work->weapon_actor = 0;
    work->weapon_kind = weapon_kinds[-1];
    work->actions = (unsigned char **)&snake_unarmed_actions;
    work->f914 = 0;
    work->f908 = snake_state_unarmed;
    work->f90C = 0;
    work->f922 = 0;
    work->f920 = 0;
    if (snake_status_test(2)) {
        work->fA52 = 0;
        snake_status_clear(0x8009);
    } else {
        snake_first_person_off(work);
    }
}

// Puts the item away (var_link[15] -1).
void snake_item_clear(snake_work *work)
{
    if (work->item_actor) {
        GV_DestroyActorQuick(work->item_actor);
    }
    work->item_actor = 0;
    work->item = -1;
    var_link[15] = -1;
    work->item_kind = item_kinds[-1];
    if (snake_status_test(2)) {
        work->fA52 = 0;
        snake_status_clear(0x8009);
    } else {
        snake_first_person_off(work);
    }
    snake_status_clear(0x401000);
}

// Its body's target no longer reached by attacks, weapons, lines and life taking.
void snake_target_off(snake_work *work, int b)
{
    snake_status_set(0x800000);
    work->fA20 = b;
    work->body_target->class &= 0xFF69;
}

// Its body's target reached again.
void snake_target_on(snake_work *work)
{
    snake_status_clear(0x800000);
    snake_flags_clear(work, 1);
    work->body_target->class |= 0x9E;
}

void snake_script_begin(snake_work *work)
{
    if (snake_status_test(2)) {
        work->fA52 = 0;
        snake_status_clear(0x8009);
    } else {
        snake_first_person_off(work);
    }
    snake_target_on(work);
    work->fA20 = 0;
    snake_release_held(work, 2);
    GM_ConfigMotionAdjust(&work->body.head, 0);
    snake_flags_clear(work, 256);
    work->f9BC = 0;
    snake_set_override(work, 0, 4, 0);
    work->f928->flags |= 0x100;
    camera_trap_clear();
    gamed_flags &= 0x14003066;
    if (work->weapon_kind & 0x200) {
        snake_status_set(1);
    }
    work->fA24 = 450;
    work->flags &= 0x18080000;
    work->ctrl.skip &= ~8;
}

void snake_cancel(snake_work *work)
{
    int i;

    snake_status_clear(0x20810);
    GM_ConfigMotionAdjust(&work->body.head, 0);
    for (i = 0; i < 16; i++) {
        work->adjust[i] = zero_vector;
    }
    snake_set_override(work, 0, 4, 0);
    snake_release_held(work, 2);
    snake_flags_clear(work, 0x2000006);
    work->f928->flags |= 0x100;
    if (!snake_status_test(0x10000)) {
        work->fA24 = 450;
        camera_trap_clear();
    }
}

// snake_line_dist from a point to z ahead (by the turn), -1 also when the hit is beyond z.
// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
int snake_line_ahead(snake_work *work, SVECTOR from, int z, int flags, int mask)
{
    MATRIX m;
    SVECTOR v[2];
    SVECTOR off;
    int d;

    v[0] = from;
    off.vy = 0;
    off.vx = 0;
    off.vz = z;
    ReadRotMatrix(&m);
    geom_place(&from, &work->ctrl.turn);
    geom_transform(&off, &v[1], 1);
    geom_set_matrix(&m);
    d = snake_line_dist(v, work->ctrl.map->hzd, flags, mask);
    if (z < 0) {
        z = -z;
    }
    if (z < d) {
        return -1;
    }
    return d;
}

// Whether something is in the way of a line z ahead from a point near it (dy > 0: that high above the floor).
int snake_blocked_ahead(snake_work *work, SVECTOR *off, int z, int flags, int mask, int dy)
{
    SVECTOR p;

    geom_place(&work->ctrl.pos, &work->ctrl.rot);
    geom_transform(off, &p, 1);
    if (dy > 0) {
        p.vy = work->ctrl.floor + dy;
    }
    return snake_line_ahead(work, p, z, flags, mask) >= 0;
}

// The life after this frame's damage: halved with item 8 on a hit of kind 1; with none left, a ration (item 13) brings
// it back.
void snake_update_life(snake_work *work)
{
    target *t;
    int life;
    int v;
    int cap;
    int item;

    if (snake_flags_test(work, 0x400000)) {
        return;
    }
    if (snake_flags_test(work, 0x1000000) && var_link[11] == work->body_target->life) {
        return;
    }
    if (work->item == 8 && work->body_target->hit_kind == 1) {
        work->body_target->taken /= 2;
        work->body_target->life += work->body_target->taken;
        work->body_target->taken = 0;
    }
    t = work->body_target;
    life = t->life + var_link[11] - work->life;
    if (life > var_link[12]) {
        life = var_link[12];
    }
    if (life < 0) {
        life = 0;
    }
    if (t->f44 != 10) {
        item = work->item;
        v = life;
        if (life == 0 && gamed_over_state == 0 && item == 13 && var_link[50] > 0 && var_link[69] == 0) {
            cap = 384;
            if (var_link[1] != 0) {
                cap = 256;
            }
            v = var_link[12];
            if (v > cap) {
                v = cap;
            }
            if (--var_link[50] == 0) {
                var_link[15] = -1;
            }
            var_link[86]++;
            sound_play_with(0, 63, 12);
        }
        life = v;
    } else {
        life = 0;
    }
    var_link[11] = work->life = work->body_target->life = life;
    snake_flags_set(work, 0x1000000);
}

// Game over: tells the script (a message to its own name, 2042).
void snake_game_over(snake_work *work, int b)
{
    message m;

    if (gamed_over_state == -1 || gamed_over_state == 0) {
        m.address = name_code((unsigned char *)"\xA5\xB9\xA5\xCD\xA1\xBC\xA5\xAF");
        m.n = 6;
        m.data[0] = 0xBE0A;
        m.data[2] = 0xFFFF;
        m.data[3] = 0xFFFF;
        m.data[4] = 2;
        m.data[1] = b;
        m.data[5] = 2042;
        work->messages[work->n_messages] = m;
        gamed_over_state = 0;
        work->n_messages++;
        gamed_game_over();
        GM_GameStatus |= 0x10000000;
        snake_flags_set(work, 0x80000);
        if (work->fA6C >= 0) {
            GCL_ForceExecProc(work->fA6C, 0);
        }
        if (snake_status_test(4096)) {
            snake_item_clear(work);
        }
    }
}

// No life left, or the game ending.
int snake_is_dead(void)
{
    if (var_link[11] == 0 || gamed_over_state != 0) {
        return 1;
    }
    return 0;
}

int snake_current_item(void)
{
    return snake_actor->item;
}

// A ration in hand, and some left.
int snake_ration_ready(void)
{
    if (snake_actor->item == 13 && var_link[50] > 0 && var_link[69] == 0) {
        return 1;
    }
    return 0;
}

hzd_floor **snake_floor_recs(void)
{
    return &snake_floor_hits;
}

int snake_name_take(void)
{
    int i;

    for (i = 1; i < 64; i++) {
        if (snake_names_used[i] == 0) {
            snake_names_used[i] = 1;
            return i;
        }
    }
    return 0;
}

void snake_name_free(int i)
{
    snake_names_used[i] = 0;
}

// Swaps up and down with the option bit 0x1000 (var_link[2]).
void snake_invert_pad(unsigned short *p)
{
    int bits;

    if ((var_link[2] & 0x1000) && !(GM_GameStatus & 0x40000000)) {
        bits = *p & 0x5000;
        *p &= 0xAFFF;
        if (bits & 0x1000) {
            *p |= 0x4000;
        }
        if (bits & 0x4000) {
            *p |= 0x1000;
        }
    }
}

// Turns a byte over with the same option.
void snake_invert_stick(unsigned char *p)
{
    if ((var_link[2] & 0x1000) && !(GM_GameStatus & 0x40000000)) {
        *p = ~*p;
    }
}

// A weapon's hit at h (kind kind): 0 when a wall is in the way, else target_damage's.
int snake_punch_hit(snake_work *work, snake_hit *h, int kind)
{
    SVECTOR v;
    SVECTOR p[2];
    target *t;

    t = &work->hit;
    target_set(t, 4, 1, &h->size);
    geom_rotate(&h->dir, &v, 1);
    target_set_weapon(t, 3, kind, h->f18, h->f1C, &v);
    geom_transform(&h->pos, &v, 1);
    p[0].vx = work->body.head.objs->parts[5].world.t[0];
    p[0].vy = work->body.head.objs->parts[5].world.t[1];
    p[0].vz = work->body.head.objs->parts[5].world.t[2];
    p[1] = v;
    if (snake_line_dist(p, work->ctrl.map->hzd, 15, 1) >= 0) {
        return 0;
    }
    GM_MoveTarget(t, &v);
    return target_damage(t);
}

// An attack at h: 1 when it reached a target with nothing in the way (held in f8E4).
// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
int snake_reach_target(snake_work *work, snake_hit *h)
{
    SVECTOR v;
    SVECTOR p[2];
    target *t;
    int class;

    class = 2;
    if (h->f18 == 64) {
        class = 64;
    }
    t = &work->hit;
    target_set(t, class, 1, &h->size);
    target_set_attack(t, h->f18, h->f1C, &work->f8F0, &work->f8F8);
    geom_transform(&h->pos, &v, 1);
    GM_MoveTarget(t, &v);
    work->f8E4 = 0;
    if (class == 2) {
        t = target_hit_class2(t);
    } else {
        t = target_hit_class40(t);
    }
    if (t == 0) {
        return 0;
    }
    if (t->class & 0x20) {
        t->damaged &= ~class;
        t->f2A += h->f1C;
        return 0;
    }
    p[0] = work->ctrl.pos;
    p[1] = t->center;
    if (snake_line_dist(p, work->ctrl.map->hzd, 15, 1) < 0) {
        work->f8E4 = t;
        return 1;
    }
    t->f2A += h->f1C;
    t->damaged &= ~class;
    return 0;
}

// Whether it stands free: no status bars it, the game goes on, and it is in one of six states.
int snake_is_idle(snake_work *work)
{
    void *h;

    if (GM_GameStatus & 0xD0000000) {
        return 0;
    }
    if (gamed_alert_phase == 3) {
        return 0;
    }
    if (snake_status_test(0x20001304)) {
        return 0;
    }
    if (snake_flags_test(work, 256)) {
        return 0;
    }
    if (var_link[11] == 0) {
        return 0;
    }
    if (gamed_over_state != 0) {
        return 0;
    }
    if (strctrl_status() != -1) {
        return 0;
    }
    if (work->body.head.override != 0) {
        return 0;
    }
    h = work->state;
    if (h == snake_state_stand || h == snake_state_crouch || h == snake_state_lie || h == snake_state_wall_stand
        || h == snake_state_wall_crouch || h == snake_state_crawlspace_lie) {
        return 1;
    }
    return 0;
}

// The weapon's button (square, or its press for some kinds): the weapon's state.
int snake_weapon_button(snake_work *work)
{
    int kind;
    int press;
    int b;
    void *h;

    kind = work->weapon_kind;
    press = work->pad->press;
    b = (kind & 0x100) ? press : work->pad->status;
    if (b & 0x80) {
        work->f90C = 0;
        if (kind & 0x10) {
            snake_set_state(work, work->f908);
            snake_flags_set(work, 4);
            snake_status_clear(16);
            return 1;
        }
        if (kind & 8) {
            snake_set_state(work, snake_status_test(16) ? snake_state_aim_walk : snake_state_aim);
            snake_status_set(0x600000);
        } else {
            h = snake_state_aim;
            if ((b & 0x40) && work->pad->dir >= 0) {
                h = snake_state_aim_walk;
            }
            snake_set_state(work, h);
        }
        snake_status_set(2048);
        return 1;
    }
    if ((press & 0x20) && (work->actions[4][2] ^ 0x88) != 0) {
        snake_set_state(work, snake_state_punch);
        snake_flags_set(work, 4);
        return 1;
    }
    return 0;
}

void snake_wall_knock_button(snake_work *work, int n)
{
    if (n < 8) {
        return;
    }
    if (work->weapon == 6 && !snake_status_test(16)) {
        return;
    }
    if (work->pad->press & 0x20) {
        snake_flags_set(work, 256);
        work->f9BC = snake_unique_knock;
        work->f9C0 = 0;
    }
}

void snake_wall_c4_button(snake_work *work, int n)
{
    if (work->weapon != 6) {
        return;
    }
    if (!snake_status_test(16)) {
        work->ctrl.turn.vy = snake_slide_dir;
    }
    if (n < 8) {
        return;
    }
    if (!(work->pad->press & 0x80)) {
        return;
    }
    if (work->f9BC == snake_unique_c4_wall) {
        return;
    }
    if (*work->f914 != 0 && bakudan_count < 16
        && snake_blocked_ahead(work, work->fA22 ? &snake_wall_c4_from[1] : &snake_wall_c4_from[0], 300, 12, 81,
                               -1) > 0) {
        snake_flags_set(work, 256);
        work->f9BC = snake_unique_c4_wall;
        work->f9C0 = 0;
        return;
    }
    sound_play_with(0, 63, 35);
}

// Cross gets up from lying where there is room above.
int snake_get_up_button(snake_work *work)
{
    if (work->pad->press & 0x40) {
        if (snake_no_room(work, 1, 0, -622, 1500)) {
            return 0;
        }
        work->fA24 = 450;
        snake_status_clear(16);
        snake_set_state(work, snake_state_get_up);
        snake_set_action(work, work->actions[2][2], 4);
        work->ctrl.turn.vy = work->ctrl.rot.vy;
        return 1;
    }
    return 0;
}

// The first-person view inside a trap named 29650.
// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
void snake_crawlspace_check(snake_work *work)
{
    int was;
    unsigned short *p;
    int i;

    if (gamed_over_state != 0) {
        return;
    }
    if (var_link[11] == 0) {
        return;
    }
    was = snake_status_test(2);
    snake_status_clear(2);
    p = work->ctrl.event.list;
    for (i = work->ctrl.event.n; i > 0; i--, p++) {
        if (*p == 29650) {
            snake_status_set(2);
            break;
        }
    }
    if (!was) {
        if (!snake_status_test(2)) {
            return;
        }
        snake_crawlspace_on(work);
        player_shadow_off = 256;
    } else {
        if (snake_status_test(2)) {
            return;
        }
        snake_crawlspace_off(work);
        player_shadow_off = 0;
    }
    snake_flags_set(work, 4);
    work->ctrl.turn.vy = work->ctrl.rot.vy;
}

void snake_crawlspace_land(snake_work *work)
{
    SVECTOR d;

    snake_crawlspace_check(work);
    if (!snake_status_test(2)) {
        return;
    }
    work->ctrl.turn.vz = 0;
    work->ctrl.turn.vx = 0;
    work->ctrl.step.vz = 0;
    work->ctrl.step.vx = 0;
    work->body.head.objs->flags |= 0x80;
    snake_set_state(work, snake_state_crawlspace_lie);
    work->fA50 = 0;
    snake_target_off(work, 24);
    snake_flags_set(work, 1);
    snake_status_clear(0x400300);
    snake_flags_clear(work, 22);
    snake_set_action(work, work->actions[0][3], 0);
    d.vx = work->body.head.objs->parts[6].world.t[0] - work->body.head.objs->parts[0].world.t[0];
    d.vz = work->body.head.objs->parts[6].world.t[2] - work->body.head.objs->parts[0].world.t[2];
    work->ctrl.rot.vy = work->ctrl.turn.vy = vec_dir(&d);
    work->ctrl.skip &= ~8;
}

void snake_down_get_up(snake_work *work)
{
    SVECTOR d;
    int y1;
    int y2;

    if (work->fA50 == 1) {
        y1 = 2;
        y2 = -630;
    } else {
        y1 = 500;
        y2 = -18;
    }
    if (!snake_no_room(work, 1, y1, y2, 1500)) {
        snake_target_off(work, 0);
        snake_set_state(work, snake_state_down_rise);
        return;
    }
    work->fA50 = 0;
    snake_target_off(work, 24);
    snake_flags_set(work, 1);
    snake_status_clear(0x400300);
    snake_flags_clear(work, 22);
    work->body.head.objs->flags &= ~0x80;
    if (work->body.head.action == 69) {
        snake_set_action(work, work->actions[0][3], 4);
        d.vx = work->body.head.objs->parts[6].world.t[0] - work->body.head.objs->parts[0].world.t[0];
        d.vz = work->body.head.objs->parts[6].world.t[2] - work->body.head.objs->parts[0].world.t[2];
        work->ctrl.rot.vy = work->ctrl.turn.vy = vec_dir(&d);
        snake_set_state(work, snake_state_lie);
    } else {
        snake_status_set(0x400200);
        snake_target_off(work, 0);
        snake_flags_set(work, 4);
        snake_set_state(work, snake_state_turn_over);
    }
}

int snake_wall_leave(snake_work *work)
{
    if (snake_wall_press == 0 && work->fA34 == 0) {
        work->fA24 = 450;
        snake_status_clear(0x30010);
        snake_set_state(work, snake_stance_states[work->fA22]);
        snake_flags_clear(work, 256);
        work->f9BC = 0;
        snake_set_override(work, 0, 4, 0);
        camera_trap_clear();
        return 1;
    }
    return 0;
}

// Takes the messages to its name, newest first, eight at most.
void snake_take_messages(snake_work *work)
{
    message *m;
    message *dst;
    int n;
    int k;
    int code;

    if (snake_status_test(0x80000) && var_link[11] != 0 && gamed_over_state == 0 && !snake_status_test(4)) {
        snake_set_state(work, snake_state_bomb_discard);
        snake_target_off(work, 0);
        snake_hit_clear(work->body_target);
        snake_status_clear(0x80000);
        snake_status_set(4);
        snake_flags_set(work, 0x8000000);
    }
    if (snake_flags_test(work, 0x80000)) {
        return;
    }
    k = message_receive(work->ctrl.name, &m);
    if (k == 0) {
        return;
    }
    dst = &work->messages[work->n_messages];
    m = m + k - 1;
    for (n = k; n > 0; n--) {
        if (work->n_messages == 8) {
            return;
        }
        code = m->data[0];
        if (code == 0x937A || code == 28923 || code == 12856 || code == 0xBE0A) {
            if (!snake_status_test(4)) {
                snake_status_set(4);
            }
        }
        *dst++ = *m;
        work->n_messages++;
        m--;
    }
}

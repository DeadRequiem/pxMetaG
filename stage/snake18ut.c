// The player's helpers and first states in d18a and s18a (snake18.c's actor), an older form of snakeutil.c and of
// snakestate.c's start. A file of ours: the code between dollroute.c and unique.c has no file name.
#include "sdk.h"
#include "actor.h"
#include "pad.h"
#include "dg.h"
#include "control.h"
#include "object.h"
#include "motion.h"
#include "target.h"
#include "geom.h"
#include "matrix.h"
#include "camera.h"
#include "approach.h"
#include "floor.h"
#include "line.h"
#include "radius.h"
#include "sound.h"
#include "vibrate.h"
#include "blood.h"
#include "rmissile.h"
#include "gamed.h"
#include "gcl.h"
#include "util.h"
#include "snake18.h"

// A weapon's: the routine that makes its actor, and the press state it starts.
typedef struct {
    actor *(*init)(control *ctrl, gm_object_full *obj, int part, int *bits, int player);
    void *state;
} snake18ut_weapon_entry;

extern int GM_GameStatus;
extern int gamed_alert_phase;
extern short gamed_weapon_changed;
extern int bakudan_count;
extern SVECTOR zero_vector;
extern unsigned short weapon_kinds[];
extern unsigned short item_kinds[];
void camera_trap_check(hzd_handler *hzd, SVECTOR *pos);
void camera_trap_clear(void);
int GM_ConfigMotionAdjust(gm_object *obj, SVECTOR *adjust);
int GM_ConfigMotionControl(gm_object *obj, motion_ctrl *m, int name, motion_joint *a_joints, motion_joint *b_joints,
                           control *ctrl, SVECTOR *rots);
// In each stage's data:
extern snake_actions snake18_actions[]; // by weapon
extern void *snake18st_stance_states[]; // by stance
extern int snake18ut_crawlspace_view;   // 980
extern void *snake18ut_wall_states[];   // by stance
extern unsigned char snake18ut_vib_hit[]; // (127, 4)
extern unsigned char snake18ut_vib_hit_2[]; // (225, 1), (255, 2)
extern unsigned char snake18ut_vib_heavy[]; // (127, 6)
extern unsigned char snake18ut_vib_heavy_2[]; // (225, 1), (255, 4), (225, 2), (75, 8)
extern snake_view snake18ut_view_start; // 0, 500, 0, 320, 400, 320, 400, 32, 32, 0
extern SVECTOR snake18ut_bleed_move;    // 0, 0, 100
extern SVECTOR snake18ut_bleed_turn;    // -1024, 0, 0
extern unsigned char snake18ut_vib_a[]; // (1, 1): the small motor on
extern unsigned char snake18ut_vib_b[]; // (255, 1): the big motor at full
extern SVECTOR snake18ut_climb_point;   // (2500, 10000, 500)
extern snake18ut_weapon_entry snake18ut_weapon_table[]; // by weapon: its maker and press state
extern actor *(*snake18ut_item_makers[])(control *ctrl, gm_object_full *obj, int part); // by item
extern snake_hit snake18ut_reach_c4;    // at (0, 0, 300), 400 by 600 by 400; 64, 0
extern char snake18ut_area_0_text[];    // "climb area  0 \n", and so on
extern char snake18ut_area_4_text[];
extern char snake18ut_area_3_text[];
extern char snake18ut_area_2_text[];
extern char snake18ut_area_1_text[];
extern char snake18ut_area_7_text[];
extern char snake18ut_area_6_text[];
extern char snake18ut_area_5_text[];
extern char snake18ut_near_text[];      // " Err Err Err Liquid Near Err !! \n"
extern char snake18ut_pos_text[];       // "snake pos1 %d %d %d \n"
extern char snake18ut_height_text[];    // "work->height %d levels%d \n"
extern char snake18ut_kore5_text[];     // " kore5 \n "
extern message snake18ut_messages[4];   // the climb's acts (snake18ut_liquid_near)
extern SVECTOR *snake18ut_wall;         // towards it
extern unsigned char *snake18ut_wall_code; // the wall's code (in ctrl.wall_codes)
extern hzd_floor *snake18ut_floor_hits[2]; // the floor and the ceiling (floor_hit_recs)
extern hzd_rec *snake18ut_wall_rec;     // its record (ctrl.segs)
void snake18st_look_first(snake18_work *work, int time);
void snake18st_look_wall(snake18_work *work, int time);
void snake18st_punch(snake18_work *work, int time);
void snake18st_aim(snake18_work *work, int time);
void snake18st_aim_walk(snake18_work *work, int time);
void snake18st_knock(snake18_work *work, int time);
void snake18st_c4_wall(snake18_work *work, int time);
void snake18st_sneeze(snake18_work *work, int time);
void snake18st_sneeze_over(snake18_work *work, int time);
void snake18st_act(snake18_work *work, int time);
void snake18st_act_hit(snake18_work *work, int time);
void snake18st_down_hit(snake18_work *work, int time);
void snake18st_hit(snake18_work *work, int time);
void snake18st_hit_heavy(snake18_work *work, int time);
void snake18st_dead(snake18_work *work, int time);
void snake18st_crawlspace_lie(snake18_work *work, int time);
void snake18st_crawlspace_crawl(snake18_work *work, int time);
void snake18st_stance(snake18_work *work, int time);
void snake18st_box(snake18_work *work, int time);
void snake18st_weapon_fire(snake18_work *work, int time);
void snake18st_c4_floor(snake18_work *work, int time);
void snake18st_c4_target(snake18_work *work, int time);
void snake18st_throw(snake18_work *work, int time);
void snake18st_grab(snake18_work *work, int time);
void snake18ut_stick_check(snake18_work *work);
int snake18ut_angle_side(int a, int b);
void snake18ut_surroundings(snake18_work *work);
int snake18ut_away_from_wall(snake18_work *work, int a);
int snake18ut_low_ceiling(snake18_work *work);
void snake18ut_lie_pitch(snake18_work *work);
int snake18ut_corner(snake18_work *work);
int snake18ut_wall_spans(snake18_work *work);
void snake18ut_lean_turn(snake18_work *work, int angle);
int snake18ut_stance_action(snake18_work *work, int n);
void snake18ut_view_reset(snake18_work *work);
void snake18ut_first_person_on(snake18_work *work);
void snake18ut_first_person_off(snake18_work *work);
void snake18ut_crawlspace_on(snake18_work *work);
void snake18ut_crawlspace_off(snake18_work *work);
void snake18ut_view_body(snake18_work *work);
void snake18ut_view_from_head(snake18_work *work);
void snake18ut_turn_to_pad(snake18_work *work);
void snake18ut_turn_in_place(snake18_work *work);
int snake18ut_action_done(snake18_work *work, int n);
void snake18ut_set_mask(snake18_work *work, int mask);
void snake18ut_set_press(snake18_work *work, void *state);
void snake18ut_bleed(snake18_work *work, int n);
void snake18ut_fire_bits(snake18_work *work);
void snake18ut_vibrate(snake18_work *work);
int snake18ut_blow_hit(snake18_work *work, snake_hit *h);
int snake18ut_reach(snake18_work *work, snake_hit *h);
int snake18ut_reach_grab(snake18_work *work, snake_hit *h);
void snake18ut_look_button(snake18_work *work);
int snake18ut_weapon_button(snake18_work *work);
void snake18ut_knock_button(snake18_work *work);
void snake18ut_c4_button(snake18_work *work);
void snake18ut_drop_empty(snake18_work *work);
void snake18ut_sneeze_check(snake18_work *work);
void snake18ut_sneeze_over_check(snake18_work *work);
void snake18ut_none(snake18_work *work);
void snake18ut_crawlspace_check(snake18_work *work);
void snake18ut_act_message(snake18_work *work, message *m);
int snake18ut_climb_area(SVECTOR *pos, short *dir);
int snake18ut_area_climb(int area);
int snake18ut_on_climb(snake18_work *work);
int snake18ut_liquid_near(snake18_work *work);
void snake18ut_take_messages(snake18_work *work);
void snake18ut_act_start(snake18_work *work);
void snake18ut_targets_off(snake18_work *work, int time);
void snake18ut_targets_on(snake18_work *work);
void snake18ut_hit_wait(snake18_work *work);
void snake18ut_hit_clear(target *t);
void snake18ut_hits(snake18_work *work);
void snake18ut_weapon_set(snake18_work *work);
void snake18ut_weapon_change(snake18_work *work);
void snake18ut_item_set(snake18_work *work, int item);
void snake18ut_item_change(snake18_work *work);
void snake18ut_stand(snake18_work *work, int time);
void snake18ut_crouch(snake18_work *work, int time);
void snake18ut_lie(snake18_work *work, int time);
void snake18ut_walk(snake18_work *work, int time);
void snake18ut_crawl(snake18_work *work, int time);
void snake18ut_wall_stand(snake18_work *work, int time);
void snake18ut_wall_move(snake18_work *work, int time);
void snake18ut_wall_crouch(snake18_work *work, int time);
void snake18ut_routine_stand(snake18_work *work, int time);
void snake18ut_routine_crouch(snake18_work *work, int time);
void snake18ut_routine_lie(snake18_work *work, int time);
void snake18ut_routine_walk(snake18_work *work, int time);
void snake18ut_routine_crawl(snake18_work *work, int time);
void snake18ut_routine_wall_stand(snake18_work *work, int time);
void snake18ut_routine_wall_move(snake18_work *work, int time);
void snake18ut_routine_wall_crouch(snake18_work *work, int time);
void snake18ut_routine_none(snake18_work *work, int time);
void snake18ut_walk_start(snake18_work *work, int time);
void snake18ut_lie_down(snake18_work *work, int time);
void snake18ut_get_up(snake18_work *work, int time);
void snake18ut_crawlspace_pass(snake18_work *work, int time);
void snake18ut_aim_turn(snake18_work *work, int time);
void snake18ut_weapon_raise(snake18_work *work, int time);
void snake18ut_c4(snake18_work *work, int time);
void snake18ut_unarmed(snake18_work *work, int time);
void snake18ut_routine_walk_start(snake18_work *work, int time);
void snake18ut_routine_crawlspace_pass(snake18_work *work, int time);

static __inline__ void snake18ut_set_state(snake18_work *work, void *state)
{
    work->state = state;
    work->state_time = 0;
    work->f912 = 0;
    work->f910 = 0;
    work->ctrl.turn.vz = 0;
    work->ctrl.turn.vx = 0;
}

static __inline__ void snake18ut_set_action(snake18_work *work, int action, int b)
{
    if (work->body.head.action != action) {
        GM_ConfigObjectAction(&work->body.head, action, 0, b);
    }
}

static __inline__ void snake18ut_set_override(snake18_work *work, int action, int b, int mask)
{
    if (work->body.head.override != action) {
        GM_ConfigObjectOverride(&work->body.head, action, 0, b, mask);
    }
}

static __inline__ int snake18ut_status_test(int bits)
{
    return (gamed_flags & bits) != 0;
}

static __inline__ void snake18ut_status_set(int bits)
{
    gamed_flags |= bits;
}

static __inline__ void snake18ut_status_clear(int bits)
{
    gamed_flags &= ~bits;
}

static __inline__ void snake18ut_flags_set(snake18_work *work, int bits)
{
    work->flags |= bits;
}

static __inline__ int snake18ut_flags_test(snake18_work *work, int bits)
{
    return (work->flags & bits) != 0;
}

static __inline__ void snake18ut_release_held(snake18_work *work, int bits)
{
    if (work->held) {
        work->held->damaged &= ~bits;
        work->held = 0;
        work->f924 = 0;
    }
}

// Flag 0x4000 while the direction buttons are held with an analog pad whose stick bytes lie outside 80 to 176.
void snake18ut_stick_check(snake18_work *work)
{
    pad_state *pad;
    unsigned char *p;
    int i;

    work->flags &= ~0x4000;
    pad = work->pad;
    if (pad->analog && (pad->status & 0xF000)) {
        p = pad->raw;
        for (i = 0; i < 4; i++, p++) {
            if (*p < 80 || *p > 176) {
                work->flags |= 0x4000;
                return;
            }
        }
    }
}

// Which of four sides angle b lies on from angle a (1 to 4), 0 when b < 0.
int snake18ut_angle_side(int a, int b)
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

// The frame's surroundings: the pad's heading, the floor and ceiling under it, the wall touched (the one nearer the
// pad's heading of two) and whether it is pressed against (1 head on, 2 or 4 to a side).
void snake18ut_surroundings(snake18_work *work)
{
    int dir;
    int n;
    int d;
    int a;
    int b;
    SVECTOR *w;

    snake18ut_wall = 0;
    snake18ut_wall_press = 0;
    snake18ut_wall_rec = 0;
    snake18ut_floor_n = 0;
    snake18ut_pad_dir = work->pad->dir;
    snake18ut_wall_dir = -1;
    snake18ut_floor_hits[0] = snake18ut_floor_hits[1] = 0;
    dir = snake18ut_pad_dir;
    if (work->ctrl.radius != -2) {
        floor_hit_recs(snake18ut_floor_hits);
        if (snake18ut_floor_hits[0]) {
            snake18ut_floor_n = snake18ut_floor_hits[0]->v[3].n;
        }
    }
    n = work->ctrl.touch;
    if (n <= 0) {
        return;
    }
    snake18ut_wall = &work->ctrl.walls[0];
    snake18ut_wall_code = &work->ctrl.wall_codes[0];
    snake18ut_wall_dir = vec_dir(&work->ctrl.walls[0]);
    snake18ut_wall_rec = work->ctrl.segs[0];
    if (dir < 0) {
        return;
    }
    if (n != 1) {
        w = &work->ctrl.walls[1];
        b = vec_dir(w);
        a = angle_dist(dir, snake18ut_wall_dir);
        if (angle_dist(dir, b) < a) {
            snake18ut_wall = w;
            snake18ut_wall_dir = b;
            snake18ut_wall_rec = work->ctrl.segs[1];
            snake18ut_wall_code++;
        }
    }
    if (!(*snake18ut_wall_code & 0x40)) {
        d = angle_diff_signed(dir, snake18ut_wall_dir);
        if (d >= -896 && d <= 896) {
            snake18ut_wall_press = 1;
            if (d >= 0) {
                if (d > 256) {
                    snake18ut_wall_press = 4;
                }
            } else if (d < -256) {
                snake18ut_wall_press = 2;
            }
        }
    }
}

// Keeps angle a at least 1024 off the wall's heading, when one is touched and its code allows.
int snake18ut_away_from_wall(snake18_work *work, int a)
{
    int d;

    if (!(*snake18ut_wall_code & 0x40) && snake18ut_wall_dir >= 0) {
        d = (a - snake18ut_wall_dir) & 0xFFF;
        if (d < 1024) {
            a = snake18ut_wall_dir + 1024;
        }
        if (d >= 3073) {
            a = snake18ut_wall_dir - 1024;
        }
    }
    return a;
}

// 1 when the ceiling is under 1,500 above it, or 200 ahead, or 1,000 behind.
int snake18ut_low_ceiling(snake18_work *work)
{
    int heights[2];
    SVECTOR v;

    if (work->ctrl.ceiling - work->ctrl.pos.vy < 1500) {
        return 1;
    }
    v.vy = 0;
    v.vx = 0;
    v.vz = 200;
    geom_transform(&v, &v, 1);
    heights[0] = 0;
    heights[1] = 32767;
    floor_find(work->ctrl.map->hzd, &v, 3);
    floor_hit_heights(heights);
    if (heights[1] - v.vy < 1500) {
        return 1;
    }
    v.vy = 0;
    v.vx = 0;
    v.vz = -1000;
    geom_transform(&v, &v, 1);
    heights[0] = 0;
    heights[1] = 32767;
    floor_find(work->ctrl.map->hzd, &v, 3);
    floor_hit_heights(heights);
    if (heights[1] - v.vy < 1500) {
        return 1;
    }
    return 0;
}

// Lying: the body's pitch to the floor 750 ahead (f902, and the turn's unless status bit 0); 0 on a level floor or
// none.
void snake18ut_lie_pitch(snake18_work *work)
{
    SVECTOR v;
    SVECTOR w;
    int stance;
    int d;
    int a;

    stance = work->stance;
    if (stance != 2) {
        work->f902 = 0;
        return;
    }
    v.vy = 0;
    v.vx = 0;
    v.vz = 750;
    geom_transform(&v, &v, 1);
    if (!snake18ut_floor_hits[0] || snake18ut_floor_hits[0]->box.h0 == 2) {
        work->f902 = 0;
        if (!(gamed_flags & 1)) {
            work->ctrl.turn.vx = 0;
        }
        return;
    }
    d = floor_height_at(&v, snake18ut_floor_hits[0]) - work->ctrl.floor;
    w.vx = d;
    w.vz = SquareRoot0(562500 - d * d);
    a = -vec_dir(&w);
    if (a < -2048) {
        a += 4096;
    }
    work->f902 = a;
    if (!(gamed_flags & 1)) {
        work->ctrl.turn.vx = a;
    }
}

// 1 when two walls are touched and the pad's heading is within 896 of both (a corner).
int snake18ut_corner(snake18_work *work)
{
    int a;
    int b;
    int da;
    int db;

    if (work->ctrl.touch < 2) {
        return 0;
    }
    a = vec_dir(&work->ctrl.walls[0]);
    b = vec_dir(&work->ctrl.walls[1]);
    da = angle_dist(snake18ut_pad_dir, a);
    db = angle_dist(snake18ut_pad_dir, b);
    if (db >= -896 && db <= 896 && da >= -896 && da <= 896) {
        return 1;
    }
    return 0;
}

// 1 when the wall touched spans the player's height (its record from y0 up h0), unless its code has 0x10 or 0x80.
int snake18ut_wall_spans(snake18_work *work)
{
    hzd_rec *r;
    int y0;
    int y1;
    int y;

    if (*snake18ut_wall_code & 0x90) {
        return 0;
    }
    r = snake18ut_wall_rec;
    y0 = r->y0;
    y1 = y0 + r->h0;
    y = work->ctrl.pos.vy;
    if (y0 < y && y < y1) {
        return 1;
    }
    return 0;
}

// Leans towards an angle, 128 at most.
void snake18ut_lean_turn(snake18_work *work, int angle)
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
int snake18ut_stance_action(snake18_work *work, int n)
{
    if (n == 0) {
        return work->actions->lists[0][0];
    }
    if (n == 1) {
        return work->actions->lists[0][2];
    }
    if (n == 2) {
        return work->actions->lists[0][3];
    }
    return -1;
}

void snake18ut_view_reset(snake18_work *work)
{
    work->view = snake18ut_view_start;
}

// Into the first-person view (camera mode 1).
void snake18ut_first_person_on(snake18_work *work)
{
    camera_cam.mode = 1;
    work->lean_time = 0;
    work->body_wait = -4;
    gamed_flags |= 0x8001;
}

// Out of it; with flag 0x8000 the place kept at f91C is taken back.
void snake18ut_first_person_off(snake18_work *work)
{
    camera_cam.mode = 0;
    work->body_wait = 4;
    work->lean_time = 0;
    gamed_flags &= ~1;
    if (work->flags & 0x8000) {
        work->flags &= ~0x8000;
        work->ctrl.pos = work->f91C;
    }
}

// Into the crawlspace's view: the eye at its place (flag 0x800), camera mode 1.
void snake18ut_crawlspace_on(snake18_work *work)
{
    work->flags |= 0x800;
    work->f900 = 450;
    camera_cam.mode = 1;
    work->body_wait = -4;
    work->view.s[4] = snake18ut_crawlspace_view;
    work->view.s[6] = snake18ut_crawlspace_view;
    work->view.s[2] = 320;
}

void snake18ut_crawlspace_off(snake18_work *work)
{
    work->f900 = 450;
    work->flags &= ~0x800;
    camera_cam.mode = 0;
    work->body_wait = 4;
    snake18ut_view_reset(work);
}

// Shows the body when leaving the first-person view, hides it when entering, once body_wait counts to 0.
void snake18ut_view_body(snake18_work *work)
{
    short t;

    t = work->body_wait;
    if (t == 0) {
        return;
    }
    if (t > 0) {
        if (camera_cam.mode == 0 && (work->body_wait = t - 1) == 0) {
            gamed_flags &= ~0x8000;
            work->body.head.objs->flags &= ~0x80;
        }
    } else if (camera_cam.mode != 0 && (work->body_wait = t + 1) == 0) {
        work->body.head.objs->flags |= 0x80;
    }
}

// The view's pitch from the head's matrix.
void snake18ut_view_from_head(snake18_work *work)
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

// Turns towards the pad's heading, 64 a frame.
void snake18ut_turn_to_pad(snake18_work *work)
{
    int r;

    if (snake18ut_pad_dir >= 0) {
        r = work->ctrl.turn.vy;
        if (angle_diff_signed(r, snake18ut_pad_dir) != 0) {
            work->ctrl.turn.vy = approach_step(angle_near_to(r, snake18ut_pad_dir), snake18ut_pad_dir, 64);
        }
    }
}

// Turns towards the pad's heading with the turning actions, and stops them there.
void snake18ut_turn_in_place(snake18_work *work)
{
    int r;
    int d;

    r = work->ctrl.turn.vy;
    d = angle_diff_signed(r, snake18ut_pad_dir);
    if (d == 0) {
        snake18ut_status_clear(16);
        snake18ut_set_action(work, work->actions->lists[0][1], 4);
        return;
    }
    snake18ut_set_action(work, (d < 0) ? work->actions->lists[1][10] : work->actions->lists[1][11], 4);
    work->ctrl.turn.vy = approach_step(angle_near_to(r, snake18ut_pad_dir), snake18ut_pad_dir, 64);
}

// The action of motion slot n (1 the first) when it is on its last frame, else -1.
int snake18ut_action_done(snake18_work *work, int n)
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

void snake18ut_set_mask(snake18_work *work, int mask)
{
    if (mask != work->m.a.mask) {
        work->m.b.mask = ~mask;
        work->m.a.mask = mask;
        if (mask == 0xFFFF && snake18ut_action_done(work, 2) >= 0) {
            work->m.blend = 4;
            work->m.b.repeat = 2;
        }
    }
}

// The weapon's press state, from its frame 0.
void snake18ut_set_press(snake18_work *work, void *state)
{
    work->press_state = state;
    work->press_time = 0;
    work->f86E = 0;
    work->f86C = 0;
}

// Blood from part n of the body.
void snake18ut_bleed(snake18_work *work, int n)
{
    MATRIX m;

    geom_set_matrix(&work->body.head.objs->parts[n].world);
    geom_move(&snake18ut_bleed_move);
    geom_turn(&snake18ut_bleed_turn);
    ReadRotMatrix(&m);
    blood_new(&m, 1);
}

// The fire bits 1 and 8 while status 0x800, unless the weapon's kind has 4 or the press state is at step 3.
void snake18ut_fire_bits(snake18_work *work)
{
    if (!(work->weapon_kind & 4) && (gamed_flags & 0x800) && work->f86C != 3) {
        work->f85C |= 9;
    }
}

// The pad's motors while f90C and f90D count down.
void snake18ut_vibrate(snake18_work *work)
{
    if (work->f90C) {
        vibrate_new_pattern(snake18ut_vib_a, 1);
        work->f90C--;
    }
    if (work->f90D) {
        vibrate_new_pattern(snake18ut_vib_b, 2);
        work->f90D--;
    } else {
        work->f90E = 0;
    }
}

// A blow's hit: a weapon target (kind 3 when the blow's f1C is 1, else 4) at the blow's place.
int snake18ut_blow_hit(snake18_work *work, snake_hit *h)
{
    SVECTOR v;
    target *t;

    t = &work->hit;
    target_set(t, 4, work->player, &h->size);
    geom_rotate(&h->dir, &v, 1);
    if (h->f1C == 1) {
        target_set_weapon(t, 3, 3, h->f18, h->f1C, &v);
    } else {
        target_set_weapon(t, 3, 4, h->f18, h->f1C, &v);
    }
    geom_transform(&h->pos, &v, 1);
    GM_MoveTarget(t, &v);
    return target_damage(t);
}

// A target within reach (class 2), held.
int snake18ut_reach(snake18_work *work, snake_hit *h)
{
    SVECTOR v;
    target *t;

    t = &work->hit;
    target_set(t, 2, work->player, &h->size);
    target_set_attack(t, h->f18, h->f1C, &work->f840, &work->f848);
    geom_transform(&h->pos, &v, 1);
    GM_MoveTarget(t, &v);
    work->held = target_hit_class2(t);
    return work->held != 0;
}

// A target within reach of a grab (class 0x40), held unless its class has 0x20 (then let go).
int snake18ut_reach_grab(snake18_work *work, snake_hit *h)
{
    SVECTOR v;
    target *t;
    target *held;

    t = &work->hit;
    target_set(t, 64, work->player, &h->size);
    target_set_attack(t, h->f18, 0, &work->f840, &work->f848);
    geom_transform(&h->pos, &v, 1);
    GM_MoveTarget(t, &v);
    held = target_hit_class40(t);
    work->held = held;
    if (!held) {
        return 0;
    }
    if (held->class & 0x20) {
        held->damaged &= ~0x40;
        work->held = 0;
        return 0;
    }
    return 1;
}

static __inline__ int snake18ut_can_look(snake18_work *work)
{
    if (work->look == snake18ut_routine_none || (gamed_flags & 0x805) || (work->flags & 4) || rmissile.guided) {
        return 0;
    }
    return 1;
}

// The first-person view on with button 0x10, where it may be.
void snake18ut_look_button(snake18_work *work)
{
    if ((work->pad->press & 0x10) && snake18ut_can_look(work)) {
        snake18ut_first_person_on(work);
    }
}

// The weapon's buttons: 0x20 a punch (but for action 158); else, with rounds left, 0x80 (pressed or held by the kind)
// the press state, the aim or the walking aim.
int snake18ut_weapon_button(snake18_work *work)
{
    int kind;
    int press;
    int b;
    void *state;

    kind = work->weapon_kind;
    press = work->pad->press;
    b = (kind & 0x100) ? press : work->pad->status;
    if (press & 0x20) {
        if ((work->actions->lists[4][2] ^ 158) != 0) {
            snake18ut_set_state(work, snake18st_punch);
            snake18ut_flags_set(work, 4);
        }
        return 1;
    }
    if (work->weapon >= 0 && *work->rounds == 0) {
        return 0;
    }
    if (b & 0x80) {
        work->press_time = 0;
        if (kind & 0x10) {
            snake18ut_set_state(work, work->press_state);
            return 1;
        }
        if (kind & 8) {
            snake18ut_set_state(work, snake18ut_status_test(16) ? snake18st_aim_walk : snake18st_aim);
        } else {
            state = snake18st_aim;
            if (b & 0x40) {
                state = snake18st_aim_walk;
            }
            snake18ut_set_state(work, state);
        }
        snake18ut_status_set(0x800);
        return 1;
    }
    return 0;
}

// Against a wall: a knock with button 0x20, unless it holds C4.
void snake18ut_knock_button(snake18_work *work)
{
    if (work->weapon != 6 && (work->pad->press & 0x20)) {
        work->unique_state = snake18st_knock;
        work->unique_time = 0;
        work->flags |= 0x100;
    }
}

// Against a wall with C4 left (and under 16 placed): faced to the wall, and with button 0x80 the C4 placed on it.
void snake18ut_c4_button(snake18_work *work)
{
    if (work->weapon == 6 && *work->rounds != 0 && bakudan_count < 16) {
        if (!(gamed_flags & 0x10)) {
            work->ctrl.turn.vy = snake18ut_wall_dir;
        }
        if ((work->pad->press & 0x80) && work->unique_state != snake18st_c4_wall && snake18ut_wall_spans(work) > 0) {
            work->f900 = 450;
            work->unique_state = snake18st_c4_wall;
            work->unique_time = 0;
            work->flags |= 0x100;
        }
    }
}

// A thrown or placed weapon with none left: the weapon dropped (D_800B7534.weapon -1).
void snake18ut_drop_empty(snake18_work *work)
{
    int w;

    w = work->weapon;
    if (w == 5 || w == 6 || w == 2 || w == 7 || w == 8) {
        if (*work->rounds == 0) {
            *work->rounds = -1;
            D_800B7534.weapon = -1;
            gamed_weapon_changed = 1;
        }
    }
}

static __inline__ int snake18ut_can_sneeze(snake18_work *work)
{
    unsigned int i;

    if (!(var_link[13] & 1)) {
        return 0;
    }
    if (gamed_alert_phase) {
        return 0;
    }
    if (gamed_flags & 0x814) {
        return 0;
    }
    if (gamed_flags & 0x11002) {
        return 1;
    }
    for (i = 0; i < 3; i++) {
        if (work->state == snake18st_stance_states[i]) {
            return 1;
        }
    }
    return 0;
}

// A cold (var_link[13] bit 0): a sneeze every 120 frames it may.
void snake18ut_sneeze_check(snake18_work *work)
{
    if (snake18ut_can_sneeze(work)) {
        if (++work->sneeze_time >= 120) {
            work->sneeze_time = 0;
            snake18ut_set_state(work, snake18st_sneeze);
        }
    }
}

// var_link[13] bit 1: snake18st_sneeze_over every 300 frames (but with status bit 2).
void snake18ut_sneeze_over_check(snake18_work *work)
{
    if ((var_link[13] & 2) && !(gamed_flags & 4)) {
        if (++work->f92E >= 300) {
            work->f92E = 0;
            work->unique_state = snake18st_sneeze_over;
            work->unique_time = 0;
            work->flags |= 0x100;
        }
    }
}

void snake18ut_none(snake18_work *work)
{
}

static __inline__ int snake18ut_crouched(snake18_work *work)
{
    int a;

    if (work->flags & 0x200) {
        return 0;
    }
    a = work->body.head.action;
    if (a == work->actions->lists[1][3] || a == work->actions->lists[1][4] || a == work->actions->lists[2][0]) {
        return 1;
    }
    return 0;
}

// Crouched or crawling (the actions of lists 1 and 2), status bit 1 follows trap name 29650 among the control's: on
// entering, the crawlspace's state (snake18ut_crawlspace_pass); on leaving, only the bit cleared.
void snake18ut_crawlspace_check(snake18_work *work)
{
    unsigned short *p;
    int n;
    int flags;

    if (!snake18ut_crouched(work)) {
        return;
    }
    flags = gamed_flags;
    flags &= ~2;
    p = work->ctrl.event.list;
    for (n = work->ctrl.event.n; n > 0; n--, p++) {
        if (*p == 29650) {
            flags |= 2;
        }
    }
    if (flags == gamed_flags) {
        return;
    }
    if (gamed_flags & 2) {
        gamed_flags &= ~2;
        return;
    }
    if (work->body.head.action == work->actions->lists[2][0]) {
        snake18ut_set_action(work, work->actions->lists[1][3], 4);
    }
    snake18ut_set_state(work, snake18ut_crawlspace_pass);
    gamed_flags |= 2;
}

// A scripted act's message (0x937A): its action, heading, end heading and end stance queued (four at most); data 5
// == 1 leaves the crawlspace. Not with status bit 2, nor without the script's 'o' option.
// Not built: kept as assembly until it matches (open-items.md).
void snake18ut_act_message(snake18_work *work, message *m)
{
    int n;
    int i;
    int dir;
    int stance;

    if (gamed_flags & 4) {
        return;
    }
    if (!work->act_motion) {
        return;
    }
    n = m->n;
    if (n < 2) {
        return;
    }
    i = work->n_acts;
    if (i == 4) {
        return;
    }
    dir = -1;
    stance = -1;
    work->acts[i] = m->data[1];
    if (n < 3) {
        work->dirs[i] = -1;
    } else {
        work->dirs[i] = m->data[2];
    }
    if (n >= 4) {
        dir = m->data[3];
        if (n >= 5) {
            stance = m->data[4];
        }
        if (n >= 6 && m->data[5] == 1) {
            gamed_flags &= ~2;
            snake18ut_crawlspace_off(work);
        }
    }
    work->n_acts = i + 1;
    work->end_dir = dir;
    work->end_stance = stance;
}

// The climb's area of a place (0 to 7, printed) and the heading to face there.
int snake18ut_climb_area(SVECTOR *pos, short *dir)
{
    int z;
    int x;

    z = pos->vz;
    x = pos->vx;
    if (z >= 4751) {
        printf(snake18ut_area_0_text);
        *dir = 2048;
        return 0;
    }
    if (z < -1250) {
        printf(snake18ut_area_4_text);
        *dir = 4072;
        return 4;
    }
    if (x < -750) {
        printf(snake18ut_area_3_text);
        *dir = 1024;
        return 3;
    }
    if (x < 1250) {
        printf(snake18ut_area_2_text);
        *dir = 1746;
        return 2;
    }
    if (x < 2500) {
        printf(snake18ut_area_1_text);
        *dir = 1152;
        return 1;
    }
    if (x < 3250) {
        printf(snake18ut_area_7_text);
        *dir = 2882;
        return 7;
    }
    if (x < 5500) {
        printf(snake18ut_area_6_text);
        *dir = 2321;
        return 6;
    }
    printf(snake18ut_area_5_text);
    *dir = 3048;
    return 5;
}

// An area's climb: 1 for areas 0, 1 and 3, 2 for area 4, else 0.
int snake18ut_area_climb(int area)
{
    switch (area) {
    case 0:
    case 1:
    case 3:
        return 1;
    case 4:
        return 2;
    case 2:
    case 5:
    case 6:
    case 7:
        break;
    }
    return 0;
}

// 1 on the floor of the climb (the floor's flags 1), or when a line from it to the climb's point
// (snake18ut_climb_point) is stopped short of it.
int snake18ut_on_climb(snake18_work *work)
{
    SVECTOR v;

    if (work->ctrl.walls[0].pad == 1) {
        return 1;
    }
    if (line_test(work->ctrl.map->hzd, &work->ctrl.pos, &snake18ut_climb_point, 4, 4)) {
        line_hit_offset(&v);
        if (v.vx == 0) {
            if (v.vz == 0) {
                return 0;
            }
        }
        return 1;
    }
    return 0;
}

// Liquid near the climb: the player put back on the floor 5,000 round it (printed), at the climb's foot when lower,
// and three acts of its area queued as messages (snake18ut_messages); returns their count. Not with status bit 2.
int snake18ut_liquid_near(snake18_work *work)
{
    SVECTOR v;
    SVECTOR w;                          // unused
    int dir;
    message *m;
    control *ctrl;
    int area;
    int mask;

    if (gamed_flags & 4) {
        return 0;
    }
    m = snake18ut_messages;
    work->ctrl.messages = m;
    ctrl = &work->ctrl;
    if (snake18ut_on_climb(work)) {
        area = snake18ut_climb_area(&ctrl->pos, (short *)&dir);
        work->act_base = snake18ut_area_climb(area);
        mask = 16;
        if (area & 1) {
            mask = 32;
        }
        if (!radius_test(work->ctrl.map->hzd, &ctrl->pos, 5000, 4, mask)) {
            printf(snake18ut_near_text);
        } else {
            radius_hit_vectors(&v);
        }
        ctrl->pos.vx += v.vx;
        ctrl->pos.vy += v.vy;
        ctrl->pos.vz += v.vz;
        work->f938 = ctrl->pos;
        ctrl->step.vx = 0;
        ctrl->step.vz = 0;
        printf(snake18ut_pos_text, ctrl->pos.vx, ctrl->pos.vy, ctrl->pos.vz);
        printf(snake18ut_height_text, work->ctrl.height, ctrl->floor);
        if (ctrl->floor < 5000) {
            ctrl->pos.vx = 2500;
            ctrl->pos.vy = 12000;
            ctrl->pos.vz = -1500;
            ctrl->floor = 9600;
        }
        work->act_hit = 0;
        work->body_target->class &= ~8;
        m->n = 5;
        m->data[0] = 0x937A;
        m->data[1] = work->act_base * 3 + 2;
        m->data[2] = dir;
        m->data[3] = dir;
        m->data[4] = 0;
        m++;
        m->n = 5;
        m->data[0] = 0x937A;
        m->data[1] = work->act_base * 3 + 1;
        m->data[2] = dir;
        m->data[3] = dir;
        m->data[4] = 0;
        m++;
        m->n = 5;
        m->data[0] = 0x937A;
        m->data[1] = work->act_base * 3;
        m->data[2] = dir;
        m->data[3] = dir;
        m->data[4] = 0;
        ctrl->n_messages = 3;
        return 3;
    }
    return 0;
}

// The frame's messages, newest first (or the climb's when none came): 0xA7DE ends it, 0xC77A the crawlspace's view
// distance (in the crawlspace), 0x937A an act.
// Not built: kept as assembly until it matches (open-items.md).
void snake18ut_take_messages(snake18_work *work)
{
    message *m;
    int n;
    int words;

    n = (signed char)work->ctrl.n_messages;
    if (n == 0) {
        n = snake18ut_liquid_near(work);
        if (n == 0) {
            return;
        }
    }
    for (m = work->ctrl.messages + n - 1; n > 0; n--, m--) {
        words = m->n;
        switch (m->data[0]) {
        case 0xC77A:
            if (words >= 2 && (gamed_flags & 2)) {
                work->view.s[6] = work->view.s[4] = snake18ut_crawlspace_view = m->data[1];
            }
            break;
        case 0xA7DE:
            GV_DestroyActor(&work->head);
            break;
        case 0x937A:
            snake18ut_act_message(work, m);
            break;
        }
    }
}

// With acts queued and the script's 'o' option, its motion taken and snake18st_act started (status bit 2).
void snake18ut_act_start(snake18_work *work)
{
    if (gamed_flags & 4) {
        return;
    }
    if (!work->act_motion) {
        return;
    }
    if (!work->n_acts) {
        return;
    }
    GM_ConfigMotionControl(&work->body.head, &work->m, work->act_motion, work->a_joints, work->b_joints, &work->ctrl,
                           work->rots);
    snake18ut_set_state(work, snake18st_act);
    work->act_height = work->ctrl.height;
    gamed_flags |= 4;
    snake18ut_first_person_off(work);
}

// The body's targets off for time frames (status 0x800000).
void snake18ut_targets_off(snake18_work *work, int time)
{
    gamed_flags |= 0x800000;
    work->hit_time = time;
    work->body_target->class &= ~0x9E;
}

void snake18ut_targets_on(snake18_work *work)
{
    gamed_flags &= ~0x800000;
    work->body_target->class |= 0x9E;
}

static __inline__ int snake18ut_can_blink(snake18_work *work)
{
    if ((work->flags & 1) || (gamed_flags & 3)) {
        return 0;
    }
    return 1;
}

static __inline__ int snake18ut_can_be_knocked(snake18_work *work)
{
    if ((work->flags & 2) || (gamed_flags & 0x1002) || (work->weapon_kind & 0x200) || work->item == 1) {
        return 0;
    }
    return 1;
}

// While the targets are off: the body blinking, the view shaken (when it cannot be knocked down), then the targets
// back on (but with flag 0x10000); f8FD counts that flag's own wait.
void snake18ut_hit_wait(snake18_work *work)
{
    int n;

    n = work->hit_time;
    if (n != 0) {
        n--;
        if (n > 0) {
            if (snake18ut_can_blink(work)) {
                if (n & 3) {
                    work->body.head.objs->flags &= ~0x80;
                } else {
                    work->body.head.objs->flags |= 0x80;
                }
            }
            if (camera_cam.mode != 0 && !snake18ut_can_be_knocked(work)) {
                camera_subject.v.eye.vy += rand_below(16) * n;
            }
        } else if (!snake18ut_flags_test(work, 0x10000)) {
            snake18ut_targets_on(work);
            work->flags &= ~1;
        }
        work->hit_time = n;
    } else if (camera_cam.mode != 0) {
        work->body.head.objs->flags |= 0x80;
    } else {
        work->body.head.objs->flags &= ~0x80;
    }
    n = work->f8FD;
    if (n != 0) {
        n--;
        if (n == 0) {
            snake18ut_targets_on(work);
            work->flags &= ~0x10000;
        }
        work->f8FD = n;
    }
}

void snake18ut_hit_clear(target *t)
{
    t->taken = 0;
    t->f2A = 0;
    t->damaged &= ~0x86;
    t->hit_push = zero_vector;
}

// A hit on the body: knocked down (the scripted act's, the lying one's, a light one's or a heavy one's state) or, when
// it cannot be, the targets off for 32 frames, blood, and the dead state at no life; the pad's motors, the sounds.
void snake18ut_hits(snake18_work *work)
{
    target *t;
    int damaged;
    int kind;

    if (snake18ut_status_test(0x800000)) {
        snake18ut_hit_wait(work);
        return;
    }
    t = work->body_target;
    damaged = t->damaged;
    if (damaged & 6) {
        kind = t->hit_kind;
        if (snake18ut_can_be_knocked(work)) {
            gamed_flags |= 0x100;
            snake18ut_release_held(work, 2);
            snake18ut_fire_bits(work);
            work->prim->flags |= 0x100;
            GM_ConfigMotionAdjust(&work->body.head, 0);
            camera_trap_clear();
            if (gamed_flags & 4) {
                snake18ut_set_state(work, snake18st_act_hit);
            } else if (damaged & 2) {
                snake18ut_set_state(work, snake18st_down_hit);
            } else if (kind == 1 || kind == 3) {
                snake18ut_set_state(work, snake18st_hit);
                sound_play_at(&work->ctrl.pos, 38);
                if (!(GM_GameStatus & 2)) {
                    vibrate_new_pattern(snake18ut_vib_hit, 1);
                    vibrate_new_pattern(snake18ut_vib_hit_2, 2);
                }
                work->flags &= ~4;
            } else {
                work->f904 = t->hit_push;
                snake18ut_set_state(work, snake18st_hit_heavy);
                snake18ut_first_person_off(work);
                work->flags |= 4;
                sound_play_at(&work->ctrl.pos, 25);
                if (!(GM_GameStatus & 2)) {
                    vibrate_new_pattern(snake18ut_vib_heavy, 1);
                    vibrate_new_pattern(snake18ut_vib_heavy_2, 2);
                }
            }
            work->f900 = 450;
            gamed_flags &= ~0x38830;
            snake18ut_set_override(work, 0, 4, 0);
        } else {
            snake18ut_targets_off(work, 32);
            snake18ut_bleed(work, 6);
            sound_play_at(&work->ctrl.pos, 38);
            if (!(GM_GameStatus & 2)) {
                if (kind == 1 || kind == 3) {
                    vibrate_new_pattern(snake18ut_vib_hit, 1);
                    vibrate_new_pattern(snake18ut_vib_hit_2, 2);
                } else {
                    vibrate_new_pattern(snake18ut_vib_heavy, 1);
                    vibrate_new_pattern(snake18ut_vib_heavy_2, 2);
                }
            }
            if (work->body_target->life <= 0) {
                snake18ut_set_state(work, snake18st_dead);
            }
        }
        work->f90E = 255;
        work->f90D = 8;
        snake18ut_hit_clear(t);
    } else if (damaged & 0x80) {
        snake18ut_targets_off(work, 32);
        snake18ut_hit_clear(t);
        work->f90E = 255;
        work->f90D = 8;
    }
}

// The weapon of D_800B7534 set: its actor made (its maker and press state from snake18ut_weapon_table), its kind,
// rounds and action lists.
void snake18ut_weapon_set(snake18_work *work)
{
    snake18ut_weapon_entry *e;
    actor *(*init)(control *ctrl, gm_object_full *obj, int part, int *bits, int player);
    actor *a;

    a = work->weapon_actor;
    if (a) {
        GV_DestroyActor(a);
    }
    work->weapon = D_800B7534.weapon;
    a = 0;
    e = &snake18ut_weapon_table[D_800B7534.weapon];
    work->weapon_kind = weapon_kinds[D_800B7534.weapon];
    if (D_800B7534.weapon >= 0) {
        work->rounds = &D_800B7534.ammo[D_800B7534.weapon];
    }
    snake18ut_set_press(work, e->state);
    init = e->init;
    if (init) {
        a = init(&work->ctrl, &work->body, 4, &work->f85C, work->player);
    }
    work->weapon_actor = a;
    work->actions = &snake18_actions[D_800B7534.weapon];
}

static __inline__ int snake18ut_can_change_weapon(snake18_work *work)
{
    int flags;

    flags = gamed_flags;
    if (flags & 0x1104) {
        return 0;
    }
    if (work->flags & 0x10) {
        return 0;
    }
    if (!(work->weapon_kind & 0x200) && (flags & 1)) {
        return 0;
    }
    if (rmissile.guided) {
        return 0;
    }
    if (D_800B7534.weapon == 4 && (flags & 0x42)) {
        return 0;
    }
    if ((D_800B7534.weapon == 4 || D_800B7534.weapon == 9) && work->item == 1) {
        return 0;
    }
    if (snake18ut_status_test(0x10000) && D_800B7534.weapon == 9) {
        return 0;
    }
    return 1;
}

// The weapon change, when one is asked for and may happen: the weapon set, the first-person view by its kind, the
// press state or the stance's (crawlspace, wall or plain) state, and the override, holds and traps let go.
void snake18ut_weapon_change(snake18_work *work)
{
    int kind;

    if (!gamed_weapon_changed) {
        return;
    }
    if (snake18ut_can_change_weapon(work)) {
        gamed_weapon_changed = 0;
        snake18ut_weapon_set(work);
        kind = work->weapon_kind;
        if (kind & 0x200) {
            snake18ut_first_person_on(work);
        } else if (!(gamed_flags & 2)) {
            snake18ut_first_person_off(work);
        }
        if (kind & 0x20) {
            snake18ut_set_state(work, work->press_state);
        } else if (gamed_flags & 2) {
            snake18ut_set_state(work, snake18st_crawlspace_lie);
        } else if (snake18ut_status_test(0x10000)) {
            snake18ut_set_state(work, snake18ut_wall_states[work->stance]);
        } else {
            snake18ut_set_state(work, snake18st_stance_states[work->stance]);
        }
        gamed_flags &= ~0x20810;
        snake18ut_set_override(work, 0, 4, 0);
        work->prim->flags |= 0x100;
        work->flags &= ~4;
        work->flags &= ~2;
        snake18ut_release_held(work, 2);
        if (!snake18ut_status_test(0x10000)) {
            camera_trap_clear();
        }
    }
}

// The item set: its actor made (snake18ut_item_makers; the boxes, 2 to 4, from part 0 with status 0x1000), its kind,
// and the state and view it starts.
void snake18ut_item_set(snake18_work *work, int item)
{
    actor *(*maker)(control *ctrl, gm_object_full *obj, int part);
    actor *(**p)(control *ctrl, gm_object_full *obj, int part);
    actor *a;
    int kind;

    a = work->item_actor;
    if (a) {
        GV_DestroyActorQuick(a);
    }
    work->item = item;
    p = &snake18ut_item_makers[item];
    kind = work->item_kind = item_kinds[item];
    gamed_flags &= ~0x1000;
    a = 0;
    if ((kind & 0x8000) && (maker = *p) != 0) {
        if (item >= 2 && item <= 4) {
            gamed_flags |= 0x1000;
            a = maker(&work->ctrl, &work->body, 0);
        } else {
            a = maker(&work->ctrl, &work->body, 6);
        }
    }
    work->item_actor = a;
    if (kind & 1) {
        if (item == 1) {
            snake18ut_set_state(work, snake18st_stance);
        } else {
            snake18ut_set_state(work, snake18st_box);
        }
    } else if (!(work->weapon_kind & 0x200)) {
        if (gamed_flags & 2) {
            snake18ut_set_state(work, snake18st_crawlspace_lie);
        } else if (snake18ut_status_test(0x10000)) {
            snake18ut_set_state(work, snake18ut_wall_states[work->stance]);
        } else {
            snake18ut_set_state(work, snake18st_stance_states[work->stance]);
        }
    }
    if (kind & 2) {
        snake18ut_first_person_on(work);
    } else if (!(work->weapon_kind & 0x200) && !(gamed_flags & 2)) {
        snake18ut_first_person_off(work);
    }
}

static __inline__ int snake18ut_can_change_item(snake18_work *work)
{
    if (gamed_flags & 0x104) {
        return 0;
    }
    if (work->flags & 0x20) {
        return 0;
    }
    if (D_800B7534.item >= 2 && D_800B7534.item <= 4 && (gamed_flags & 0x42)) {
        return 0;
    }
    if (D_800B7534.item == 1 || (D_800B7534.item >= 2 && D_800B7534.item <= 4)) {
        if (work->weapon_kind & 0x200) {
            return 0;
        }
        if (rmissile.guided) {
            return 0;
        }
    }
    return 1;
}

// The item change, when D_800B7534's differs and may be taken.
void snake18ut_item_change(snake18_work *work)
{
    if (snake18ut_can_change_item(work) && D_800B7534.item != work->item) {
        snake18ut_item_set(work, D_800B7534.item);
        gamed_flags &= ~0x20810;
        snake18ut_set_override(work, 0, 4, 0);
        snake18ut_release_held(work, 2);
        work->flags &= ~4;
        work->flags &= ~2;
        work->prim->flags |= 0x100;
        if (!snake18ut_status_test(0x10000)) {
            camera_trap_clear();
        }
    }
}

// Standing (stance 0), its alert action at alert phases 3 and 4; below 6,000 it is put back at (2000, 12100, 500).
void snake18ut_stand(snake18_work *work, int time)
{
    if (time == 0) {
        work->routine = snake18ut_routine_stand;
        work->stance = 0;
        work->look = snake18st_look_first;
        if (gamed_alert_phase == 3 || gamed_alert_phase == 4) {
            snake18ut_set_action(work, work->actions->lists[0][1], 4);
        } else {
            snake18ut_set_action(work, work->actions->lists[0][0], 4);
        }
    }
    if (work->body.head.action == work->actions->lists[0][0] && (gamed_alert_phase == 3 || gamed_alert_phase == 4)) {
        snake18ut_set_action(work, work->actions->lists[0][1], 4);
    }
    if (work->ctrl.pos.vy < 6000) {
        work->ctrl.pos.vx = 2000;
        work->ctrl.pos.vy = 12100;
        work->ctrl.pos.vz = 500;
    }
}

void snake18ut_crouch(snake18_work *work, int time)
{
    if (time == 0) {
        if (work->stance == 0) {
            sound_play_at(&work->ctrl.pos, 8);
        }
        work->stance = 1;
        work->routine = snake18ut_routine_crouch;
        work->look = snake18st_look_first;
        snake18ut_status_set(32);
        snake18ut_set_action(work, work->actions->lists[0][2], 4);
        work->f904.vy = -128;
    }
}

void snake18ut_lie(snake18_work *work, int time)
{
    if (time == 0) {
        work->stance = 2;
        work->f900 = 450;
        work->routine = snake18ut_routine_lie;
        work->look = snake18st_look_first;
        snake18ut_status_set(64);
        snake18ut_set_action(work, work->actions->lists[0][3], 4);
    }
}

void snake18ut_walk(snake18_work *work, int time)
{
    if (time == 0) {
        work->routine = snake18ut_routine_walk;
        work->look = snake18st_look_first;
        snake18ut_status_set(16);
        if (gamed_alert_phase == 3) {
            snake18ut_set_action(work, work->actions->lists[1][9], 4);
        } else {
            snake18ut_set_action(work, work->actions->lists[1][0], 4);
        }
    }
}

void snake18ut_crawl(snake18_work *work, int time)
{
    if (time == 0) {
        work->f900 = 450;
        work->routine = snake18ut_routine_crawl;
        work->look = snake18st_look_first;
        snake18ut_status_set(16);
        snake18ut_set_action(work, work->actions->lists[1][3], 4);
    }
}

// Standing against the wall (status 0x10000), facing out from it, pushed on to it for 8 frames.
void snake18ut_wall_stand(snake18_work *work, int time)
{
    if (time == 0) {
        work->routine = snake18ut_routine_wall_stand;
        work->look = snake18st_look_wall;
        work->stance = 0;
        snake18ut_status_set(0x10000);
        snake18ut_set_action(work, work->actions->lists[0][4], 4);
        work->f900 = 300;
        work->ctrl.turn.vy = snake18ut_wall_dir - 2048;
    }
    if (!(GM_GameStatus & 0x10) && snake18ut_wall_dir - 2048 != work->ctrl.rot.vy) {
        work->ctrl.turn.vy = snake18ut_wall_dir - 2048;
        work->f912 = 0;
    }
    camera_trap_check(work->ctrl.map->hzd, &work->ctrl.pos);
    if (work->f912 < 8 && snake18ut_wall) {
        work->ctrl.step.vx += snake18ut_wall->vx / 8;
        work->ctrl.step.vz += snake18ut_wall->vz / 8;
        work->f912++;
    }
}

// Moving along the wall, its action by the side pressed (f924).
void snake18ut_wall_move(snake18_work *work, int time)
{
    int a;

    if (time == 0) {
        work->routine = snake18ut_routine_wall_move;
        work->look = snake18st_look_wall;
        snake18ut_status_set(0x10010);
        if (work->f924 == 2) {
            a = work->actions->lists[1][5];
        } else {
            a = work->actions->lists[1][6];
        }
        work->f924 = 0;
        snake18ut_set_action(work, a, 4);
        work->ctrl.turn.vy = snake18ut_wall_dir - 2048;
    }
    if (time < 8 && snake18ut_wall) {
        work->ctrl.step.vx += snake18ut_wall->vx / 8;
        work->ctrl.step.vz += snake18ut_wall->vz / 8;
    }
}

void snake18ut_wall_crouch(snake18_work *work, int time)
{
    if (time == 0) {
        work->stance = 1;
        work->routine = snake18ut_routine_wall_crouch;
        work->look = snake18st_look_wall;
        snake18ut_status_set(0x10020);
        snake18ut_set_action(work, work->actions->lists[0][5], 4);
        work->f900 = 300;
    }
    camera_trap_check(work->ctrl.map->hzd, &work->ctrl.pos);
    if (time < 8 && snake18ut_wall) {
        work->ctrl.step.vx += snake18ut_wall->vx / 8;
        work->ctrl.step.vz += snake18ut_wall->vz / 8;
    }
}

// Standing: the weapon's buttons, crouching with 0x40, then (after f910's wait) the wall or a walk.
void snake18ut_routine_stand(snake18_work *work, int time)
{
    if (snake18ut_weapon_button(work)) {
        return;
    }
    if (work->pad->press & 0x40) {
        snake18ut_set_state(work, snake18ut_crouch);
        return;
    }
    if (work->f910 > 0) {
        work->f910--;
    }
    if (work->f910 != 0) {
        return;
    }
    if (snake18ut_pad_dir < 0) {
        return;
    }
    if (snake18ut_wall_press == 1) {
        snake18ut_set_state(work, snake18ut_wall_stand);
        return;
    }
    if (gamed_alert_phase == 3) {
        snake18ut_set_action(work, work->actions->lists[0][1], 4);
    } else {
        snake18ut_set_action(work, work->actions->lists[0][0], 4);
    }
    snake18ut_set_state(work, snake18ut_walk_start);
    work->ctrl.turn.vy = snake18ut_pad_dir;
}

// Crouched: up with 0x40; with the pad the wall, or a turn (f910 frames by its size) and then lying down.
void snake18ut_routine_crouch(snake18_work *work, int time)
{
    int dir;
    int d;

    if (work->pad->press & 0x40) {
        sound_play_at(&work->ctrl.pos, 8);
        snake18ut_set_state(work, snake18ut_stand);
        snake18ut_status_clear(32);
        return;
    }
    dir = snake18ut_pad_dir;
    if (dir < 0) {
        return;
    }
    if (snake18ut_wall_press == 1) {
        snake18ut_set_state(work, snake18ut_wall_crouch);
        return;
    }
    if (dir != work->ctrl.turn.vy) {
        d = (dir - work->ctrl.turn.vy) & 0xFFF;
        if (d > 2048) {
            d -= 4096;
        }
        work->f910 = abs(d) / 512 + 1;
        work->ctrl.turn.vy = dir;
        return;
    }
    if (work->f910 > 0) {
        work->f910--;
    }
    if (work->f910 == 0) {
        snake18ut_set_state(work, snake18ut_lie_down);
        snake18ut_status_clear(32);
    }
}

// Lying: up with 0x40 under room enough; with the pad the wall or a crawl.
void snake18ut_routine_lie(snake18_work *work, int time)
{
    if ((work->pad->press & 0x40) && !snake18ut_low_ceiling(work)) {
        work->f900 = 450;
        snake18ut_set_state(work, snake18ut_get_up);
        snake18ut_status_clear(64);
        return;
    }
    if (snake18ut_pad_dir < 0) {
        return;
    }
    if (snake18ut_wall_press == 1) {
        snake18ut_set_state(work, snake18ut_wall_crouch);
        snake18ut_status_clear(64);
        return;
    }
    snake18ut_set_state(work, snake18ut_crawl);
}

// Walking: the weapon's buttons, crouching with 0x40, standing after 5 frames without the pad, the wall; the heading
// kept off walls, with a lean.
void snake18ut_routine_walk(snake18_work *work, int time)
{
    int a;

    if (snake18ut_weapon_button(work)) {
        return;
    }
    if (work->pad->press & 0x40) {
        snake18ut_set_state(work, snake18ut_crouch);
        snake18ut_status_clear(16);
        return;
    }
    if (snake18ut_pad_dir < 0) {
        if (++work->f912 >= 5) {
            snake18ut_set_state(work, snake18ut_stand);
            snake18ut_status_clear(16);
            return;
        }
    } else {
        work->f912 = 0;
    }
    if (snake18ut_wall_press == 1) {
        snake18ut_set_state(work, snake18ut_wall_stand);
        snake18ut_status_clear(16);
        return;
    }
    work->f910 = 0;
    if (gamed_alert_phase == 3) {
        snake18ut_set_action(work, work->actions->lists[1][9], 4);
    } else {
        snake18ut_set_action(work, work->actions->lists[1][0], 4);
    }
    if (snake18ut_pad_dir < 0) {
        a = work->ctrl.turn.vy;
    } else {
        a = snake18ut_away_from_wall(work, snake18ut_pad_dir);
    }
    work->ctrl.turn.vy = a;
    snake18ut_lean_turn(work, a);
}

// Crawling: up with 0x40 under room enough, lying without the pad, the wall where there is room; turned about
// (crawling the other way) when the pad points behind.
void snake18ut_routine_crawl(snake18_work *work, int time)
{
    int dir;
    int back;
    int ahead;

    if ((work->pad->press & 0x40) && !snake18ut_low_ceiling(work)) {
        work->f900 = 450;
        snake18ut_set_state(work, snake18ut_get_up);
        snake18ut_status_clear(80);
        return;
    }
    if (snake18ut_pad_dir < 0) {
        snake18ut_set_state(work, snake18ut_lie);
        snake18ut_status_clear(16);
        return;
    }
    if (snake18ut_wall_press == 1 && !snake18ut_low_ceiling(work)) {
        snake18ut_set_state(work, snake18ut_wall_crouch);
        snake18ut_status_clear(80);
        return;
    }
    back = work->actions->lists[1][4];
    ahead = work->actions->lists[1][3];
    if (work->body.head.action == back) {
        dir = snake18ut_pad_dir + 2048;
    } else {
        dir = snake18ut_pad_dir;
    }
    if (snake18ut_angle_side(work->ctrl.turn.vy, dir) == 3) {
        dir += 2048;
        snake18ut_set_action(work, (work->body.head.action == ahead) ? back : ahead, 4);
    }
    work->ctrl.turn.vy = snake18ut_away_from_wall(work, dir);
}

// Against the wall: off it (standing) when let go after f910's wait, crouching with 0x40, along it to a side unless
// in a corner; the knock and the C4.
void snake18ut_routine_wall_stand(snake18_work *work, int time)
{
    if (work->f910 != 0) {
        work->f910--;
    }
    if (snake18ut_wall_press == 0 && work->f910 == 0) {
        work->f900 = 450;
        snake18ut_set_state(work, snake18ut_stand);
        snake18ut_status_clear(0x10000);
        camera_trap_clear();
        return;
    }
    if (work->pad->press & 0x40) {
        snake18ut_set_state(work, snake18ut_wall_crouch);
        return;
    }
    if ((snake18ut_wall_press == 2 || snake18ut_wall_press == 4) && !snake18ut_corner(work) &&
        !(GM_GameStatus & 0x10)) {
        snake18ut_set_state(work, snake18ut_wall_move);
        work->f924 = snake18ut_wall_press;
    }
    snake18ut_knock_button(work);
    snake18ut_c4_button(work);
}

void snake18ut_routine_wall_move(snake18_work *work, int time)
{
    if (work->f910 != 0) {
        work->f910--;
    }
    if (snake18ut_wall_press == 0 && work->f910 == 0) {
        work->f900 = 450;
        snake18ut_set_state(work, snake18ut_stand);
        snake18ut_status_clear(0x10010);
        camera_trap_clear();
        return;
    }
    camera_trap_check(work->ctrl.map->hzd, &work->ctrl.pos);
    if (work->pad->press & 0x40) {
        snake18ut_set_state(work, snake18ut_wall_crouch);
        snake18ut_status_clear(16);
        return;
    }
    if (snake18ut_wall_press == 1 || snake18ut_corner(work) || (GM_GameStatus & 0x10)) {
        snake18ut_set_state(work, snake18ut_wall_stand);
        snake18ut_status_clear(16);
        return;
    }
    work->ctrl.turn.vy = snake18ut_wall_dir - 2048;
    snake18ut_knock_button(work);
    snake18ut_c4_button(work);
    if (snake18ut_wall_press == 2) {
        snake18ut_set_action(work, work->actions->lists[1][5], 4);
    } else {
        snake18ut_set_action(work, work->actions->lists[1][6], 4);
    }
}

void snake18ut_routine_wall_crouch(snake18_work *work, int time)
{
    if (work->f910 != 0) {
        work->f910--;
    }
    if (snake18ut_wall_press == 0 && work->f910 == 0) {
        work->f900 = 450;
        snake18ut_set_state(work, snake18ut_crouch);
        snake18ut_status_clear(0x10000);
        camera_trap_clear();
        return;
    }
    if (work->pad->press & 0x40) {
        snake18ut_set_state(work, snake18ut_wall_stand);
        snake18ut_status_clear(32);
    }
    work->ctrl.turn.vy = snake18ut_wall_dir - 2048;
    snake18ut_knock_button(work);
    snake18ut_c4_button(work);
}

void snake18ut_routine_none(snake18_work *work, int time)
{
}

void snake18ut_walk_start(snake18_work *work, int time)
{
    if (time == 0) {
        work->routine = snake18ut_routine_walk_start;
        work->look = snake18st_look_first;
        snake18ut_status_set(16);
        snake18ut_set_action(work, work->actions->lists[1][1], 4);
    }
}

void snake18ut_lie_down(snake18_work *work, int time)
{
    if (time == 0) {
        sound_play_at(&work->ctrl.pos, 8);
        work->routine = snake18ut_routine_none;
        work->look = snake18ut_routine_none;
        snake18ut_status_set(64);
        snake18ut_set_action(work, work->actions->lists[2][0], 4);
        work->stance = 2;
    }
    if (work->body.head.action_state) {
        snake18ut_set_state(work, snake18ut_lie);
    }
}

void snake18ut_get_up(snake18_work *work, int time)
{
    if (time == 0) {
        sound_play_at(&work->ctrl.pos, 8);
        work->stance = 0;
        work->routine = snake18ut_routine_none;
        work->look = snake18ut_routine_none;
        snake18ut_set_action(work, work->actions->lists[2][2], 4);
    }
    if (time == 2) {
        work->ctrl.turn.vx = 0;
    }
    if (work->body.head.action_state) {
        snake18ut_set_state(work, snake18ut_stand);
    }
}

// Into or out of the crawlspace (status bit 1): its view on or off, the targets off for 24 frames (printed), then
// crawling on in or out.
void snake18ut_crawlspace_pass(snake18_work *work, int time)
{
    if (time == 0) {
        work->routine = snake18ut_routine_crawlspace_pass;
        work->look = snake18ut_routine_none;
        snake18ut_targets_off(work, 0);
        work->flags |= 0x232;
        if (gamed_flags & 2) {
            snake18ut_crawlspace_on(work);
        } else {
            snake18ut_crawlspace_off(work);
        }
    }
    if (time == 24) {
        printf(snake18ut_kore5_text);
        snake18ut_targets_on(work);
        work->flags &= ~0x232;
        if (gamed_flags & 2) {
            snake18ut_set_state(work, snake18st_crawlspace_crawl);
        } else {
            snake18ut_set_state(work, snake18ut_crawl);
        }
    }
}

// The turn to f924 with the weapon's fourth list's action, then the aim (status 0x800, sound 47).
void snake18ut_aim_turn(snake18_work *work, int time)
{
    if (time == 0) {
        work->routine = snake18ut_routine_none;
        work->look = snake18ut_routine_none;
        snake18ut_set_action(work, work->actions->lists[4][3], 2);
        work->m.b.mask = -1;
        work->m.a.mask = 0;
        work->flags |= 6;
        snake18ut_status_clear(0x800);
        work->ctrl.turn.vy = work->f924;
        work->f924 = 0;
    }
    if (work->body.head.action_state) {
        snake18ut_status_set(0x800);
        work->press_time = 0;
        work->flags &= ~6;
        sound_play_at(&work->ctrl.pos, 47);
        snake18ut_set_state(work, snake18st_aim);
    }
}

// The weapon raised (its override; only the upper body while walking), then from frame 4 the fire state.
void snake18ut_weapon_raise(snake18_work *work, int time)
{
    int mask;

    if (time == 0) {
        if (snake18ut_status_test(16)) {
            mask = 1022;
        } else {
            mask = 0xFFFF;
        }
        snake18ut_set_override(work, work->actions->lists[4][0], 4, mask);
        work->f910 = 0;
    }
    if (work->pad->release & 0x80) {
        work->f910 = 1;
    }
    if (work->pad->status & 0x80) {
        work->f86E++;
    } else {
        work->f86E = 0;
    }
    if (time == 4) {
        snake18ut_set_press(work, snake18st_weapon_fire);
    }
}

// C4: on a target within reach, else on the floor.
void snake18ut_c4(snake18_work *work, int time)
{
    snake18ut_status_clear(0);
    work->routine = snake18ut_routine_none;
    work->look = snake18ut_routine_none;
    snake18ut_set_state(work,
                        snake18ut_reach_grab(work, &snake18ut_reach_c4) ? snake18st_c4_target : snake18st_c4_floor);
}

// Unarmed: a throw with the pad, else a grab.
void snake18ut_unarmed(snake18_work *work, int time)
{
    work->routine = snake18ut_routine_none;
    work->look = snake18ut_routine_none;
    snake18ut_set_state(work, (snake18ut_pad_dir >= 0) ? snake18st_throw : snake18st_grab);
}

void snake18ut_routine_walk_start(snake18_work *work, int time)
{
    if (time == 2 && snake18ut_pad_dir >= 0) {
        snake18ut_set_state(work, snake18ut_walk);
        return;
    }
    if (work->body.head.action_state) {
        snake18ut_set_state(work, snake18ut_stand);
        snake18ut_status_clear(16);
    }
}

// Passing the crawlspace's mouth (out of it): up with 0x40 under room enough, the targets back on.
void snake18ut_routine_crawlspace_pass(snake18_work *work, int time)
{
    if (gamed_flags & 2) {
        return;
    }
    if ((work->pad->press & 0x40) && !snake18ut_low_ceiling(work)) {
        work->f900 = 450;
        snake18ut_targets_on(work);
        snake18ut_set_state(work, snake18ut_get_up);
        snake18ut_status_clear(80);
        work->flags &= ~0x212;
    }
}

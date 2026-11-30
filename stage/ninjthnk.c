// The ninja's thinking (s08b, s08br): each frame the sight and hits, then the phase (0-7), mode and step (each a
// routine counted in frames); goals, events and the shadow. A file of ours: the code after ninjact.c has no file name.
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "control.h"
#include "map.h"
#include "hzd.h"
#include "object.h"
#include "motion.h"
#include "target.h"
#include "sound.h"
#include "gamed.h"
#include "gcl.h"
#include "util.h"
#include "geom.h"
#include "line.h"
#include "strctrl.h"
#include "stagesnd.h"
#include "cine_ctl.h"
#include "glow.h"
#include "mark.h"
#include "spark.h"
#include "blood.h"
#include "blast.h"
#include "anime.h"
#include "ninja.h"

// A point of the routes (counted over all of them) and up to three it leads on to, -1 after the last.
typedef struct {
    unsigned char at;
    signed char links[3];
} ninja_link;

extern int gv_frame_count;
extern int GM_GameStatus;               // gamed.c's
extern int GM_CurrentMap;
extern int gamed_over_state;            // gamed.c's
extern int gamed_player_zone;
extern SVECTOR gamed_player_pos;
extern control *gamed_player_control;
extern SVECTOR zero_vector;
extern int chaff_time;                  // chafgrnd.c's: frames left
extern unsigned short item_kinds[];     // each item's kind bits
extern unsigned short weapon_kinds[];   // each weapon's kind bits
// In this file's data:
extern SVECTOR ninjthnk_spark_move;     // 100 along
extern SVECTOR ninjthnk_spark_turn;     // a quarter turn about x
extern SVECTOR ninjthnk_blood_move;
extern SVECTOR ninjthnk_blood_turn;
extern ninja_event ninjthnk_events[];   // the 6 events ninjthnk_event_add puts in
extern SVECTOR ninjthnk_flash_move;     // from the hand to the gun's mouth
extern int ninjthnk_glow_time;
extern int ninjthnk_draw_time;
extern int ninjthnk_taunt_time;         // the taunts' first count
extern int ninjthnk_c5BAC;              // the patrol's points walked (voices at 20 and 40)
extern int ninjthnk_hits;               // hits of kind 3 or 4 counted by ninjthnk_hit_d and _e
extern int ninjthnk_lines;              // the next voice line (ninjthnk_step_line)
extern int ninjthnk_c5BB8;              // the taunts' second count, one more each hiding
extern int ninjthnk_spot2_zone;
extern SVECTOR ninjthnk_spot2;
extern SVECTOR ninjthnk_spots_a[];      // 6
extern SVECTOR ninjthnk_spots_b[];      // 4
extern SVECTOR ninjthnk_spots_c[];      // 4
extern SVECTOR ninjthnk_spots_d[];      // 5
extern SVECTOR ninjthnk_spots_e[];      // 3
extern short ninjthnk_zone_pairs[];     // 10 and 16, 13 and 45
extern ninja_link ninjthnk_links[];     // 20
extern SVECTOR ninjthnk_corners[];      // 4
extern int ninjthnk_c5CF0;              // one more each ninjthnk_taunts
extern SVECTOR ninjthnk_spot1;
extern int ninjthnk_spot1_zone;
extern int ninjthnk_c75D4;              // 1 while the copies are out

void ninja_set_scene(int scene);
void *p_sphere_new(gm_object *parent, int *state);
int target_line_any(SVECTOR *a, SVECTOR *b, int map, SVECTOR *out);

int ninjthnk_max3(int a, int b, int c);
int ninjthnk_min3(int a, int b, int c);
void ninjthnk_shadow_fit(ninja_work *work);
void ninjthnk_spark(ninja_work *work, int part);
void ninjthnk_blood(ninja_work *work, int part);
void ninjthnk_ev_flash(ninja_work *work);
void ninjthnk_ev_steps(ninja_work *work);
void ninjthnk_ev_shadow(ninja_work *work);
void ninjthnk_ev_glow(ninja_work *work);
void ninjthnk_ev_draw(ninja_work *work);
void ninjthnk_ev_katana(ninja_work *work);
int ninjthnk_event_add(ninja_work *work, int n);
int ninjthnk_event_remove(ninja_work *work, ninja_event fn);
void ninjthnk_events_run(ninja_work *work);
void ninjthnk_hit_kind(ninja_work *work);
void ninjthnk_see(ninja_work *work);
void ninjthnk_act(ninja_work *work);
void ninjthnk_voice(int vox);
void ninjthnk_taunts(ninja_work *work);
void ninjthnk_next_point(ninja_work *work);
void ninjthnk_random_point(ninja_work *work);
void ninjthnk_goal_player(ninja_work *work);
void ninjthnk_goal_next(ninja_work *work);
void ninjthnk_goal_restore(ninja_work *work);
void ninjthnk_goal_spot1(ninja_work *work);
void ninjthnk_goal_spot2(ninja_work *work);
void ninjthnk_goal_spots_a(ninja_work *work);
void ninjthnk_goal_spots_b(ninja_work *work);
void ninjthnk_goal_spots_c(ninja_work *work);
void ninjthnk_goal_spots_c_far(ninja_work *work);
void ninjthnk_goal_by_player(ninja_work *work);
int ninjthnk_goal_aside(ninja_work *work);
void ninjthnk_jump_side(ninja_work *work, int n);
int ninjthnk_goal_spots_d(ninja_work *work);
void ninjthnk_goal_spots_e(ninja_work *work);
int ninjthnk_goal_far_link(ninja_work *work, int z);
void ninjthnk_goal_away(ninja_work *work);
int ninjthnk_route_step(ninja_work *work);
int ninjthnk_route_dir(ninja_work *work);
int ninjthnk_route_dir_2(ninja_work *work);
int ninjthnk_goal_within(ninja_work *work, int r);
int ninjthnk_zone_pair(int a, int b);
int ninjthnk_point_index(ninja_route *routes, int n, int k);
void ninjthnk_point_of(ninja_route *routes, int k, short *route, short *point);
void ninjthnk_goal_linked(ninja_work *work);
int ninjthnk_pick_attack(ninja_work *work);
int ninjthnk_hit_a(ninja_work *work);
int ninjthnk_hit_b(ninja_work *work);
int ninjthnk_hit_c(ninja_work *work);
int ninjthnk_hit_d(ninja_work *work);
void ninjthnk_hit_e(ninja_work *work);
void ninjthnk_meet(ninja_work *work);
void ninjthnk_meet_again(ninja_work *work);
int ninjthnk_yes(ninja_work *work);
int ninjthnk_yes_2(ninja_work *work);
int ninjthnk_step_copies(ninja_work *work);
int ninjthnk_step_hold(ninja_work *work);
int ninjthnk_step_sphere(ninja_work *work);
int ninjthnk_step_slide(ninja_work *work);
int ninjthnk_step_near(ninja_work *work);
int ninjthnk_step_jump(ninja_work *work);
int ninjthnk_step_jump_aside(ninja_work *work);
int ninjthnk_step_leap(ninja_work *work);
int ninjthnk_step_leap_short(ninja_work *work);
void ninjthnk_step_appear(ninja_work *work);
int ninjthnk_step_leap_by_player(ninja_work *work);
int ninjthnk_step_disarm(ninja_work *work);
int ninjthnk_step_leap_c(ninja_work *work);
int ninjthnk_step_jump_random(ninja_work *work);
int ninjthnk_step_wait(ninja_work *work);
int ninjthnk_step_hold_25(ninja_work *work);
int ninjthnk_step_hold_25_2(ninja_work *work);
int ninjthnk_step_taunt(ninja_work *work);
int ninjthnk_step_wait_status(ninja_work *work);
int ninjthnk_step_blasts(ninja_work *work);
int ninjthnk_step_22(ninja_work *work);
int ninjthnk_step_line(ninja_work *work);
int ninjthnk_step_count(ninja_work *work);
int ninjthnk_step_quiet(ninja_work *work);
int ninjthnk_goal_pad(ninja_work *work);
int ninjthnk_step_chase(ninja_work *work);
int ninjthnk_step_watch(ninja_work *work);
int ninjthnk_step_go(ninja_work *work);
int ninjthnk_step_face_goal(ninja_work *work);
int ninjthnk_step_go_on(ninja_work *work);
int ninjthnk_step_leap_a(ninja_work *work);
int ninjthnk_step_hide(ninja_work *work);
int ninjthnk_step_close_in(ninja_work *work);
void ninjthnk_step_guard_8(ninja_work *work);
void ninjthnk_step_7(ninja_work *work);
void ninjthnk_step_face_off(ninja_work *work);
void ninjthnk_step_marked(ninja_work *work);
void ninjthnk_step_face_off_2(ninja_work *work);
void ninjthnk_step_guard_8b(ninja_work *work);
int ninjthnk_step_7b(ninja_work *work);
int ninjthnk_step_vanish(ninja_work *work);
int ninjthnk_step_attack(ninja_work *work);
int ninjthnk_step_attack_2(ninja_work *work);
int ninjthnk_step_kicks(ninja_work *work);
int ninjthnk_step_run_kick(ninja_work *work);
int ninjthnk_step_punch(ninja_work *work);
int ninjthnk_step_fly_kick(ninja_work *work);
int ninjthnk_step_jump_attack(ninja_work *work);
int ninjthnk_step_punch_2(ninja_work *work);
int ninjthnk_step_shoot(ninja_work *work);
int ninjthnk_step_sphere_2(ninja_work *work);
int ninjthnk_step_29(ninja_work *work);
int ninjthnk_step_30(ninja_work *work);
int ninjthnk_step_say_6(ninja_work *work);
int ninjthnk_step_say_3(ninja_work *work);
int ninjthnk_step_say_1(ninja_work *work);
int ninjthnk_step_disarm_7(ninja_work *work);
int ninjthnk_step_say_14(ninja_work *work);
int ninjthnk_step_leap_away(ninja_work *work);
int ninjthnk_step_disarm_8(ninja_work *work);
void ninjthnk_steps_meet(ninja_work *work);
void ninjthnk_steps_face_off(ninja_work *work);
void ninjthnk_steps_a(ninja_work *work);
void ninjthnk_steps_b(ninja_work *work);
void ninjthnk_steps_copies(ninja_work *work);
void ninjthnk_steps_hold(ninja_work *work);
void ninjthnk_steps_sphere(ninja_work *work);
void ninjthnk_steps_c(ninja_work *work);
void ninjthnk_steps_d(ninja_work *work);
void ninjthnk_steps_e(ninja_work *work);
void ninjthnk_steps_f(ninja_work *work);
void ninjthnk_steps_g(ninja_work *work);
void ninjthnk_steps_h(ninja_work *work);
void ninjthnk_steps_i(ninja_work *work);
void ninjthnk_steps_j(ninja_work *work);
void ninjthnk_steps_k(ninja_work *work);
void ninjthnk_steps_end(ninja_work *work);
void ninjthnk_steps_l(ninja_work *work);
void ninjthnk_steps_m(ninja_work *work);
void ninjthnk_steps_n(ninja_work *work);
void ninjthnk_steps_o(ninja_work *work);
void ninjthnk_steps_p(ninja_work *work);
void ninjthnk_steps_copy(ninja_work *work);
void ninjthnk_steps_stalk(ninja_work *work);
void ninjthnk_patrol_next(ninja_work *work);
void ninjthnk_steps_patrol(ninja_work *work);
void ninjthnk_steps_route(ninja_work *work);
void ninjthnk_goal_corner(ninja_work *work);
void ninjthnk_steps_away(ninja_work *work);
void ninjthnk_steps_spots(ninja_work *work);
void ninjthnk_steps_q(ninja_work *work);
void ninjthnk_steps_chase(ninja_work *work);
void ninjthnk_chase_a(ninja_work *work);
void ninjthnk_chase_b(ninja_work *work);
void ninjthnk_chase_c(ninja_work *work);
void ninjthnk_chase_d(ninja_work *work);
void ninjthnk_chase_e(ninja_work *work);
void ninjthnk_chase_f(ninja_work *work);
void ninjthnk_chase_g(ninja_work *work);
void ninjthnk_chase_h(ninja_work *work);
void ninjthnk_steps_hide(ninja_work *work);
int ninjthnk_steps_attack(ninja_work *work);
void ninjthnk_attack_b(ninja_work *work);
void ninjthnk_attack_c(ninja_work *work);
void ninjthnk_attack_d(ninja_work *work);
void ninjthnk_attack_copies(ninja_work *work);
void ninjthnk_attack_copy(ninja_work *work);
void ninjthnk_steps_guard(ninja_work *work);
void ninjthnk_steps_shoot(ninja_work *work);
void ninjthnk_steps_sphere_2(ninja_work *work);
void ninjthnk_phase_0(ninja_work *work);
void ninjthnk_phase_1(ninja_work *work);
void ninjthnk_phase_2(ninja_work *work);
void ninjthnk_phase_3(ninja_work *work);
void ninjthnk_phase_4(ninja_work *work);
void ninjthnk_phase_copy(ninja_work *work);
void ninjthnk_phase_6(ninja_work *work);
void ninjthnk_phase_7(ninja_work *work);
void ninjthnk_think(ninja_work *work);

int ninjthnk_max3(int a, int b, int c)
{
    if (a < b) {
        a = b;
    }
    if (a < c) {
        a = c;
    }
    return a;
}

int ninjthnk_min3(int a, int b, int c)
{
    if (b < a) {
        a = b;
    }
    if (c < a) {
        a = c;
    }
    return a;
}

// The shadow's corners from the body's parts 0, 6, 12 and 15 about the first, turned back by the ninja's heading: half
// their spread across and along (a margin of 100 across, 10 and 50 along when along is over 500; else 200).
void ninjthnk_shadow_fit(ninja_work *work)
{
    SVECTOR pts[4];
    SVECTOR rot;
    int hi;
    int lo;
    int hx;
    int hz;

    pts[0].vx = work->body.head.objs->parts[0].world.t[0];
    pts[0].vy = work->body.head.objs->parts[0].world.t[1];
    pts[0].vz = work->body.head.objs->parts[0].world.t[2];
    pts[1].vx = work->body.head.objs->parts[6].world.t[0];
    pts[1].vy = work->body.head.objs->parts[6].world.t[1];
    pts[1].vz = work->body.head.objs->parts[6].world.t[2];
    pts[2].vx = work->body.head.objs->parts[12].world.t[0];
    pts[2].vy = work->body.head.objs->parts[12].world.t[1];
    pts[2].vz = work->body.head.objs->parts[12].world.t[2];
    pts[3].vx = work->body.head.objs->parts[15].world.t[0];
    pts[3].vy = work->body.head.objs->parts[15].world.t[1];
    pts[3].vz = work->body.head.objs->parts[15].world.t[2];
    pts[0].vy = pts[1].vy = pts[2].vy = pts[3].vy = 0;
    rot = zero_vector;
    rot.vy = -work->ctrl.rot.vy;
    geom_place(&pts[0], &rot);
    geom_rotate(&pts[1], &pts[1], 3);
    hi = ninjthnk_max3(pts[1].vz, pts[2].vz, pts[3].vz);
    lo = ninjthnk_min3(pts[1].vz, pts[2].vz, pts[3].vz);
    hz = (hi - lo) / 2;
    hi = ninjthnk_max3(pts[1].vx, pts[2].vx, pts[3].vx);
    lo = ninjthnk_min3(pts[1].vx, pts[2].vx, pts[3].vx);
    hx = (hi - lo) / 2;
    if (hz > 500) {
        hx += 100;
        work->shadow_verts[0].vx = work->shadow_verts[2].vx = -hx;
        work->shadow_verts[1].vx = work->shadow_verts[3].vx = hx;
        work->shadow_verts[0].vz = work->shadow_verts[1].vz = 10 - hz;
        work->shadow_verts[2].vz = work->shadow_verts[3].vz = hz + 50;
    } else {
        hx += 200;
        hz += 200;
        work->shadow_verts[0].vx = work->shadow_verts[2].vx = -hx;
        work->shadow_verts[1].vx = work->shadow_verts[3].vx = hx;
        work->shadow_verts[0].vz = work->shadow_verts[1].vz = -hz;
        work->shadow_verts[2].vz = work->shadow_verts[3].vz = hz;
    }
}

// Sparks at the body's part, 100 along it and turned a quarter about x.
void ninjthnk_spark(ninja_work *work, int part)
{
    MATRIX m;

    geom_set_matrix(&work->body.head.objs->parts[part].world);
    geom_move(&ninjthnk_spark_move);
    geom_turn(&ninjthnk_spark_turn);
    ReadRotMatrix(&m);
    spark_new(&m, 0);
}

// Blood at the body's part, as ninjthnk_spark. No caller in these stages (s18a's copy has two).
void ninjthnk_blood(ninja_work *work, int part)
{
    MATRIX m;

    geom_set_matrix(&work->body.head.objs->parts[part].world);
    geom_move(&ninjthnk_blood_move);
    geom_turn(&ninjthnk_blood_turn);
    ReadRotMatrix(&m);
    blood_new(&m, 0);
}

// Event 0: a gun's flash at the hand (part 4) with sound 73, once.
void ninjthnk_ev_flash(ninja_work *work)
{
    MATRIX m;
    MATRIX *hand;

    hand = &work->body.head.objs->parts[4].world;
    geom_set_matrix(hand);
    geom_move(&ninjthnk_flash_move);
    ReadRotMatrix(&m);
    sound_play_at(&work->ctrl.pos, 73);
    anime_socom_flash(hand, &m, 0);
    ninjthnk_event_remove(work, ninjthnk_ev_flash);
}

// Event 1: the footsteps by pose and frame: 186 and 185 (pose 3 at 27 and 13; 1 and 2 at 9 and 18; 4 at 22, 74 and 120,
// then 44, 90 and 142).
void ninjthnk_ev_steps(ninja_work *work)
{
    int frame;
    int first;
    int second;

    second = 185;
    first = 186;
    frame = work->m.a.frame;
    switch (work->pose) {
    case 3:
        if (frame == 27) {
            sound_play_kind(&work->ctrl.pos, 186, 1);
        } else if (frame == 13) {
            sound_play_kind(&work->ctrl.pos, 185, 1);
        }
        break;
    case 1:
    case 2:
        if (frame == 9) {
            sound_play_kind(&work->ctrl.pos, first, 1);
        } else if (frame == 18) {
            sound_play_kind(&work->ctrl.pos, second, 1);
        }
        break;
    case 4:
        if (frame == 22 || frame == 74 || frame == 120) {
            sound_play_kind(&work->ctrl.pos, first, 1);
        } else if (frame == 44 || frame == 90 || frame == 142) {
            sound_play_kind(&work->ctrl.pos, second, 1);
        }
        break;
    }
}

// Event 2: the shadow fitted and placed under the body, turned with it, on the floor.
void ninjthnk_ev_shadow(ninja_work *work)
{
    SVECTOR rot;
    dg_prim *prim;

    ninjthnk_shadow_fit(work);
    rot = zero_vector;
    rot.vy = work->ctrl.rot.vy;
    RotMatrixYXZ(&rot, &work->shadow->world);
    prim = work->shadow;
    prim->world.t[0] = work->body.head.objs->world.t[0];
    prim->world.t[1] = work->ctrl.floor;
    prim->world.t[2] = work->body.head.objs->world.t[2];
}

// Event 3: a glow at part 6 every second frame, for 9 frames.
void ninjthnk_ev_glow(ninja_work *work)
{
    if (!(ninjthnk_glow_time & 1)) {
        glow_at_matrix(&work->body.head.objs->parts[6].world);
    }
    if (ninjthnk_glow_time >= 8) {
        ninjthnk_glow_time = 0;
        ninjthnk_event_remove(work, ninjthnk_ev_glow);
    }
    ninjthnk_glow_time++;
}

// Event 4: the katana drawn (f8C0 1) on the 9th frame.
void ninjthnk_ev_draw(ninja_work *work)
{
    if (ninjthnk_draw_time == 8) {
        ninjthnk_draw_time = 0;
        ninjthnk_event_remove(work, ninjthnk_ev_draw);
        work->f8C0 = 1;
    }
    ninjthnk_draw_time++;
}

// Event 5: the katana shown at once, event 4 ended.
void ninjthnk_ev_katana(ninja_work *work)
{
    work->katana.head.objs->flags &= ~0x80;
    ninjthnk_event_remove(work, ninjthnk_ev_draw);
}

// Event n (ninjthnk_events) into the first free of the 8: 1, or 0 if none is free.
int ninjthnk_event_add(ninja_work *work, int n)
{
    int i;

    for (i = 0; i < 8; i++) {
        if (!work->events[i]) {
            work->events[i] = ninjthnk_events[n];
            return 1;
        }
    }
    return 0;
}

// The event fn taken out: 1, or 0 if it is not there.
int ninjthnk_event_remove(ninja_work *work, ninja_event fn)
{
    int i;

    for (i = 0; i < 8; i++) {
        if (work->events[i] == fn) {
            work->events[i] = 0;
            return 1;
        }
    }
    return 0;
}

void ninjthnk_events_run(ninja_work *work)
{
    int i;

    for (i = 0; i < 8; i++) {
        if (work->events[i]) {
            work->events[i](work);
        }
    }
}

// What the target took this frame: its hit kind, 6 for a throw (kind 36 by hand), else 0.
void ninjthnk_hit_kind(ninja_work *work)
{
    target *t;
    int damaged;

    t = work->target;
    damaged = t->damaged;
    work->hit_now = 0;
    if (damaged & 4) {
        work->hit_now = t->hit_kind;
    } else if (damaged & 2 && t->hit_kind == 36) {
        work->hit_now = 6;
    }
}

// The player's direction and distance (flat); every 4 frames, seen (1) when nothing is between.
void ninjthnk_see(ninja_work *work)
{
    SVECTOR d;
    map_record *map;

    vec_sub(&gamed_player_pos, &work->ctrl.pos, &d);
    d.vy = 0;
    work->player_dir = vec_dir(&d);
    work->player_dist = vec_length(&d);
    work->seen = 0;
    if (!(gv_frame_count & 3)) {
        map = work->ctrl.map;
        if (line_test(map->hzd, &gamed_player_pos, &work->ctrl.pos, 15, 2) ||
            target_line_any(&work->ctrl.pos, &gamed_player_pos, map->bits, &d)) {
            work->seen = 0;
        } else {
            work->seen = 1;
        }
    }
}

// The ninja's frame (ninja_act): the player seen, what hit, the thinking, the action's frame, the events.
void ninjthnk_act(ninja_work *work)
{
    ninjthnk_see(work);
    ninjthnk_hit_kind(work);
    ninjthnk_think(work);
    ninjact_frame(work);
    ninjthnk_events_run(work);
}

// The voice vox, unless a stream plays, the game is over or the player has no life.
void ninjthnk_voice(int vox)
{
    if (strctrl_status() == -1 && !gamed_over_state && var_link[11] > 0) {
        VoxStream(vox, 0);
    }
}

// Voices between the fight's turns: 1 and 2 at the first count's 1 and 5 (of 12); 15, 16 and 14 at the second's 2, 4
// and 6 (then 0 again).
void ninjthnk_taunts(ninja_work *work)
{
    if (ninjthnk_taunt_time % 12 == 1) {
        if (strctrl_status() == -1) {
            if (!gamed_over_state && var_link[11] > 0) {
                VoxStream(work->sounds[1], 0);
            }
            ninjthnk_taunt_time++;
        }
    } else if (ninjthnk_taunt_time % 12 == 5) {
        if (strctrl_status() == -1) {
            if (!gamed_over_state && var_link[11] > 0) {
                VoxStream(work->sounds[2], 0);
            }
            ninjthnk_taunt_time++;
        }
    }
    if (ninjthnk_c5BB8 == 2) {
        if (strctrl_status() == -1) {
            if (!gamed_over_state && var_link[11] > 0) {
                VoxStream(work->sounds[15], 0);
            }
            ninjthnk_c5BB8++;
        }
    } else if (ninjthnk_c5BB8 == 4) {
        if (strctrl_status() == -1) {
            if (!gamed_over_state && var_link[11] > 0) {
                VoxStream(work->sounds[16], 0);
            }
            ninjthnk_c5BB8++;
        }
    } else if (ninjthnk_c5BB8 == 6) {
        if (strctrl_status() == -1) {
            if (!gamed_over_state && var_link[11] > 0) {
                VoxStream(work->sounds[14], 0);
            }
            ninjthnk_c5BB8 = 0;
        }
    }
    ninjthnk_c5CF0++;
}

// The goal: the current route's next point (back to the first after the last), and its zone.
void ninjthnk_next_point(ninja_work *work)
{
    ninja_route *r;
    int k;

    r = &work->routes[work->route];
    k = work->point + 1;
    if (k >= r->n) {
        k = 0;
    }
    work->point = k;
    work->goal = r->points[k];
    work->goal_zone = zone_locate(work->ctrl.map->hzd, &work->goal, -1);
}

// The goal: a point of a route picked by the frame count, and its zone.
void ninjthnk_random_point(ninja_work *work)
{
    ninja_route *r;
    int n;
    int k;

    n = gv_frame_count % work->n_routes;
    work->route = n;
    r = &work->routes[n];
    k = gv_frame_count % r->n;
    work->point = k;
    work->goal = r->points[k];
    work->goal_zone = zone_locate(work->ctrl.map->hzd, &work->goal, -1);
}

// The goal: the player and the player's zone.
void ninjthnk_goal_player(ninja_work *work)
{
    work->goal = gamed_player_pos;
    work->goal_zone = gamed_player_zone;
}

// The goal kept (ninjthnk_goal_restore), then the route's next zone (to jump to).
void ninjthnk_goal_next(ninja_work *work)
{
    work->kept = work->goal;
    work->kept_zone = work->goal_zone;
    work->goal = work->next;
    work->goal_zone = work->next_zone;
}

void ninjthnk_goal_restore(ninja_work *work)
{
    work->goal = work->kept;
    work->goal_zone = work->kept_zone;
}

// The goal: the spot by the far door (zone 74 both ways).
void ninjthnk_goal_spot1(ninja_work *work)
{
    work->goal = ninjthnk_spot1;
    work->goal_zone = ninjthnk_spot1_zone | ninjthnk_spot1_zone << 8;
}

// The goal: the spot in the room's middle (zone 18 both ways).
void ninjthnk_goal_spot2(ninja_work *work)
{
    work->goal = ninjthnk_spot2;
    work->goal_zone = ninjthnk_spot2_zone | ninjthnk_spot2_zone << 8;
}

// The goal: one of 6 spots by the frame count, the next if that one is within 3,000 of the player.
void ninjthnk_goal_spots_a(ninja_work *work)
{
    int i;

    i = gv_frame_count % 6;
    if (vec_distance(&ninjthnk_spots_a[i], &gamed_player_pos) < 3000) {
        i++;
        if (i >= 6) {
            i = 0;
        }
    }
    work->goal = ninjthnk_spots_a[i];
    work->goal_zone = zone_locate(work->ctrl.map->hzd, &work->goal, -1);
}

// The goal: one of 4 spots by the frame count, f7D8 places on.
void ninjthnk_goal_spots_b(ninja_work *work)
{
    int i;

    i = gv_frame_count % 4;
    i += work->f7D8;
    if (i >= 4) {
        i -= 4;
    }
    work->goal = ninjthnk_spots_b[i];
    work->goal_zone = zone_locate(work->ctrl.map->hzd, &work->goal, -1);
}

// The goal: one of 4 spots by the frame count, the next if that one is within 3,000 of the player (past the last, the
// next table's first: the wrap is at 6).
void ninjthnk_goal_spots_c(ninja_work *work)
{
    int i;

    i = gv_frame_count % 4;
    if (vec_distance(&ninjthnk_spots_c[i], &gamed_player_pos) < 3000) {
        i++;
        if (i >= 6) {
            i = 0;
        }
    }
    work->goal = ninjthnk_spots_c[i];
    work->goal_zone = zone_locate(work->ctrl.map->hzd, &work->goal, -1);
}

// The goal: of the spots c[2] and c[3], the one farther from the player.
void ninjthnk_goal_spots_c_far(ninja_work *work)
{
    int k;

    if (vec_distance(&ninjthnk_spots_c[2], &gamed_player_pos) < vec_distance(&ninjthnk_spots_c[3], &gamed_player_pos)) {
        k = 3;
    } else {
        k = 2;
    }
    work->goal = ninjthnk_spots_c[k];
    work->goal_zone = zone_locate(work->ctrl.map->hzd, &work->goal, -1);
}

// The goal: 1,000 from the player along x or z (a side by the frame count and the player's heading), the first of four
// the player can see; else where the ninja is.
void ninjthnk_goal_by_player(ninja_work *work)
{
    control *ctrl;
    int q;
    int i;
    int n;
    int d;

    ctrl = &work->ctrl;
    q = gamed_player_control->rot.vy / 512;
    i = gv_frame_count % 4;
    if (i >= 6) {
        i = (q + 7) / 2;
    } else if (i >= 3) {
        i = (q + 5) / 2;
    } else if (i > 0) {
        i = (q + 3) / 2;
    }
    if (i >= 4) {
        i -= 4;
    }
    work->goal.vy = gamed_player_pos.vy;
    for (n = 0; n < 4; n++) {
        if (i & 1) {
            d = (i / 2) * 2000 - 1000;
            work->goal.vx = gamed_player_pos.vx - d;
            work->goal.vz = gamed_player_pos.vz;
        } else {
            work->goal.vx = gamed_player_pos.vx;
            d = (i / 2) * 2000 - 1000;
            work->goal.vz = gamed_player_pos.vz - d;
        }
        if (!line_test(ctrl->map->hzd, &gamed_player_pos, &work->goal, 15, 2)) {
            break;
        }
        i++;
        if (i >= 4) {
            i = 0;
        }
        if (n == 3) {
            work->goal = ctrl->pos;
            break;
        }
    }
    work->goal_zone = zone_locate(work->ctrl.map->hzd, &work->goal, -1);
}

// The goal: 3,000 from the ninja along x or z (a side by the frame count), the first of four without a wall between or
// with a target in the way, then made 2,800; else where the ninja is. The side.
int ninjthnk_goal_aside(ninja_work *work)
{
    control *ctrl;
    SVECTOR hit;
    SVECTOR from;
    SVECTOR to;
    int i;
    int n;

    ctrl = &work->ctrl;
    i = gv_frame_count % 4;
    work->goal.vy = 0;
    for (n = 0; n < 4; n++) {
        if (i & 1) {
            int d = (i / 2) * 6000 - 3000;

            work->goal.vx = ctrl->pos.vx - d;
            work->goal.vz = ctrl->pos.vz;
        } else {
            int d = (i / 2) * 6000 - 3000;

            work->goal.vx = ctrl->pos.vx;
            work->goal.vz = ctrl->pos.vz - d;
        }
        from.vx = ctrl->pos.vx;
        from.vy = 1000;
        from.vz = ctrl->pos.vz;
        to.vx = work->goal.vx;
        to.vy = 1000;
        to.vz = work->goal.vz;
        if (!line_test(ctrl->map->hzd, &from, &to, 15, 2)) {
            if (i & 1) {
                int d = (i / 2) * 5600 - 2800;

                work->goal.vx = ctrl->pos.vx - d;
            } else {
                int d = (i / 2) * 5600 - 2800;

                work->goal.vz = ctrl->pos.vz - d;
            }
            break;
        }
        if (target_line_any(&to, &from, ctrl->map->bits, &hit)) {
            if (i & 1) {
                int d = (i / 2) * 5600 - 2800;

                work->goal.vx = ctrl->pos.vx - d;
            } else {
                int d = (i / 2) * 5600 - 2800;

                work->goal.vz = ctrl->pos.vz - d;
            }
            break;
        }
        i++;
        if (n == 3) {
            work->goal = ctrl->pos;
            break;
        }
        if (i >= 4) {
            i = 0;
        }
    }
    work->goal_zone = zone_locate(work->ctrl.map->hzd, &work->goal, -1);
    return i;
}

// The jump to side n (0 to 3) as seen from the ninja's heading snapped to a quarter (the turn set to it): action 1
// ahead (that heading kept in f1B28), else 2, 4 or 3.
void ninjthnk_jump_side(ninja_work *work, int n)
{
    int q;
    int k;

    q = work->ctrl.rot.vy / 1024;
    work->ctrl.turn.vy = q * 1024;
    k = n + 4;
    k -= q;
    if (k >= 4) {
        k -= 4;
    }
    switch (k) {
    case 0:
        work->f1B28 = work->ctrl.turn.vy;
        work->action = 1;
        break;
    case 1:
        work->action = 2;
        break;
    case 2:
        work->action = 4;
        break;
    case 3:
        work->action = 3;
        break;
    }
}

// The goal: the next of 5 spots on the fifth call and each sixth after (else one by the frame count and the player's
// height); 1 on the sixth call and each sixth after (f19E0 counting).
int ninjthnk_goal_spots_d(ninja_work *work)
{
    int count;
    int k;

    count = ++work->f19E0;
    if ((count + 1) % 6 == 0) {
        k = (count + 1) / 6 - 1;
    } else {
        k = (gv_frame_count + gamed_player_pos.vy) % 5;
    }
    work->goal = ninjthnk_spots_d[k];
    work->goal_zone = zone_locate(work->ctrl.map->hzd, &work->goal, -1);
    return count % 6 == 0;
}

// The goal: the next of the spots e (f19E0 counting).
void ninjthnk_goal_spots_e(ninja_work *work)
{
    work->goal = ninjthnk_spots_e[work->f19E0++];
    work->goal_zone = zone_locate(work->ctrl.map->hzd, &work->goal, -1);
}

// The goal (and kept): the middle of the zone the farthest along the links from the goal's zone towards z, when it is
// as far as the steps between: those steps; else -1.
int ninjthnk_goal_far_link(ninja_work *work, int z)
{
    hzd_handler *hzd;
    hzd_zone *zone;
    int from;
    int far;
    int steps;

    hzd = work->ctrl.map->hzd;
    from = zone_locate(hzd, &work->goal, -1) & 0xFF;
    far = zone_farthest_link(hzd, from, z & 0xFF, &steps);
    if (steps < zone_link_steps(hzd, from, z & 0xFF)) {
        return -1;
    }
    zone = &hzd->hzm->zones[far];
    work->goal.vx = zone->x;
    work->goal.vy = zone->y;
    work->goal.vz = zone->z;
    work->goal_zone = far << 8 | far;
    work->kept = work->goal;
    work->kept_zone = work->goal_zone;
    return steps;
}

// The goal (and kept): the middle of a zone away from the player's, by the ninja's zone (40, 4, 20, 63 or 68).
void ninjthnk_goal_away(ninja_work *work)
{
    hzd_zone *zone;
    int mine;
    int theirs;
    int z;

    mine = zone_locate(work->ctrl.map->hzd, &work->ctrl.pos, -1) & 0xFF;
    theirs = (unsigned char)gamed_player_zone;
    switch (mine) {
    case 4:
        if (theirs == 11 || theirs == 12) {
            z = 40;
        } else {
            z = 20;
        }
        break;
    case 68:
        if (theirs == 60) {
            z = 63;
        } else {
            z = 4;
        }
        break;
    case 63:
        if (theirs == 15) {
            z = 68;
        } else {
            z = 20;
        }
        break;
    case 20:
        if (theirs == 16) {
            z = 40;
        } else {
            z = 4;
        }
        break;
    case 40:
        if (theirs == 25 || theirs == 29 || theirs == 37) {
            z = 68;
        } else {
            z = 20;
        }
        break;
    default:
        z = 4;
        break;
    }
    zone = &work->ctrl.map->hzd->hzm->zones[z];
    work->goal.vx = zone->x;
    work->goal.vy = zone->y;
    work->goal.vz = zone->z;
    work->goal_zone = z << 8 | z;
    work->kept = work->goal;
    work->kept_zone = work->goal_zone;
}

// The direction of the next step towards the goal's zone through the zones (the zone stepped to kept in next and
// next_zone): -1 when the goal is next door, the direction to it then in f19B4.
int ninjthnk_route_step(ninja_work *work)
{
    control *ctrl;
    hzd_handler *hzd;
    hzd_zone *zone;
    SVECTOR d;
    int goal;
    int here;
    int r;
    int z;

    ctrl = &work->ctrl;
    hzd = work->ctrl.map->hzd;
    goal = work->goal_zone;
    here = zone_locate(hzd, &ctrl->pos, work->here_zone);
    work->here_zone = here;
    r = zone_relation(hzd, here, work->next_zone);
    if (goal != work->route_goal || r <= 0) {
        work->route_goal = goal;
        if (zone_relation(hzd, here, goal) < 2) {
            work->next = work->goal;
            work->next_zone = goal;
            vec_sub(&work->next, &ctrl->pos, &d);
            work->f19B4 = vec_dir(&d);
            return -1;
        }
        z = zone_step(hzd, here, goal, &ctrl->pos);
        zone = &hzd->hzm->zones[z];
        work->next.vx = zone->x;
        work->next.vy = zone->y;
        work->next.vz = zone->z;
        z &= 0xFF;
        work->next_zone = z | z << 8;
    }
    vec_sub(&work->next, &work->ctrl.pos, &d);
    return vec_dir(&d);
}

// The heading of the next step towards the goal into f19B4 (the route forgotten each 32 frames of the step): 1 when the
// goal is next door.
int ninjthnk_route_dir(ninja_work *work)
{
    if (!(work->step_time & 0x1F)) {
        work->here_zone = -1;
        work->route_goal = -1;
        ninjthnk_route_step(work);
    }
    work->f19B4 = ninjthnk_route_step(work);
    return work->f19B4 < 0;
}

// As ninjthnk_route_dir.
int ninjthnk_route_dir_2(ninja_work *work)
{
    if (!(work->step_time & 0x1F)) {
        work->here_zone = -1;
        work->route_goal = -1;
        ninjthnk_route_step(work);
    }
    work->f19B4 = ninjthnk_route_step(work);
    return work->f19B4 < 0;
}

// 1 when the goal is within r along x and z; else 0, facing it (f19B4).
int ninjthnk_goal_within(ninja_work *work, int r)
{
    SVECTOR d;
    int dx;
    int dz;

    d.vx = dx = work->goal.vx - work->ctrl.pos.vx;
    d.vz = dz = work->goal.vz - work->ctrl.pos.vz;
    if (dx > -r && dx < r && dz > -r && dz < r) {
        return 1;
    }
    work->f19B4 = vec_dir(&d);
    return 0;
}

// 1 if the zones a and b are one of the pairs 10 and 16, 13 and 45.
int ninjthnk_zone_pair(int a, int b)
{
    short *p;
    int t;
    int i;

    if (b < a) {
        t = a;
        a = b;
        b = t;
    }
    p = ninjthnk_zone_pairs;
    for (i = 0; i < 2; i++) {
        if (a == p[0] && b == p[1]) {
            return 1;
        }
        p += 2;
    }
    return 0;
}

// Point k of route n counted over all the routes.
int ninjthnk_point_index(ninja_route *routes, int n, int k)
{
    int sum;
    int i;

    sum = 0;
    for (i = 0; i < n; i++) {
        sum += routes->n;
        routes++;
    }
    return sum + k;
}

// The route and point of a point counted over all the routes.
void ninjthnk_point_of(ninja_route *routes, int k, short *route, short *point)
{
    int r;
    int left;

    left = k;
    r = -1;
    while (left >= 0) {
        k = left;
        r++;
        left = k - routes->n;
        routes++;
    }
    *route = r;
    *point = k;
}

// The goal: a point linked to the current one (ninjthnk_links), picked by the frame count and chance.
// Not built: kept as assembly until it matches (open-items.md).
void ninjthnk_goal_linked(ninja_work *work)
{
    signed char *l;
    signed char *p;
    int at;
    int i;
    int n;
    int c;

    l = ninjthnk_links[0].links;
    at = ninjthnk_point_index(work->routes, work->route, work->point);
    for (i = 0; i < 20; i++, l += 4) {
        if (ninjthnk_links[i].at == at) {
            n = 1;
            if (l[0] >= 0) {
                p = &ninjthnk_links[i].links[1];
            more:
                if (n < 3) {
                    c = *p++;
                    n++;
                    if (c >= 0) {
                        goto more;
                    }
                }
            }
            ninjthnk_point_of(work->routes, l[(gv_frame_count + rand_below(8)) % --n], &work->route,
                              &work->point);
            work->goal = work->routes[work->route].points[work->point];
            return;
        }
    }
}

// The attack for the player's place: within 1,000 and a quarter of the heading, 13 or 16 by the frame (0 if a wall is
// between); within 2,000 and an eighth, 18 with a wall between, else 12; else 0.
int ninjthnk_pick_attack(ninja_work *work)
{
    control *ctrl;

    ctrl = &work->ctrl;
    if (work->player_dist < 1000 && angle_dist(work->ctrl.rot.vy, work->player_dir) < 1024) {
        if (line_test(work->ctrl.map->hzd, &gamed_player_pos, &ctrl->pos, 15, 2)) {
            return 0;
        }
        if (gv_frame_count & 1) {
            return 13;
        }
        return 16;
    }
    if (work->player_dist < 2000 && angle_dist(ctrl->rot.vy, work->player_dir) < 512) {
        if (line_test(ctrl->map->hzd, &gamed_player_pos, &ctrl->pos, 15, 2)) {
            return 18;
        }
        return 12;
    }
    return 0;
}

// What a hit does to the thinking (mode 7: 2 to the spots c and step 5; 1, 3 and 4 step 23); with no hit, mode 9 step
// 29 while the chaff is up (GM_GameStatus 0x1; not in steps 3 and 4). 1 on any hit or that change.
int ninjthnk_hit_a(ninja_work *work)
{
    int h;

    h = work->hit_now;
    if (h) {
        switch (h) {
        case 2:
            ninjthnk_goal_spots_c(work);
            work->mode = 7;
            work->step = 5;
            work->hit_last = h;
            break;
        case 1:
            work->mode = 7;
            work->step = 23;
            work->hit_last = h;
            break;
        case 3:
        case 4:
            work->mode = 7;
            work->step = 23;
            work->hit_last = 3;
            break;
        }
        return 1;
    }
    if (work->step == 3 || work->step == 4) {
        return 0;
    }
    if (!(GM_GameStatus & 1)) {
        return 0;
    }
    work->mode = 9;
    work->step = 29;
    return 1;
}

// As ninjthnk_hit_a: 2 to a random point and step 5; 6 step 34.
int ninjthnk_hit_b(ninja_work *work)
{
    if (work->hit_now) {
        switch (work->hit_now) {
        case 2:
            ninjthnk_random_point(work);
            work->mode = 7;
            work->step = 5;
            work->hit_last = 2;
            break;
        case 1:
            work->mode = 7;
            work->step = 23;
            work->hit_last = 1;
            break;
        case 3:
        case 4:
            work->mode = 7;
            work->step = 23;
            work->hit_last = 3;
            break;
        case 6:
            work->mode = 7;
            work->step = 34;
            work->hit_last = 6;
            break;
        }
        return 1;
    }
    if (work->step == 3 || work->step == 4) {
        return 0;
    }
    if (!(GM_GameStatus & 1)) {
        return 0;
    }
    work->mode = 9;
    work->step = 29;
    return 1;
}

// As ninjthnk_hit_b, 2 to mode 4 step 10.
int ninjthnk_hit_c(ninja_work *work)
{
    if (work->hit_now) {
        switch (work->hit_now) {
        case 2:
            work->mode = 4;
            work->step = 10;
            work->hit_last = 2;
            break;
        case 1:
            work->mode = 7;
            work->step = 23;
            work->hit_last = 1;
            break;
        case 3:
        case 4:
            work->mode = 7;
            work->step = 23;
            work->hit_last = 3;
            break;
        case 6:
            work->mode = 7;
            work->step = 34;
            work->hit_last = 6;
            break;
        }
        return 1;
    }
    if (work->step == 3 || work->step == 4) {
        return 0;
    }
    if (!(GM_GameStatus & 1)) {
        return 0;
    }
    work->mode = 9;
    work->step = 29;
    return 1;
}

// As ninjthnk_hit_b with the hits counted (ninjthnk_hits: 3 and 4 add one, 1 and 2 clear), 2 to the far spot of c;
// hit_last left as it is.
int ninjthnk_hit_d(ninja_work *work)
{
    if (work->hit_now) {
        switch (work->hit_now) {
        case 2:
            ninjthnk_hits = 0;
            ninjthnk_goal_spots_c_far(work);
            work->mode = 7;
            work->step = 5;
            break;
        case 1:
            work->mode = 7;
            ninjthnk_hits = 0;
            work->step = 23;
            break;
        case 3:
        case 4:
            work->mode = 7;
            work->step = 23;
            ninjthnk_hits++;
            break;
        case 6:
            work->mode = 7;
            work->step = 34;
            break;
        }
        return 1;
    }
    if (work->step == 3 || work->step == 4) {
        return 0;
    }
    if (!(GM_GameStatus & 1)) {
        return 0;
    }
    work->mode = 9;
    work->step = 29;
    return 1;
}

// As ninjthnk_hit_d without 6 and the no-hit case, every hit to step 23.
void ninjthnk_hit_e(ninja_work *work)
{
    switch (work->hit_now) {
    case 2:
        ninjthnk_hits = 0;
        ninjthnk_goal_spots_c_far(work);
        work->mode = 7;
        work->step = 23;
        break;
    case 1:
        work->mode = 7;
        ninjthnk_hits = 0;
        work->step = 23;
        break;
    case 3:
    case 4:
        work->mode = 7;
        work->step = 23;
        ninjthnk_hits++;
        break;
    }
}

// The meeting: counts cleared, alert 4, scene 0, voice 0; from frame 11, once no stream plays, scene 2, the goal away
// and mode 0 step 24 (phase 3). Meanwhile action 9 facing the player, 21 at 80, 9 again from 207.
void ninjthnk_meet(ninja_work *work)
{
    int t;

    t = work->step_time;
    if (t == 0) {
        ninjthnk_taunt_time = 0;
        ninjthnk_c5BAC = 0;
        ninjthnk_hits = 0;
        ninjthnk_lines = 0;
        ninjthnk_c5BB8 = 0;
        stagesnd_alert(4);
        cine_ctl_start(1, 60000);
        GM_GameStatus |= 0x100A2040;
        VoxStream(work->sounds[0], 0);
        ninja_set_scene(0);
        work->f19B4 = work->player_dir;
    }
    if (t >= 11 && strctrl_status() == -1) {
        ninja_set_scene(2);
        cine_ctl_stop();
        GM_GameStatus &= ~0x100A2040;
        work->route = 0;
        work->point = -1;
        work->mode_time = 0;
        ninjthnk_goal_away(work);
        work->phase = 3;
        work->mode = 0;
        work->step = 24;
        work->mode_time = 0;
        work->step_time = 0;
        return;
    }
    if (t < 80) {
        work->action = 9;
        work->f19B4 = work->player_dir;
    } else if (t == 80) {
        work->action = 21;
    } else if (t >= 207) {
        work->action = 9;
    }
    work->step_time++;
}

// A later meeting: voice 1 facing the player, action 7 until frame 11 and the stream's end; then as ninjthnk_meet's end
// without the camera, step 23 (phase 1).
void ninjthnk_meet_again(ninja_work *work)
{
    if (work->step_time == 0) {
        VoxStream(work->sounds[1], 0);
        work->f19B4 = work->player_dir;
    }
    if (work->step_time >= 11 && strctrl_status() == -1) {
        GM_GameStatus &= ~0x100A2040;
        work->route = 0;
        work->point = -1;
        work->mode_time = 0;
        ninjthnk_goal_away(work);
        work->phase = 1;
        work->mode = 0;
        work->step = 23;
        work->mode_time = 0;
        work->step_time = 0;
        return;
    }
    work->action = 7;
    work->step_time++;
}

int ninjthnk_yes(ninja_work *work)
{
    return 1;
}

int ninjthnk_yes_2(ninja_work *work)
{
    return 1;
}

// Step: the two copies made at frames 4 and 5 (ninjact_copy_new, 1 and 2), facing the player until 6, then shown on one
// frame in three (f19C0 4); action 7 for 21 frames.
int ninjthnk_step_copies(ninja_work *work)
{
    SVECTOR *pos;

    pos = &work->ctrl.pos;
    if (work->step_time == 5) {
        work->copies[1] = ninjact_copy_new(work->ctrl.name, GM_CurrentMap, pos, 2);
    } else if (work->step_time == 4) {
        work->copies[0] = ninjact_copy_new(work->ctrl.name, GM_CurrentMap, pos, 1);
    }
    if (work->step_time >= 6) {
        work->f19C0 |= 4;
    } else {
        work->f19B4 = work->player_dir;
    }
    if (work->step_time >= 21) {
        return 1;
    }
    work->action = 7;
    work->step_time++;
    return 0;
}

// Step: action 25, then 28 from frame 71; done at 161.
int ninjthnk_step_hold(ninja_work *work)
{
    if (++work->step_time == 1) {
        work->action = 25;
        return 0;
    }
    if (work->step_time >= 71) {
        work->action = 28;
    }
    return work->step_time >= 161;
}

// Step: the 'b' option's script and action 25 at first, voice 18 at 60, the sphere (p_sphere_new) at 70, action 28 from
// 71; done from 161 once no stream plays (the sphere's state 3).
int ninjthnk_step_sphere(ninja_work *work)
{
    if (++work->step_time == 1) {
        work->f1A14 = 1;
        work->action = 25;
        if (work->opt_b < 0) {
            return 0;
        }
        GCL_ExecProc(work->opt_b, 0);
        return 0;
    }
    if (work->step_time == 60 && strctrl_status() == -1 && !gamed_over_state && var_link[11] > 0) {
        VoxStream(work->sounds[18], 0);
    }
    if (work->step_time == 70) {
        work->sphere_state = 1;
        p_sphere_new(&work->body.head, &work->sphere_state);
    }
    if (work->step_time >= 71) {
        work->action = 28;
    }
    if (work->step_time < 161) {
        return 0;
    }
    if (strctrl_status() != -1) {
        return 0;
    }
    work->sphere_state = 3;
    return 1;
}

// Step: for 10 frames 100 a frame sideways (a quarter turn one way for copy 1 (f7D8), the other way else), action 7
// until ninjthnk_c75D4 is 1.
int ninjthnk_step_slide(ninja_work *work)
{
    control *ctrl;
    SVECTOR d;
    int dir;

    ctrl = &work->ctrl;
    if (work->step_time < 10) {
        if (work->f7D8 == 1) {
            dir = work->ctrl.rot.vy + 1024;
        } else {
            dir = work->ctrl.rot.vy - 1024;
        }
        vec_from_dir(dir & 0xFFF, 100, &d);
        ctrl->pos.vx += d.vx;
        ctrl->pos.vz += d.vz;
    }
    if (ninjthnk_c75D4 == 1) {
        return 1;
    }
    work->action = 7;
    work->step_time++;
    return 0;
}

// Step: done when the goal is within 500.
int ninjthnk_step_near(ninja_work *work)
{
    work->step_time++;
    return ninjthnk_goal_within(work, 500);
}

// Step: facing the goal, action 1 (a jump to it) at first; done after 300 frames or when the move ends.
int ninjthnk_step_jump(ninja_work *work)
{
    ninjthnk_goal_within(work, 100);
    if (work->step_time == 0) {
        work->action = 1;
        work->step_time++;
        return 0;
    }
    if (++work->step_time > 300) {
        return 1;
    }
    return work->f19A8;
}

// Step: a jump to one side (ninjthnk_goal_aside, ninjthnk_jump_side) at first, facing f1B28 the next frame; done after
// 300 frames or when the move ends.
int ninjthnk_step_jump_aside(ninja_work *work)
{
    if (work->step_time == 0) {
        work->f1B28 = -1;
        ninjthnk_jump_side(work, ninjthnk_goal_aside(work));
        work->step_time++;
        return 0;
    }
    if (work->step_time == 1) {
        work->f19B4 = work->f1B28;
    }
    if (++work->step_time > 300) {
        return 1;
    }
    return work->f19A8;
}

// Step: action 5 (a leap); done from frame 61 when the move ends.
int ninjthnk_step_leap(ninja_work *work)
{
    if (work->step_time == 0) {
        work->action = 5;
    }
    if (work->step_time >= 61 && work->body.head.action_state) {
        return 1;
    }
    work->step_time++;
    return 0;
}

// Step: action 6 (a short leap); done at frame 61 or when the move ends.
int ninjthnk_step_leap_short(ninja_work *work)
{
    if (work->step_time == 0) {
        work->action = 6;
    }
    if (work->step_time >= 61) {
        printf(" korekorekor\n");
        return 1;
    }
    if (work->body.head.action_state) {
        return 1;
    }
    work->step_time++;
    return 0;
}

// Step: appearing (action 7 for 12 frames, camouflage 7-15, put by the player at 10, facing at 11); past frame 15 (20
// on difficulty 0) step 32 with f19DC set, else 19 or 20 (gamed_flags 0x1060), f19DC by the frame (above 0, life < 41).
void ninjthnk_step_appear(ninja_work *work)
{
    int limit;

    if (work->step_time < 12) {
        work->action = 7;
    }
    if (work->step_time >= 7 && work->step_time <= 15) {
        work->f19C0 |= 2;
    }
    if (work->step_time == 10) {
        ninjthnk_goal_by_player(work);
        work->ctrl.pos = work->goal;
    } else if (work->step_time == 11) {
        work->ctrl.rot.vy = work->player_dir;
        work->ctrl.turn.vy = work->player_dir;
    }
    switch (var_link[1]) {
    case 1:
        limit = 15;
        break;
    case 2:
    case 3:
        limit = 15;
        break;
    default:
        limit = 20;
        break;
    }
    if (work->step_time > limit) {
        if (work->f19DC) {
            work->step = 32;
            work->f19DC = 0;
            work->step_time = 0;
            return;
        }
        if (gamed_flags & 0x1060) {
            work->step = 19;
        } else {
            work->step = 20;
        }
        if (var_link[1] > 0) {
            if (work->life < 41) {
                work->f19DC = gv_frame_count % 2;
                printf(" d_count = %d \n", work->f19DC);
            }
        } else {
            work->f19DC = 0;
        }
        work->step_time = 0;
    }
    work->step_time++;
}

// Step: a short leap to beside the player (ninjthnk_goal_by_player); done from frame 31 when the move ends.
int ninjthnk_step_leap_by_player(ninja_work *work)
{
    if (work->step_time == 0) {
        ninjthnk_goal_by_player(work);
        work->action = 6;
    }
    if (work->step_time >= 31 && work->body.head.action_state) {
        return 1;
    }
    work->step_time++;
    return 0;
}

// Step: action 5; at frame 30 the player's item (a kind with bit 2) and weapon (bit 0x200) taken, the scene's camera
// (5) while the game goes on, and the screen's bars (cine_ctl_start). Done when the move ends.
int ninjthnk_step_disarm(ninja_work *work)
{
    if (work->step_time == 0) {
        work->action = 5;
    }
    if (work->step_time == 30) {
        if (item_kinds[D_800B7534.item] & 2) {
            D_800B7534.item = -1;
        }
        if (weapon_kinds[D_800B7534.weapon] & 0x200) {
            D_800B7534.weapon = -1;
        }
        if (!gamed_over_state && var_link[11] > 0) {
            GM_GameStatus |= 0x100A2040;
            ninja_set_scene(5);
        }
        cine_ctl_start(0, 60000);
    }
    if (work->body.head.action_state) {
        return 1;
    }
    work->step_time++;
    return 0;
}

// Step: a leap (action 5) to the spots c; done from frame 61 when the move ends.
int ninjthnk_step_leap_c(ninja_work *work)
{
    if (work->step_time == 0) {
        ninjthnk_goal_spots_c(work);
        work->action = 5;
    }
    if (work->step_time >= 61 && work->body.head.action_state) {
        return 1;
    }
    work->step_time++;
    return 0;
}

// Step: a jump (action 1) to a random point; done when the move ends.
int ninjthnk_step_jump_random(ninja_work *work)
{
    if (work->step_time == 0) {
        ninjthnk_random_point(work);
    }
    ninjthnk_goal_within(work, 100);
    if (work->step_time == 0) {
        work->action = 1;
        work->step_time++;
        return 0;
    }
    work->step_time++;
    return work->body.head.action_state;
}

// Step: done when the move ends, or from frame 121 (not counted here).
int ninjthnk_step_wait(ninja_work *work)
{
    if (work->step_time >= 121) {
        return 1;
    }
    return work->f19A8;
}

// Step: action 25 at first; done after 300 frames or when the move ends.
int ninjthnk_step_hold_25(ninja_work *work)
{
    if (++work->step_time == 1) {
        work->action = 25;
        return 0;
    }
    if (work->step_time > 300) {
        return 1;
    }
    return work->f19A8;
}

// As ninjthnk_step_hold_25.
int ninjthnk_step_hold_25_2(ninja_work *work)
{
    if (++work->step_time == 1) {
        work->action = 25;
        return 0;
    }
    if (work->step_time > 300) {
        return 1;
    }
    return work->f19A8;
}

// Step: action 26 with voice 17 at first; on a hit step 23, with the chaff nearly gone (chaff_time under 90) step 28,
// the stream stopped: then 1.
int ninjthnk_step_taunt(ninja_work *work)
{
    if (work->hit_now) {
        GM_StreamPlayStop();
        work->step = 23;
        return 1;
    }
    if (chaff_time < 90) {
        GM_StreamPlayStop();
        work->step = 28;
        return 1;
    }
    if (work->step_time == 0 && strctrl_status() == -1 && !gamed_over_state && var_link[11] > 0) {
        VoxStream(work->sounds[17], 0);
    }
    work->action = 26;
    work->step_time++;
    return 0;
}

// Step: action 27 while the chaff is up (GM_GameStatus 0x1); then 1.
int ninjthnk_step_wait_status(ninja_work *work)
{
    if (!(GM_GameStatus & 1)) {
        return 1;
    }
    work->action = 27;
    work->step_time++;
    return 0;
}

// Step: action 25, blasts at parts 4, 7, 12 and 1 at frames 50, 60, 65 and 69; done after 300 or when the move ends.
int ninjthnk_step_blasts(ninja_work *work)
{
    int t;

    t = ++work->step_time;
    if (t == 1) {
        work->action = 25;
        return 0;
    }
    if (t == 50) {
        blast_new(&work->body.head.objs->parts[4].world, blast_settings[0]);
    }
    if (t == 60) {
        blast_new(&work->body.head.objs->parts[7].world, blast_settings[0]);
    }
    if (t == 65) {
        blast_new(&work->body.head.objs->parts[12].world, blast_settings[0]);
    }
    if (t == 69) {
        blast_new(&work->body.head.objs->parts[1].world, blast_settings[0]);
    }
    if (work->step_time > 300) {
        return 1;
    }
    return work->f19A8;
}

// Step: action 22 for 30 frames.
int ninjthnk_step_22(ninja_work *work)
{
    work->step_time++;
    work->action = 22;
    return work->step_time > 30;
}

// Step: a voice at frame 0 if no stream plays, by ninjthnk_lines: 7, 8, 9, 4, 12, 7, then 12 and 7 in turn; done from
// frame 61 once no stream plays.
int ninjthnk_step_line(ninja_work *work)
{
    int n;

    n = 7;
    if (work->step_time == 0 && strctrl_status() == -1) {
        switch (ninjthnk_lines) {
        case 2:
            n = 9;
            break;
        case 3:
            n = 4;
            break;
        case 4:
            n = 12;
            break;
        case 0:
        case 5:
            n = 7;
            break;
        case 1:
        case 6:
            n = 8;
            break;
        }
        if (!gamed_over_state && var_link[11] > 0) {
            VoxStream(work->sounds[n], 0);
        }
        if (++ninjthnk_lines >= 6) {
            ninjthnk_lines = 4;
        }
    } else if (work->step_time >= 61 && strctrl_status() == -1) {
        return 1;
    }
    work->step_time++;
    return 0;
}

int ninjthnk_step_count(ninja_work *work)
{
    return work->step_time++;
}

// Step: the stream stopped at first; done after 300 frames, from 121 when the pose is 0, or when the move ends.
int ninjthnk_step_quiet(ninja_work *work)
{
    if (work->step_time == 0) {
        GM_StreamPlayStop();
        work->step_time++;
        return 0;
    }
    if (++work->step_time > 300) {
        return 1;
    }
    if (work->step_time >= 121 && work->pose == 0) {
        return 1;
    }
    return work->f19A8;
}

int ninjthnk_goal_pad(ninja_work *work)
{
    int k;

    k = work->goal.pad;
    return k & 0x1F;
}

// Step: towards the player through the zones: 2 when the zones here and next are a pair (ninjthnk_zone_pair), else 1
// once next door.
int ninjthnk_step_chase(ninja_work *work)
{
    int r;
    int here;

    ninjthnk_goal_player(work);
    r = ninjthnk_route_dir(work);
    here = (unsigned char)work->here_zone;
    work->step_time++;
    if (ninjthnk_zone_pair(here, (unsigned char)work->next_zone)) {
        return 2;
    }
    return r;
}

// Step: facing the player; every 16 frames of 32, done (1) when the player's zone is next door or nearer.
int ninjthnk_step_watch(ninja_work *work)
{
    ninjthnk_goal_player(work);
    if (work->step_time & 0x10) {
        work->here_zone = zone_locate(work->ctrl.map->hzd, &work->ctrl.pos, -1);
        if (zone_relation(work->ctrl.map->hzd, work->here_zone, work->goal_zone) >= 2) {
            return 1;
        }
    }
    work->f19B4 = work->player_dir;
    work->step_time++;
    return 0;
}

// Step: towards the goal through the zones, as ninjthnk_step_chase.
int ninjthnk_step_go(ninja_work *work)
{
    int r;
    int here;

    r = ninjthnk_route_dir_2(work);
    here = (unsigned char)work->here_zone;
    work->step_time++;
    if (ninjthnk_zone_pair(here, (unsigned char)work->next_zone)) {
        return 2;
    }
    return r;
}

// Step: facing the goal; done within 300 of it.
int ninjthnk_step_face_goal(ninja_work *work)
{
    SVECTOR d;

    vec_sub(&work->goal, &work->ctrl.pos, &d);
    d.vy = 0;
    work->f19B4 = vec_dir(&d);
    if (vec_length(&d) < 300) {
        return 1;
    }
    work->step_time++;
    return 0;
}

// Step: towards the goal through the zones (2 for a pair); next door, the goal moved on towards the player's zone
// (ninjthnk_goal_far_link): 0 if under 3 steps, else 1 (also when not moved).
int ninjthnk_step_go_on(ninja_work *work)
{
    int r;
    int steps;

    r = ninjthnk_route_dir_2(work);
    work->step_time++;
    if (ninjthnk_zone_pair((unsigned char)work->here_zone, (unsigned char)work->next_zone)) {
        return 2;
    }
    if (r) {
        steps = ninjthnk_goal_far_link(work, gamed_player_zone);
        if (steps < 0 || steps >= 3) {
            return 1;
        }
    }
    return 0;
}

// Step: a leap (action 5) to the spots a, the camouflage from frame 11; done at 61.
int ninjthnk_step_leap_a(ninja_work *work)
{
    if (work->step_time == 0) {
        ninjthnk_goal_spots_a(work);
        work->action = 5;
    }
    if (work->step_time >= 11) {
        work->f19C0 |= 2;
    }
    if (work->step_time >= 61) {
        return 1;
    }
    work->step_time++;
    return 0;
}

// Step: hidden by the camouflage, facing the player at first (ninjthnk_c5BB8 counting); done after 150 frames
// (difficulty 1), 90 (2 and 3) or 450.
int ninjthnk_step_hide(ninja_work *work)
{
    int limit;

    if (work->step_time == 0) {
        work->f19B4 = work->player_dir;
        ninjthnk_c5BB8++;
    }
    work->f19C0 |= 2;
    switch (var_link[1]) {
    case 1:
        limit = 150;
        break;
    case 2:
    case 3:
        limit = 90;
        break;
    default:
        limit = 450;
        break;
    }
    if (work->step_time > limit) {
        return 1;
    }
    work->step_time++;
    return 0;
}

// Step: action 8 facing the player; done within 2,000 of the player.
int ninjthnk_step_close_in(ninja_work *work)
{
    work->action = 8;
    work->f19B4 = work->player_dir;
    if (work->player_dist < 2000) {
        return 1;
    }
    work->step_time++;
    return 0;
}

// Step: action 8 facing the player (f19DC counting the starts); after 15 frames (difficulty 1), 1 (2 and 3) or 60, mode
// 3 step 8.
void ninjthnk_step_guard_8(ninja_work *work)
{
    int limit;

    work->action = 8;
    work->f19B4 = work->player_dir;
    if (work->step_time == 0) {
        work->f19DC++;
    }
    switch (var_link[1]) {
    case 1:
        limit = 15;
        break;
    case 2:
    case 3:
        limit = 1;
        break;
    default:
        limit = 60;
        break;
    }
    if (work->step_time > limit) {
        work->mode = 3;
        work->step = 8;
        work->step_time = 0;
        return;
    }
    work->step_time++;
}

// Step: action 7 for 11 frames, then step 5.
void ninjthnk_step_7(ninja_work *work)
{
    work->action = 7;
    if (work->step_time >= 11) {
        work->step = 5;
        work->step_time = 0;
        return;
    }
    work->step_time++;
}

// Step: action 9 facing the player; an armed player, step 32; a hit ends it; beyond 4,000 mode 2 step 8; within 500, or
// 16 counts within 1,000, mode 6 step 15; after 15, 2 or 30 frames (by difficulty) the same within 1,000, else step 16.
void ninjthnk_step_face_off(ninja_work *work)
{
    int dist;
    int limit;

    work->f19B4 = work->player_dir;
    dist = work->player_dist;
    if (work->step_time == 0) {
        work->f19E0 = 0;
        work->f1A0C = 0;
    }
    if (D_800B7534.weapon != -1) {
        work->step = 32;
        work->step_time = 0;
        work->f1A0C = 1;
        return;
    }
    if (ninjthnk_hit_b(work)) {
        work->step_time = 0;
        work->mode_time = 0;
        work->f19B8 = 1;
        return;
    }
    if (dist > 4000) {
        work->mode = 2;
        work->step = 8;
        work->step_time = 0;
        return;
    }
    if (dist < 1000 && (!(gamed_flags & 0x1060) || !(gv_frame_count & 3))) {
        work->f19E0++;
    }
    if (dist < 500 || work->f19E0 >= 16) {
        work->mode = 6;
        work->step = 15;
        work->step_time = 0;
        return;
    }
    switch (var_link[1]) {
    case 1:
        limit = 15;
        break;
    case 2:
    case 3:
        limit = 2;
        break;
    default:
        limit = 30;
        break;
    }
    if (work->step_time > limit) {
        work->mode = 6;
        if (dist < 1000) {
            work->step = 15;
        } else {
            work->step = 16;
        }
        work->step_time = 0;
        return;
    }
    work->action = 9;
    work->step_time++;
}

// Step: action 9 facing the player, the mark shown over part 6 at first; a hit (ninjthnk_hit_b) ends the step; after 30
// frames, a random point and mode 1 step 26.
void ninjthnk_step_marked(ninja_work *work)
{
    work->f19B4 = work->player_dir;
    if (ninjthnk_hit_b(work)) {
        work->step_time = 0;
        work->mode_time = 0;
        work->f19B8 = 1;
        return;
    }
    if (work->step_time == 0) {
        mark_show(&work->body.head.objs->parts[6].world, 0);
    }
    if (work->step_time >= 31) {
        ninjthnk_random_point(work);
        work->mode = 1;
        work->step = 26;
        work->step_time = 0;
        return;
    }
    work->action = 9;
    work->step_time++;
}

// Step: as ninjthnk_step_face_off without the weapon, with ninjthnk_hit_d: beyond 3,000 mode 3 step 8; after 30 frames
// mode 6.
void ninjthnk_step_face_off_2(ninja_work *work)
{
    int dist;

    work->f19B4 = work->player_dir;
    dist = work->player_dist;
    if (work->step_time == 0) {
        work->f19E0 = 0;
    }
    if (ninjthnk_hit_d(work)) {
        work->step_time = 0;
        work->mode_time = 0;
        work->f19B8 = 1;
        return;
    }
    if (dist > 3000) {
        work->mode = 3;
        work->step = 8;
        work->step_time = 0;
        return;
    }
    if (dist < 1000 && (!(gamed_flags & 0x1060) || !(gv_frame_count & 3))) {
        work->f19E0++;
    }
    if (dist < 500 || work->f19E0 >= 16) {
        work->mode = 6;
        work->step = 15;
        work->step_time = 0;
        return;
    }
    if (work->step_time >= 31) {
        work->mode = 6;
        if (dist < 1000) {
            work->step = 15;
        } else {
            work->step = 16;
        }
        work->step_time = 0;
        return;
    }
    work->action = 9;
    work->step_time++;
}

// Step: action 8 facing the player; after 15 frames (difficulty 1), 5 (2 and 3) or 30 without gamed_flags 0x200, mode 5
// step 24; after 60, step 19.
void ninjthnk_step_guard_8b(ninja_work *work)
{
    int limit;

    work->action = 8;
    work->f19B4 = work->player_dir;
    switch (var_link[1]) {
    case 1:
        limit = 15;
        break;
    case 2:
    case 3:
        limit = 5;
        break;
    default:
        limit = 30;
        break;
    }
    if (work->step_time > limit && !(gamed_flags & 0x200)) {
        work->mode = 5;
        work->step = 24;
        work->step_time = 0;
        return;
    }
    if (work->step_time >= 61) {
        work->step = 19;
        work->step_time = 0;
        return;
    }
    work->step_time++;
}

// Step: action 7 facing the player for 11 frames.
int ninjthnk_step_7b(ninja_work *work)
{
    work->action = 7;
    work->f19B4 = work->player_dir;
    if (work->step_time >= 11) {
        return 1;
    }
    work->step_time++;
    return 0;
}

// Step: facing the player at first; done after 5 frames with the camouflage (difficulty 1), 1 with it (2 and 3) or 10.
int ninjthnk_step_vanish(ninja_work *work)
{
    int limit;

    if (work->step_time == 0) {
        work->f19B4 = work->player_dir;
    }
    switch (var_link[1]) {
    case 1:
        limit = 5;
        work->f19C0 |= 2;
        break;
    case 2:
    case 3:
        limit = 1;
        work->f19C0 |= 2;
        break;
    default:
        limit = 10;
        break;
    }
    if (work->step_time > limit) {
        return 1;
    }
    work->step_time++;
    return 0;
}

// Step: action 7 to frame 4 (difficulty 1), 1 (2 and 3) or 10; then 18 with gamed_flags 0x1060, 12 with a weapon in
// the player's hand, else 17. Done after 300 frames, or from 9 when the move ends.
int ninjthnk_step_attack(ninja_work *work)
{
    int limit;

    switch (var_link[1]) {
    case 1:
        limit = 4;
        break;
    case 2:
    case 3:
        limit = 1;
        break;
    default:
        limit = 10;
        break;
    }
    if (work->step_time <= limit) {
        work->action = 7;
    } else if (gamed_flags & 0x1060) {
        work->action = 18;
    } else if (D_800B7534.weapon != -1) {
        work->action = 12;
    } else {
        work->action = 17;
    }
    if (++work->step_time > 300) {
        return 1;
    }
    if (work->step_time >= 9) {
        return work->f19A8;
    }
    return 0;
}

// Step: action 18 with gamed_flags 0x1060, 13 with a weapon in the player's hand, else 16; done after 300 frames or
// when the move ends.
int ninjthnk_step_attack_2(ninja_work *work)
{
    if (gamed_flags & 0x1060) {
        work->action = 18;
    } else if (D_800B7534.weapon != -1) {
        work->action = 13;
    } else {
        work->action = 16;
    }
    if (++work->step_time == 1) {
        return 0;
    }
    if (work->step_time > 300) {
        return 1;
    }
    return work->f19A8;
}

// Step: action 18 with gamed_flags 0x1060, else 14; done after 300 frames or when the move ends.
int ninjthnk_step_kicks(ninja_work *work)
{
    if (work->step_time == 0) {
        if (gamed_flags & 0x1060) {
            work->action = 18;
        } else {
            work->action = 14;
        }
    }
    if (++work->step_time == 1) {
        return 0;
    }
    if (work->step_time > 300) {
        return 1;
    }
    return work->f19A8;
}

// As ninjthnk_step_kicks with 15.
int ninjthnk_step_run_kick(ninja_work *work)
{
    if (work->step_time == 0) {
        if (gamed_flags & 0x1060) {
            work->action = 18;
        } else {
            work->action = 15;
        }
    }
    if (++work->step_time == 1) {
        return 0;
    }
    if (work->step_time > 300) {
        return 1;
    }
    return work->f19A8;
}

// Step: action 16; done after 300 frames or when the move ends.
int ninjthnk_step_punch(ninja_work *work)
{
    work->action = 16;
    if (++work->step_time == 1) {
        return 0;
    }
    if (work->step_time > 300) {
        return 1;
    }
    return work->f19A8;
}

// As ninjthnk_step_punch with 17.
int ninjthnk_step_fly_kick(ninja_work *work)
{
    work->action = 17;
    if (++work->step_time == 1) {
        return 0;
    }
    if (work->step_time > 300) {
        return 1;
    }
    return work->f19A8;
}

// As ninjthnk_step_punch with 18.
int ninjthnk_step_jump_attack(ninja_work *work)
{
    work->action = 18;
    if (work->step_time == 0) {
        work->action = 18;
        work->step_time++;
        return 0;
    }
    if (++work->step_time > 300) {
        return 1;
    }
    return work->f19A8;
}

// As ninjthnk_step_punch with 19 (a second punch), facing the player at first and the goal the player.
int ninjthnk_step_punch_2(ninja_work *work)
{
    work->action = 19;
    if (work->step_time == 0) {
        work->step_time++;
        work->f19B4 = work->player_dir;
        ninjthnk_goal_player(work);
        return 0;
    }
    if (++work->step_time > 300) {
        return 1;
    }
    return work->f19A8;
}

// As ninjthnk_step_punch with 20 (the shot).
int ninjthnk_step_shoot(ninja_work *work)
{
    work->action = 20;
    if (++work->step_time == 1) {
        return 0;
    }
    if (work->step_time > 300) {
        return 1;
    }
    return work->f19A8;
}

// Step: the sphere (p_sphere_new) at first, action 28 for 31 frames.
int ninjthnk_step_sphere_2(ninja_work *work)
{
    if (work->step_time == 0) {
        work->sphere_state = 1;
        p_sphere_new(&work->body.head, &work->sphere_state);
    }
    if (work->step_time >= 31) {
        return 1;
    }
    work->action = 28;
    work->step_time++;
    return 0;
}

// Step: action 29 for 31, 16 or 11 frames by f19E0 (1, 2, else); voice 7 at frame 4 on each third f19DC.
int ninjthnk_step_29(ninja_work *work)
{
    switch (work->f19E0) {
    case 1:
        if (work->step_time >= 31) {
            return 1;
        }
        break;
    case 2:
        if (work->step_time >= 16) {
            return 1;
        }
        break;
    default:
        if (work->step_time >= 11) {
            return 1;
        }
        break;
    }
    if (work->step_time == 4 && work->f19DC % 3 == 0 && strctrl_status() == -1 && !gamed_over_state &&
        var_link[11] > 0) {
        VoxStream(work->sounds[7], 0);
    }
    work->action = 29;
    work->step_time++;
    return 0;
}

// Step: action 30 for 61, 46 or 31 frames by f19E0 (1, 2, else).
int ninjthnk_step_30(ninja_work *work)
{
    switch (work->f19E0) {
    case 1:
        if (work->step_time >= 61) {
            return 1;
        }
        break;
    case 2:
        if (work->step_time >= 46) {
            return 1;
        }
        break;
    default:
        if (work->step_time >= 31) {
            return 1;
        }
        break;
    }
    work->action = 30;
    work->step_time++;
    return 0;
}

// Step: action 8 facing the player, voice 6 at first; done on the second frame.
int ninjthnk_step_say_6(ninja_work *work)
{
    int t;

    t = work->step_time;
    if (t == 0 && strctrl_status() == -1 && !gamed_over_state && var_link[11] > 0) {
        VoxStream(work->sounds[6], 0);
    }
    if (t == 1) {
        return 1;
    }
    work->action = 8;
    work->f19B4 = work->player_dir;
    work->step_time++;
    return 0;
}

// Step: facing the player, voice 3 at frame 10; action 8, 10 at 100, 8 again from 205; from 131 once no stream plays,
// the camera back (scene 2) and the screen's bars off: done.
int ninjthnk_step_say_3(ninja_work *work)
{
    int t;

    t = work->step_time;
    if (t == 10 && !gamed_over_state && var_link[11] > 0) {
        VoxStream(work->sounds[3], 0);
    }
    if (t >= 131 && strctrl_status() == -1) {
        ninja_set_scene(2);
        GM_GameStatus &= ~0x100A2040;
        cine_ctl_stop();
        return 1;
    }
    work->f19B4 = work->player_dir;
    if (t < 100) {
        work->action = 8;
    } else if (t == 100) {
        work->action = 10;
    } else if (t >= 205) {
        work->action = 8;
    }
    work->step_time++;
    return 0;
}

// Step: voice 1 and the 'w' option's script at first; action 8 facing the player; done on the third frame.
int ninjthnk_step_say_1(ninja_work *work)
{
    if (work->step_time == 0) {
        if (strctrl_status() == -1 && !gamed_over_state && var_link[11] > 0) {
            VoxStream(work->sounds[1], 0);
        }
        if (work->opt_w >= 0) {
            GCL_ExecProc(work->opt_w, 0);
        }
    }
    if (work->step_time >= 2) {
        return 1;
    }
    work->action = 8;
    work->f19B4 = work->player_dir;
    work->step_time++;
    return 0;
}

// Step: the player's item and weapon taken and the scene's camera (7) at first, voice 12 at frame 30; action 8 facing
// the player; done from 31 once no stream plays.
int ninjthnk_step_disarm_7(ninja_work *work)
{
    if (work->step_time == 0) {
        if (item_kinds[D_800B7534.item] & 2) {
            D_800B7534.item = -1;
        }
        if (weapon_kinds[D_800B7534.weapon] & 0x200) {
            D_800B7534.weapon = -1;
        }
        if (!gamed_over_state && var_link[11] > 0) {
            GM_GameStatus |= 0x100A2040;
            ninja_set_scene(7);
        }
    }
    if (work->step_time == 30 && strctrl_status() == -1 && !gamed_over_state && var_link[11] > 0) {
        VoxStream(work->sounds[12], 0);
    }
    work->action = 8;
    work->f19B4 = work->player_dir;
    if (work->step_time >= 31 && strctrl_status() == -1) {
        return 1;
    }
    work->step_time++;
    return 0;
}

// Step: voice 14 at first; action 9 facing the player under the camouflage; done from 31 once no stream plays.
int ninjthnk_step_say_14(ninja_work *work)
{
    if (work->step_time == 0 && strctrl_status() == -1 && !gamed_over_state && var_link[11] > 0) {
        VoxStream(work->sounds[14], 0);
    }
    work->action = 9;
    work->f19B4 = work->player_dir;
    work->f19C0 |= 2;
    if (work->step_time >= 31 && strctrl_status() == -1) {
        return 1;
    }
    work->step_time++;
    return 0;
}

// Step: under the camouflage, a leap (action 5) to the spots a at first, the scene's camera (6) at 30; from 131 once no
// stream plays, the camera back (scene 1) and the bars off: done.
int ninjthnk_step_leap_away(ninja_work *work)
{
    work->f19C0 |= 2;
    if (work->step_time == 0) {
        ninjthnk_goal_spots_a(work);
        work->action = 5;
    }
    if (work->step_time == 30 && !gamed_over_state && var_link[11] > 0) {
        ninja_set_scene(6);
    }
    if (work->step_time >= 131 && strctrl_status() == -1) {
        ninja_set_scene(1);
        GM_GameStatus &= ~0x100A2040;
        cine_ctl_stop();
        return 1;
    }
    work->step_time++;
    return 0;
}

// Step: the item and weapon taken and the scene's camera (8) at first, voices 5 at 30 and 10 at 130; facing the player,
// action 24, then 23 from 131; from 231 once no stream plays, the camera back (scene 1) and the bars off: done.
int ninjthnk_step_disarm_8(ninja_work *work)
{
    if (work->step_time == 0) {
        if (item_kinds[D_800B7534.item] & 2) {
            D_800B7534.item = -1;
        }
        if (weapon_kinds[D_800B7534.weapon] & 0x200) {
            D_800B7534.weapon = -1;
        }
        if (!gamed_over_state && var_link[11] > 0) {
            GM_GameStatus |= 0x100A2040;
            ninja_set_scene(8);
        }
    }
    if (work->step_time == 30 && strctrl_status() == -1 && !gamed_over_state && var_link[11] > 0) {
        VoxStream(work->sounds[5], 0);
    }
    if (work->step_time == 130 && strctrl_status() == -1 && !gamed_over_state && var_link[11] > 0) {
        VoxStream(work->sounds[10], 0);
    }
    work->f19B4 = work->player_dir;
    if (work->step_time >= 131) {
        work->action = 23;
    } else {
        work->action = 24;
    }
    if (work->step_time >= 231 && strctrl_status() == -1) {
        ninja_set_scene(1);
        GM_GameStatus &= ~0x100A2040;
        cine_ctl_stop();
        return 1;
    }
    work->step_time++;
    return 0;
}

// Mode 8: the meetings (step 0 the first, 1 a later one).
void ninjthnk_steps_meet(ninja_work *work)
{
    switch (work->step) {
    case 0:
        ninjthnk_meet(work);
        break;
    case 1:
        ninjthnk_meet_again(work);
        break;
    }
}

// The face-off steps: 24 face off, 7 a jump aside then 24, 32 marked.
void ninjthnk_steps_face_off(ninja_work *work)
{
    switch (work->step) {
    case 24:
        ninjthnk_step_face_off(work);
        break;
    case 7:
        if (ninjthnk_step_jump_aside(work)) {
            work->step = 24;
            work->mode_time = 0;
            work->step_time = 0;
        }
        break;
    case 32:
        ninjthnk_step_marked(work);
        break;
    }
}

// Steps: 0 at once mode 7 step 24; 24 the face-off (ninjthnk_step_face_off_2), 36 voice 6 (a hit ends it), 5 a short
// leap to beside the player and 7 a jump aside, each then 24.
void ninjthnk_steps_a(ninja_work *work)
{
    switch (work->step) {
    case 0:
        if (ninjthnk_yes_2(work)) {
            work->mode = 7;
            work->step = 24;
            work->mode_time = 0;
            work->step_time = 0;
        }
        break;
    case 24:
        ninjthnk_step_face_off_2(work);
        break;
    case 36:
        if (ninjthnk_step_say_6(work)) {
            work->step = 24;
            work->step_time = 0;
        }
        if (ninjthnk_hit_d(work)) {
            work->step_time = 0;
            work->mode_time = 0;
            work->f19B8 = 1;
        }
        break;
    case 5:
        if (ninjthnk_step_leap_by_player(work)) {
            work->step = 24;
            work->step_time = 0;
        }
        break;
    case 7:
        if (ninjthnk_step_jump_aside(work)) {
            work->step = 24;
            work->mode_time = 0;
            work->step_time = 0;
        }
        break;
    }
}

// Steps: 0 to the spot by the far door then 5 a short leap, 23 action 22 for 150 frames; then mode 4 step 10.
void ninjthnk_steps_b(ninja_work *work)
{
    switch (work->step) {
    case 0:
        if (ninjthnk_yes(work)) {
            ninjthnk_goal_spot1(work);
            work->step = 5;
            work->step_time = 0;
        }
        break;
    case 5:
        if (ninjthnk_step_leap_short(work)) {
            work->step = 23;
            work->mode_time = 0;
            work->step_time = 0;
        }
        break;
    case 23:
        if (ninjthnk_step_count(work) >= 151) {
            work->mode = 4;
            work->step = 10;
            work->mode_time = 0;
            work->step_time = 0;
        } else {
            work->action = 22;
        }
        break;
    }
}

// Steps: 5 a leap to the spots c, 23 action 22 (to 0 after 150 frames or within 3,000), 0 the copies then the spots b,
// 3 a leap shown one frame in three then mode 2 step 8. A hit: mode 7 step 31, the copies ended.
void ninjthnk_steps_copies(ninja_work *work)
{
    switch (work->step) {
    case 5:
        if (ninjthnk_step_leap_c(work)) {
            work->step = 23;
            work->step_time = 0;
        }
        break;
    case 23:
        if (ninjthnk_step_count(work) >= 151 || work->player_dist < 3000) {
            work->step = 0;
            work->step_time = 0;
            return;
        }
        work->action = 22;
        break;
    case 0:
        if (ninjthnk_step_copies(work)) {
            ninjthnk_c75D4 = 1;
            ninjthnk_goal_spots_b(work);
            work->step = 3;
            work->step_time = 0;
            return;
        }
        break;
    case 3:
        work->f19C0 |= 4;
        if (ninjthnk_step_leap(work)) {
            work->mode = 2;
            work->step = 8;
            work->step_time = 0;
        }
        break;
    }
    if (work->hit_now) {
        work->mode = 7;
        work->step = 31;
        if (work->copies[0]) {
            GV_DestroyActor(work->copies[0]);
            work->copies[0] = 0;
        }
        if (work->copies[1]) {
            GV_DestroyActor(work->copies[1]);
            work->copies[1] = 0;
        }
        work->step_time = 0;
        work->mode_time = 0;
    }
}

// Step 0: actions 25 and 28 (ninjthnk_step_hold); then mode 1 step 6.
void ninjthnk_steps_hold(ninja_work *work)
{
    switch (work->step) {
    case 0:
        if (ninjthnk_step_hold(work)) {
            work->mode = 1;
            work->step = 6;
            work->step_time = 0;
            work->f19E0 = 0;
        }
        break;
    }
}

// Step 0: the sphere (ninjthnk_step_sphere); then the spots e and mode 1 step 5.
void ninjthnk_steps_sphere(ninja_work *work)
{
    switch (work->step) {
    case 0:
        if (ninjthnk_step_sphere(work)) {
            work->f19E0 = 0;
            work->f19DC = 0;
            ninjthnk_goal_spots_e(work);
            work->mode = 1;
            work->step = 5;
            work->step_time = 0;
        }
        break;
    }
}

// Steps: 23 quiet, then by the last hit (1: mode 5 step 5 within 1,200, else mode 3 step 8), life under 6 (phase 7) or
// 35; 28 hold then 35; 35 a voice line (action 22), then as hit 1; 5 a short leap then mode 3 step 8.
void ninjthnk_steps_c(ninja_work *work)
{
    switch (work->step) {
    case 23:
        if (ninjthnk_step_quiet(work)) {
            if (work->hit_last == 1) {
                if (work->player_dist < 1200) {
                    work->mode = 5;
                    work->step = 5;
                } else {
                    work->mode = 3;
                    work->step = 8;
                }
            } else if (work->life < 6) {
                work->phase = 7;
                work->mode = 0;
                work->step = 0;
            } else {
                work->step = 35;
            }
            work->step_time = 0;
        }
        break;
    case 28:
        if (ninjthnk_step_hold_25_2(work)) {
            work->step = 35;
            work->step_time = 0;
        }
        break;
    case 35:
        if (ninjthnk_step_line(work)) {
            if (work->player_dist < 1200) {
                work->mode = 5;
                work->step = 5;
            } else {
                work->mode = 3;
                work->step = 8;
            }
            work->step_time = 0;
        } else {
            work->action = 22;
        }
        break;
    case 5:
        if (ninjthnk_step_leap_short(work)) {
            work->mode = 3;
            work->step = 8;
            work->mode_time = 0;
            work->step_time = 0;
        }
        break;
    }
}

// Steps: 23 quiet (f1A08 1), then phase 7 mode 0 step 0 with life under 6, else 28; 29 the taunt (f1A08 1); 28 waiting
// out the chaff, then mode 5 step 5 within 1,200 of the player, else mode 3 step 8.
void ninjthnk_steps_d(ninja_work *work)
{
    switch (work->step) {
    case 23:
        work->f1A08 = 1;
        if (ninjthnk_step_quiet(work)) {
            if (work->life < 6) {
                work->phase = 7;
                work->mode = 0;
                work->step = 0;
            } else {
                work->step = 28;
            }
            work->step_time = 0;
        }
        break;
    case 29:
        work->f1A08 = 1;
        if (ninjthnk_step_taunt(work)) {
            work->step_time = 0;
        }
        break;
    case 28:
        if (ninjthnk_step_wait_status(work)) {
            if (work->player_dist < 1200) {
                work->mode = 5;
                work->step = 5;
            } else {
                work->mode = 3;
                work->step = 8;
            }
            work->mode_time = 0;
            work->step_time = 0;
        }
        break;
    }
}

// As ninjthnk_steps_d; after 28 a random point and mode 1 step 26.
void ninjthnk_steps_e(ninja_work *work)
{
    switch (work->step) {
    case 23:
        work->f1A08 = 1;
        if (ninjthnk_step_quiet(work)) {
            if (work->life < 6) {
                work->phase = 7;
                work->mode = 0;
                work->step = 0;
            } else {
                work->step = 28;
            }
            work->step_time = 0;
        }
        break;
    case 29:
        work->f1A08 = 1;
        if (ninjthnk_step_taunt(work)) {
            work->step_time = 0;
        }
        break;
    case 28:
        if (ninjthnk_step_wait_status(work)) {
            ninjthnk_random_point(work);
            work->mode = 1;
            work->step = 26;
            work->mode_time = 0;
            work->step_time = 0;
        }
        break;
    }
}

// As ninjthnk_steps_d, the camouflage on during the taunt; after 28 mode 4 step 10.
void ninjthnk_steps_f(ninja_work *work)
{
    switch (work->step) {
    case 23:
        work->f1A08 = 1;
        if (ninjthnk_step_quiet(work)) {
            if (work->life < 6) {
                work->phase = 7;
                work->mode = 0;
                work->step = 0;
            } else {
                work->step = 28;
            }
            work->step_time = 0;
        }
        break;
    case 29:
        work->f1A08 = 1;
        if (ninjthnk_step_taunt(work)) {
            work->step_time = 0;
        } else {
            work->f19C0 |= 2;
        }
        break;
    case 28:
        if (ninjthnk_step_wait_status(work)) {
            work->mode = 4;
            work->step = 10;
            work->mode_time = 0;
            work->step_time = 0;
        }
        break;
    }
}

// Steps: 23 quiet, then phase 7 under 6 life, mode 9 step 28 in chaff; a kind 3 hit the far spot c (mode 8 step 5) or
// by count mode 6 step 19 or 7, others mode 1 step 26; 34 then 7; 7 a jump aside, then mode 6 step 15 or 16, or mode 0.
void ninjthnk_steps_g(ninja_work *work)
{
    int n;

    switch (work->step) {
    case 23:
        if (ninjthnk_step_quiet(work)) {
            if (work->life < 6) {
                work->phase = 7;
                work->mode = 0;
                work->step = 0;
            } else if (GM_GameStatus & 1) {
                work->mode = 9;
                work->step = 28;
            } else if (work->hit_last == 3) {
                if (ninjthnk_hits == 0) {
                    ninjthnk_hits = 2;
                    ninjthnk_goal_spots_c_far(work);
                    work->mode = 8;
                    work->step = 5;
                } else if (work->life < 121) {
                    ninjthnk_goal_spots_c_far(work);
                    work->phase = 2;
                    work->mode = 8;
                    work->step = 5;
                } else {
                    work->f19DC++;
                    switch (var_link[1]) {
                    case 1:
                        n = 3;
                        break;
                    case 2:
                    case 3:
                        n = 2;
                        break;
                    default:
                        n = 4;
                        break;
                    }
                    if (work->f19DC % n == 0) {
                        work->mode = 6;
                        work->step = 19;
                    } else {
                        work->step = 7;
                    }
                }
            } else {
                ninjthnk_random_point(work);
                work->mode = 1;
                work->step = 26;
            }
            work->mode_time = 0;
            work->step_time = 0;
        }
        break;
    case 34:
        if (ninjthnk_step_quiet(work)) {
            work->step = 7;
            work->mode_time = 0;
            work->step_time = 0;
        }
        break;
    case 7:
        if (ninjthnk_step_jump_aside(work)) {
            if (work->player_dist < 1000) {
                work->mode = 6;
                work->step = 15;
            } else if (work->player_dist < 5000) {
                work->mode = 6;
                work->step = 16;
            } else if (work->f1A0C) {
                ninjthnk_random_point(work);
                work->mode = 1;
                work->step = 26;
            } else {
                work->mode = 0;
                work->step = 24;
            }
            work->mode_time = 0;
            work->step_time = 0;
        }
        break;
    case 5:
        if (ninjthnk_step_leap_short(work)) {
            ninjthnk_random_point(work);
            work->mode = 1;
            work->step = 26;
            work->mode_time = 0;
            work->step_time = 0;
        }
        break;
    }
}

// Steps: 23 quiet (kind 3 hits counted), then phase 7 under 6 life, mode 4 step 10 under 3 counts, else the far spot c;
// 34 then mode 4 step 10; 28 then phase 0 mode 3 step 8; 25 a jump, then phase 4 under 91 life, else mode 1 step 6.
void ninjthnk_steps_h(ninja_work *work)
{
    switch (work->step) {
    case 23:
        if (ninjthnk_step_quiet(work)) {
            if (work->hit_last == 3) {
                work->f19DC++;
            }
            if (work->life < 6) {
                work->phase = 7;
                work->mode = 0;
                work->step = 0;
            } else if (work->f19DC >= 3) {
                ninjthnk_goal_spots_c_far(work);
                work->mode = 8;
                work->phase = 0;
                work->step = 5;
            } else {
                work->mode = 4;
                work->step = 10;
            }
            work->mode_time = 0;
            work->step_time = 0;
        }
        break;
    case 34:
        if (ninjthnk_step_quiet(work)) {
            work->mode = 4;
            work->step = 10;
            work->mode_time = 0;
            work->step_time = 0;
        }
        break;
    case 28:
        if (ninjthnk_step_hold_25(work)) {
            work->mode = 3;
            work->phase = 0;
            work->step = 8;
            work->step_time = 0;
        }
        break;
    case 25:
        if (ninjthnk_step_jump_random(work)) {
            if (work->life < 91) {
                work->phase = 4;
                work->mode = 0;
                work->step = 0;
            } else {
                work->mode = 1;
                work->step = 6;
            }
            work->step_time = 0;
        }
        break;
    }
}

// Steps: 23 quiet (f1A08 1), then 28; 29 the taunt; 28 waiting out the chaff, then mode 8 step 38. The hits count
// cleared after 29 and 28.
void ninjthnk_steps_i(ninja_work *work)
{
    switch (work->step) {
    case 23:
        work->f1A08 = 1;
        if (ninjthnk_step_quiet(work)) {
            work->step = 28;
            work->mode_time = 0;
            work->step_time = 0;
        } else {
            work->f1A08 = 1;
        }
        break;
    case 29:
        work->f1A08 = 1;
        if (ninjthnk_step_taunt(work)) {
            ninjthnk_hits = 0;
            work->mode_time = 0;
            work->step_time = 0;
        }
        break;
    case 28:
        if (ninjthnk_step_wait_status(work)) {
            work->mode = 8;
            work->step = 38;
            ninjthnk_hits = 0;
            work->mode_time = 0;
            work->step_time = 0;
        }
        break;
    }
}

// Steps: 23 quiet, then mode 9 step 28 under chaff, step 7 under 2 hits, else the far spot c (mode 8 step 5); 34 then
// mode 0 step 24; 5 a short leap then mode 8 step 38; 7 a jump aside, then mode 0 step 36 with hits counted, else 38.
void ninjthnk_steps_j(ninja_work *work)
{
    switch (work->step) {
    case 23:
        if (ninjthnk_step_quiet(work)) {
            if (GM_GameStatus & 1) {
                work->mode = 9;
                work->step = 28;
            } else if (ninjthnk_hits < 2) {
                work->step = 7;
            } else {
                ninjthnk_goal_spots_c_far(work);
                work->mode = 8;
                work->step = 5;
            }
            work->mode_time = 0;
            work->step_time = 0;
        }
        break;
    case 34:
        if (ninjthnk_step_quiet(work)) {
            work->mode = 0;
            work->step = 24;
            work->mode_time = 0;
            work->step_time = 0;
        }
        break;
    case 5:
        if (ninjthnk_step_leap_short(work)) {
            work->mode = 8;
            work->step = 38;
            work->mode_time = 0;
            work->step_time = 0;
        }
        break;
    case 7:
        if (ninjthnk_step_jump_aside(work)) {
            if (!ninjthnk_hits) {
                work->mode = 8;
                work->step = 38;
            } else {
                work->mode = 0;
                work->step = 36;
            }
            work->mode_time = 0;
            work->step_time = 0;
        }
        break;
    }
}

// Steps: 23 action 23 for 30 frames then mode 0 step 5 (a hit: mode 7 step 25); 25 a jump, then mode 3 step 8 (phase 0)
// under 61 life, else mode 0 step 5; 29 the blasts, then the ninja ended; 31 action 7, then mode 6 step 14.
void ninjthnk_steps_k(ninja_work *work)
{
    switch (work->step) {
    case 23:
        if (ninjthnk_step_count(work) >= 31) {
            work->mode = 0;
            work->step = 5;
            work->step_time = 0;
            break;
        }
        work->action = 23;
        if (work->hit_now) {
            work->mode = 7;
            work->step = 25;
            work->step_time = 0;
            work->mode_time = 0;
        }
        break;
    case 25:
        if (ninjthnk_step_jump_random(work)) {
            if (work->life < 61) {
                work->mode = 3;
                work->phase = 0;
                work->step = 8;
            } else {
                work->mode = 0;
                work->step = 5;
            }
            work->mode_time = 0;
            work->step_time = 0;
        }
        break;
    case 29:
        if (ninjthnk_step_blasts(work)) {
            GV_DestroyActor(&work->head);
        }
        break;
    case 31:
        if (ninjthnk_step_7b(work)) {
            work->mode = 6;
            work->step = 14;
            work->step_time = 0;
        }
        break;
    }
}

// Steps: 23 until the move ends (ninjthnk_step_wait), then 29 the blasts and the ninja ended.
void ninjthnk_steps_end(ninja_work *work)
{
    switch (work->step) {
    case 23:
        if (ninjthnk_step_wait(work)) {
            work->step = 29;
            work->step_time = 0;
        }
        break;
    case 29:
        if (ninjthnk_step_blasts(work)) {
            GV_DestroyActor(&work->head);
        }
        break;
    }
}

// Steps: 23 quiet (f1A08 1), then from 3 counts of f19E0 the spot in the room's middle, mode 1 step 27 (f19B8 3) and
// the 'e' option's script while the game goes on; else the spots e and mode 1 step 5. 29 action 22.
void ninjthnk_steps_l(ninja_work *work)
{
    switch (work->step) {
    case 23:
        work->f1A08 = 1;
        if (ninjthnk_step_quiet(work)) {
            if (work->f19E0 >= 3) {
                ninjthnk_goal_spot2(work);
                work->step = 27;
                work->mode = 1;
                work->f19B8 = 3;
                if (work->opt_e >= 0 && !gamed_over_state && var_link[11] > 0) {
                    GCL_ExecProc(work->opt_e, 0);
                }
            } else {
                ninjthnk_goal_spots_e(work);
                work->mode = 1;
                work->step = 5;
            }
            work->step_time = 0;
        }
        break;
    case 29:
        ninjthnk_step_22(work);
        break;
    }
}

// Steps: 5 the disarming, then 36 voice 3 then mode 2 step 8 (phase 1); 38 voice 1 then a random point and mode 1 step
// 26 (phase 1, f1A0C 1).
void ninjthnk_steps_m(ninja_work *work)
{
    switch (work->step) {
    case 5:
        if (ninjthnk_step_disarm(work)) {
            work->step = 36;
            work->mode_time = 0;
            work->step_time = 0;
        }
        break;
    case 36:
        if (ninjthnk_step_say_3(work)) {
            work->phase = 1;
            work->mode = 2;
            work->step = 8;
            work->f19DC = 0;
            work->mode_time = 0;
            work->step_time = 0;
        }
        break;
    case 38:
        if (ninjthnk_step_say_1(work)) {
            ninjthnk_random_point(work);
            work->phase = 1;
            work->mode = 1;
            work->step = 26;
            work->f1A0C = 1;
            work->f19DC = 0;
            work->mode_time = 0;
            work->step_time = 0;
        }
        break;
    }
}

// Steps: 5 the disarming, 36 the disarming with voice 12, 37 voice 14, 38 a leap away; then mode 4 step 11.
void ninjthnk_steps_n(ninja_work *work)
{
    switch (work->step) {
    case 5:
        if (ninjthnk_step_disarm(work)) {
            work->step = 36;
            work->mode_time = 0;
            work->step_time = 0;
            work->f19DC = 0;
        }
        break;
    case 36:
        if (ninjthnk_step_disarm_7(work)) {
            work->step = 37;
            work->mode_time = 0;
            work->step_time = 0;
        }
        break;
    case 37:
        if (ninjthnk_step_say_14(work)) {
            work->step = 38;
            work->mode_time = 0;
            work->step_time = 0;
        }
        break;
    case 38:
        if (ninjthnk_step_leap_away(work)) {
            work->mode = 4;
            work->step = 11;
            work->mode_time = 0;
            work->step_time = 0;
        }
        break;
    }
}

// Steps: 5 the disarming, 36 voice 3; then mode 2 step 8.
void ninjthnk_steps_o(ninja_work *work)
{
    switch (work->step) {
    case 5:
        if (ninjthnk_step_disarm(work)) {
            work->step = 36;
            work->mode_time = 0;
            work->step_time = 0;
        }
        break;
    case 36:
        if (ninjthnk_step_say_3(work)) {
            work->mode = 2;
            work->step = 8;
            work->mode_time = 0;
            work->step_time = 0;
        }
        break;
    }
}

// Steps: 5 the disarming, 36 the disarming with voices 5 and 10; then mode 3 step 8.
void ninjthnk_steps_p(ninja_work *work)
{
    switch (work->step) {
    case 5:
        if (ninjthnk_step_disarm(work)) {
            work->step = 36;
            work->mode_time = 0;
            work->step_time = 0;
        }
        break;
    case 36:
        if (ninjthnk_step_disarm_8(work)) {
            work->mode = 3;
            work->step = 8;
            work->f19DC = 0;
            work->mode_time = 0;
            work->step_time = 0;
        }
        break;
    }
}

// Steps of a copy: 0 sliding aside, then the spots b and 5 a leap (shown on one frame in three); then mode 2 step 8.
void ninjthnk_steps_copy(ninja_work *work)
{
    switch (work->step) {
    case 0:
        if (ninjthnk_step_slide(work)) {
            ninjthnk_goal_spots_b(work);
            work->step = 5;
            work->step_time = 0;
        }
        break;
    case 5:
        work->f19C0 |= 4;
        if (ninjthnk_step_leap(work)) {
            work->mode = 2;
            work->step = 8;
            work->step_time = 0;
        }
        break;
    }
}

// Stalking: 26 through the zones to the goal (then 27, or 3 a jump over a pair), 27 facing it, 24 closing in (25, or 5
// by the spots c), 25 on (24, or 4 a jump), 4 and 5 leaps, then 24. Hits: kind 2 the spots c, step 5; 3 or 4 mode 7.
void ninjthnk_steps_stalk(ninja_work *work)
{
    switch (work->step) {
    case 26:
        switch (ninjthnk_step_go(work)) {
        case 1:
            work->step = 27;
            work->step_time = 0;
            break;
        case 2:
            ninjthnk_goal_next(work);
            work->step = 3;
            work->step_time = 0;
            break;
        }
        break;
    case 27:
        if (ninjthnk_step_face_goal(work)) {
            work->step = 24;
            work->step_time = 0;
        }
        break;
    case 24:
        // No argument here in the original: work is still in a0.
        if (((int (*)())ninjthnk_step_close_in)()) {
            if (ninjthnk_goal_far_link(work, gamed_player_zone) < 0) {
                ninjthnk_goal_spots_c(work);
                work->step = 5;
            } else {
                work->step = 25;
            }
            work->action = -1;
            work->step_time = 0;
        }
        break;
    case 25:
        // No argument here in the original: work is still in a0.
        switch (((int (*)())ninjthnk_step_go_on)()) {
        case 1:
            work->step = 24;
            work->step_time = 0;
            break;
        case 2:
            ninjthnk_goal_next(work);
            work->step = 4;
            work->step_time = 0;
            break;
        }
        break;
    case 3:
        if (ninjthnk_step_jump(work)) {
            ninjthnk_goal_restore(work);
            work->step = 26;
            work->step_time = 0;
        }
        break;
    case 4:
        if (ninjthnk_step_jump(work)) {
            work->step = 24;
            work->step_time = 0;
        }
        break;
    case 5:
        if (ninjthnk_step_leap(work)) {
            work->step = 24;
            work->step_time = 0;
        }
        break;
    }
    if (work->hit_now == 2) {
        ninjthnk_goal_spots_c(work);
        work->step = 5;
        work->action = -1;
        work->step_time = 0;
    } else if (work->hit_now == 3 || work->hit_now == 4) {
        work->mode = 7;
        work->step = 23;
        work->step_time = 0;
    }
}

// After 150 frames in the mode with the player unarmed, mode 2 step 8; else a point linked to the current one and the
// step for its kind (the goal's pad: 0 walk, 1 jump, 5 short leap), then the next point and facing it.
void ninjthnk_patrol_next(ninja_work *work)
{
    if (work->mode_time >= 151 && D_800B7534.weapon == -1) {
        work->mode = 2;
        work->step = 8;
        work->action = -1;
        work->mode_time = 0;
    } else {
        ninjthnk_goal_linked(work);
        switch (ninjthnk_goal_pad(work)) {
        case 0:
            work->step = 2;
            break;
        case 1:
            work->step = 3;
            break;
        case 5:
            work->step = 5;
            break;
        }
        ninjthnk_next_point(work);
        ninjthnk_goal_within(work, 500);
    }
    work->step_time = 0;
}

// Patrol: 26 through the zones to the goal (then 2, or 4 a jump), 2 the route (voices at points 20, 40; mode 5 step 8
// after 450 frames; an armed player seen in 3,000 after 150, mode 6 step 14 or 13), 3 a jump; hits by ninjthnk_hit_b.
void ninjthnk_steps_patrol(ninja_work *work)
{
    switch (work->step) {
    case 26:
        switch (ninjthnk_step_go(work)) {
        case 1:
            work->step = 2;
            work->step_time = 0;
            break;
        case 2:
            ninjthnk_goal_next(work);
            work->step = 4;
            work->step_time = 0;
            break;
        }
        break;
    case 4:
        if (ninjthnk_step_jump(work)) {
            ninjthnk_goal_restore(work);
            work->step = 26;
            work->step_time = 0;
        }
        break;
    case 2:
        if (ninjthnk_step_near(work)) {
            ninjthnk_patrol_next(work);
            if (++ninjthnk_c5BAC == 20) {
                ninjthnk_voice(work->sounds[2]);
            } else if (ninjthnk_c5BAC == 40) {
                ninjthnk_voice(work->sounds[1]);
                ninjthnk_c5BAC = 0;
            }
        }
        if (work->mode_time >= 451) {
            work->mode = 5;
            work->step = 8;
            work->step_time = 0;
        } else if (work->mode_time >= 151 && work->player_dist < 3000 && work->seen == 1 && D_800B7534.weapon != -1) {
            work->mode = 6;
            if (work->player_dist < 1500) {
                work->step = 14;
            } else {
                work->step = 13;
            }
            work->step_time = 0;
        }
        break;
    case 3:
        if (ninjthnk_step_jump(work)) {
            ninjthnk_patrol_next(work);
        }
        break;
    }
    if (ninjthnk_hit_b(work)) {
        if (work->hit_last == 3) {
            work->f1A0C = 0;
            work->step_time = 0;
        } else if (work->hit_last == 1) {
            work->step_time = 1;
        } else {
            work->step_time = 0;
        }
        work->action = -1;
    }
}

// Steps of the route: 2 walking, 3 a jump, 5 a short leap; then 6: after 300 frames in the mode, mode 4 step 10; else
// the step for the goal's kind, then the point after one linked to it. A hit of kind 3 or 4: mode 7 step 25.
void ninjthnk_steps_route(ninja_work *work)
{
    switch (work->step) {
    case 2:
        if (ninjthnk_step_near(work)) {
            work->step = 6;
            work->step_time = 0;
        }
        break;
    case 3:
        if (ninjthnk_step_jump(work)) {
            work->step = 6;
            work->step_time = 0;
        }
        break;
    case 5:
        if (ninjthnk_step_leap_short(work)) {
            work->step = 6;
            work->step_time = 0;
        }
        break;
    case 6:
        if (work->mode_time >= 301) {
            work->mode = 4;
            work->step = 10;
            work->mode_time = 0;
            return;
        }
        switch (ninjthnk_goal_pad(work)) {
        case 0:
            work->step = 2;
            break;
        case 1:
            work->step = 3;
            break;
        case 5:
            work->step = 5;
            break;
        }
        ninjthnk_goal_linked(work);
        ninjthnk_next_point(work);
        work->step_time = 0;
        break;
    }
    if (work->hit_now == 3 || work->hit_now == 4) {
        work->mode = 7;
        work->step = 25;
        work->step_time = 0;
        work->mode_time = 0;
    }
}

// The goal: the corner of the room away from the player's quarter.
void ninjthnk_goal_corner(ninja_work *work)
{
    if (gamed_player_pos.vx > -2000) {
        if (gamed_player_pos.vz > 2500) {
            work->goal = ninjthnk_corners[0];
            work->goal_zone = 0x2828;
        } else {
            work->goal = ninjthnk_corners[1];
            work->goal_zone = 0x1F1F;
        }
    } else {
        if (gamed_player_pos.vz > 2500) {
            work->goal = ninjthnk_corners[2];
            work->goal_zone = 0x0202;
        } else {
            work->goal = ninjthnk_corners[3];
            work->goal_zone = 0x4040;
        }
    }
}

// Steps of keeping away: to the corner away from the player (26 through the zones, 27 facing it, 24 waiting for the
// player within 3,000, 3 a jump over a pair).
void ninjthnk_steps_away(ninja_work *work)
{
    ninjthnk_goal_corner(work);
    switch (work->step) {
    case 26:
        switch (ninjthnk_step_go(work)) {
        case 1:
            work->step = 27;
            work->step_time = 0;
            break;
        case 2:
            ninjthnk_goal_next(work);
            work->step = 3;
            work->step_time = 0;
            break;
        }
        break;
    case 27:
        if (ninjthnk_step_face_goal(work)) {
            work->step = 24;
            work->step_time = 0;
        }
        break;
    case 24:
        if (work->player_dist < 3000) {
            work->step = 26;
            work->step_time = 0;
        }
        break;
    case 3:
        if (ninjthnk_step_jump(work)) {
            ninjthnk_goal_restore(work);
            work->step = 26;
            work->step_time = 0;
        }
        break;
    }
}

// Steps: 5 a short leap, then 6 the spots d: mode 6 step 21 each sixth time, else 5 again.
void ninjthnk_steps_spots(ninja_work *work)
{
    switch (work->step) {
    case 5:
        if (ninjthnk_step_leap_short(work)) {
            work->step = 6;
            work->step_time = 0;
        }
        break;
    case 6:
        if (ninjthnk_goal_spots_d(work)) {
            work->mode = 6;
            work->step = 21;
        } else {
            work->step = 5;
        }
        work->step_time = 0;
        break;
    }
}

// Steps: 5 a short leap then mode 6 step 0; 27 facing the goal then mode 7 step 29.
void ninjthnk_steps_q(ninja_work *work)
{
    switch (work->step) {
    case 5:
        if (ninjthnk_step_leap_short(work)) {
            work->mode = 6;
            work->step = 0;
            work->step_time = 0;
        }
        break;
    case 27:
        if (ninjthnk_step_face_goal(work)) {
            work->mode = 7;
            work->step = 29;
            work->step_time = 0;
        }
        break;
    }
}

// Steps of the chase: 8 after the player through the zones (9 next door, 3 a jump over a pair), 9 watching, 3 a jump;
// then 8.
void ninjthnk_steps_chase(ninja_work *work)
{
    switch (work->step) {
    case 8:
        switch (ninjthnk_step_chase(work)) {
        case 1:
            work->step = 9;
            work->step_time = 0;
            break;
        case 2:
            ninjthnk_goal_next(work);
            work->step = 3;
            work->step_time = 0;
            break;
        }
        break;
    case 9:
        if (ninjthnk_step_watch(work)) {
            work->step = 8;
            work->step_time = 0;
        }
        break;
    case 3:
        if (ninjthnk_step_jump(work)) {
            work->step = 8;
            work->step_time = 0;
        }
        break;
    }
}

// The chase with ninjthnk_hit_a; within 1,200 of the player mode 5 step 5 (f19B8 1).
void ninjthnk_chase_a(ninja_work *work)
{
    if (ninjthnk_hit_a(work)) {
        work->step_time = 0;
        work->mode_time = 0;
        work->f19B8 = 1;
        return;
    }
    ninjthnk_steps_chase(work);
    work->f19B8 = 0;
    if (work->player_dist < 1200) {
        work->mode = 5;
        work->step = 5;
        work->f19B8 = 1;
        work->step_time = 0;
    }
}

// The chase with ninjthnk_hit_b; within 3,000 of the player and seen (not jumping), mode 0 step 24.
void ninjthnk_chase_b(ninja_work *work)
{
    if (ninjthnk_hit_b(work)) {
        work->step_time = 0;
        work->mode_time = 0;
        work->f19B8 = 1;
        return;
    }
    ninjthnk_steps_chase(work);
    if (work->player_dist < 3000 && work->step != 3 && work->seen == 1) {
        work->mode = 0;
        work->step = 24;
        work->step_time = 0;
        work->mode_time = 0;
    }
}

// As ninjthnk_chase_b: with the player armed, mode 6 step 14 within 1,500, else 13 (voice 11 while ninjthnk_c5BAC is 6
// to 14 or 26 to 34).
void ninjthnk_chase_c(ninja_work *work)
{
    if (ninjthnk_hit_b(work)) {
        work->step_time = 0;
        work->mode_time = 0;
        work->f19B8 = 1;
        return;
    }
    ninjthnk_steps_chase(work);
    if (work->player_dist < 3000 && work->step != 3 && work->seen == 1) {
        if (D_800B7534.weapon != -1) {
            if ((ninjthnk_c5BAC >= 6 && ninjthnk_c5BAC <= 14) || (ninjthnk_c5BAC >= 26 && ninjthnk_c5BAC <= 34)) {
                ninjthnk_voice(work->sounds[11]);
            }
            work->mode = 6;
            if (work->player_dist < 1500) {
                work->step = 14;
            } else {
                work->step = 13;
            }
        } else {
            work->mode = 0;
            work->step = 24;
        }
        work->step_time = 0;
        work->mode_time = 0;
    }
}

// The chase under the camouflage with ninjthnk_hit_c (which takes it off); within 2,000 of the player (difficulty 1 to
// 3, else 3,000) and seen, mode 6 step 14 within 1,500, else 13.
void ninjthnk_chase_d(ninja_work *work)
{
    int limit;

    if (ninjthnk_hit_c(work)) {
        work->f19B8 = 1;
        work->step_time = 0;
        work->mode_time = 0;
        work->f19C0 &= ~2;
        return;
    }
    ninjthnk_steps_chase(work);
    work->f19C0 |= 2;
    switch (var_link[1]) {
    case 1:
    case 2:
    case 3:
        limit = 2000;
        break;
    default:
        limit = 3000;
        break;
    }
    if (work->player_dist < limit && work->step != 3 && work->seen == 1) {
        work->mode = 6;
        if (work->player_dist < 1500) {
            work->step = 14;
        } else {
            work->step = 13;
        }
        work->step_time = 0;
        work->mode_time = 0;
    }
}

// The chase: within 2,000 of the player, or hit by kind 2, mode 4 step 10; kind 3 or 4, mode 7 step 23 (f19B8 1).
void ninjthnk_chase_e(ninja_work *work)
{
    ninjthnk_steps_chase(work);
    if (work->player_dist < 2000 && work->step != 3) {
        work->mode = 4;
        work->step = 10;
        work->step_time = 0;
        work->mode_time = 0;
        work->f19B8 = 1;
    } else if (work->hit_now == 2) {
        work->mode = 4;
        work->step = 10;
        work->step_time = 0;
        work->mode_time = 0;
        work->f19B8 = 1;
    } else if (work->hit_now == 3 || work->hit_now == 4) {
        work->mode = 7;
        work->step = 23;
        work->step_time = 0;
        work->f19B8 = 1;
    }
}

// The chase with ninjthnk_hit_d: within 2,000 and seen, mode 0 step 24 (f19B8 1); beyond 6,000, mode 0 step 5.
void ninjthnk_chase_f(ninja_work *work)
{
    if (ninjthnk_hit_d(work)) {
        work->step_time = 0;
        work->mode_time = 0;
        work->f19B8 = 1;
        return;
    }
    ninjthnk_steps_chase(work);
    work->f19B8 = 0;
    if (work->player_dist < 2000 && work->seen == 1 && work->step != 3) {
        work->mode = 0;
        work->step = 24;
        work->step_time = 0;
        work->f19B8 = 1;
        return;
    }
    if (work->player_dist > 6000 && work->step != 3) {
        work->step = 5;
        work->mode = 0;
        work->step_time = 0;
        work->f19B8 = 1;
    }
}

// The chase: the attack the player's place allows (ninjthnk_pick_attack) as mode 6 with its step; else shown on one
// frame in three, a hit ends it (mode 7 step 25, the copies ended).
void ninjthnk_chase_g(ninja_work *work)
{
    int a;

    ninjthnk_steps_chase(work);
    if (work->step != 3 && (a = ninjthnk_pick_attack(work)) != 0) {
        work->mode = 6;
        switch (a) {
        case 12:
            work->step = 13;
            break;
        case 13:
            work->step = 14;
            break;
        case 16:
            work->step = 17;
            break;
        case 17:
            work->step = 18;
            break;
        default:
            work->step = 19;
            break;
        }
        work->step_time = 0;
        work->mode_time = 0;
        return;
    }
    work->f19C0 |= 4;
    if (work->hit_now) {
        work->mode = 7;
        work->step = 25;
        if (work->copies[0]) {
            GV_DestroyActor(work->copies[0]);
            work->copies[0] = 0;
        }
        if (work->copies[1]) {
            GV_DestroyActor(work->copies[1]);
            work->copies[1] = 0;
        }
        work->step_time = 0;
        work->mode_time = 0;
    }
}

// As ninjthnk_chase_g without the hits or f19C0 4.
void ninjthnk_chase_h(ninja_work *work)
{
    int a;

    ninjthnk_steps_chase(work);
    if (work->step != 3 && (a = ninjthnk_pick_attack(work)) != 0) {
        work->mode = 6;
        switch (a) {
        case 12:
            work->step = 13;
            break;
        case 13:
            work->step = 14;
            break;
        case 16:
            work->step = 17;
            break;
        case 17:
            work->step = 18;
            break;
        default:
            work->step = 19;
            break;
        }
        work->step_time = 0;
        work->mode_time = 0;
    }
}

// Steps of hiding: 10 a leap to the spots a, 11 hidden (then mode 2 step 8; within 1,000 of the player 12), 12
// vanishing then mode 6 step 14. A hit (ninjthnk_hit_c) takes the camouflage off.
void ninjthnk_steps_hide(ninja_work *work)
{
    switch (work->step) {
    case 10:
        if (ninjthnk_step_leap_a(work)) {
            work->step = 11;
            work->step_time = 0;
        }
        break;
    case 11:
        if (ninjthnk_step_hide(work)) {
            work->mode = 2;
            work->step = 8;
            work->step_time = 0;
            work->mode_time = 0;
        }
        if (work->player_dist < 1000) {
            work->step = 12;
            work->step_time = 0;
            work->mode_time = 0;
        }
        break;
    case 12:
        if (ninjthnk_step_vanish(work)) {
            work->mode = 6;
            work->step = 14;
            work->step_time = 0;
            work->mode_time = 0;
        }
        break;
    }
    if (ninjthnk_hit_c(work)) {
        work->f19B8 = 1;
        work->step_time = 0;
        work->mode_time = 0;
        work->f19C0 &= ~2;
    }
}

// The attack steps 13 to 19 (each then 23, action -1), 23 action 8 for 6 frames: 1 when over.
int ninjthnk_steps_attack(ninja_work *work)
{
    switch (work->step) {
    case 13:
        if (ninjthnk_step_attack(work)) {
            work->action = -1;
            work->step = 23;
            work->step_time = 0;
        }
        break;
    case 14:
        if (ninjthnk_step_attack_2(work)) {
            work->action = -1;
            work->step = 23;
            work->step_time = 0;
        }
        break;
    case 15:
        if (ninjthnk_step_kicks(work)) {
            work->action = -1;
            work->step = 23;
            work->step_time = 0;
        }
        break;
    case 16:
        if (ninjthnk_step_run_kick(work)) {
            work->action = -1;
            work->step = 23;
            work->step_time = 0;
        }
        break;
    case 17:
        if (ninjthnk_step_punch(work)) {
            work->action = -1;
            work->step = 23;
            work->step_time = 0;
        }
        break;
    case 18:
        if (ninjthnk_step_fly_kick(work)) {
            work->action = -1;
            work->step = 23;
            work->step_time = 0;
        }
        break;
    case 19:
        if (ninjthnk_step_jump_attack(work)) {
            work->action = -1;
            work->step = 23;
            work->step_time = 0;
        }
        break;
    case 23:
        if (ninjthnk_step_count(work) < 6) {
            work->action = 8;
            break;
        }
        work->step_time = 0;
        return 1;
    }
    return 0;
}

// The attacks with ninjthnk_hit_b, then a random point and mode 1 step 26 (f1A0C set), else mode 0 step 7.
void ninjthnk_attack_b(ninja_work *work)
{
    if (ninjthnk_hit_b(work)) {
        work->step_time = 0;
        work->mode_time = 0;
        work->f19B8 = 1;
        return;
    }
    if (ninjthnk_steps_attack(work)) {
        if (work->f1A0C) {
            ninjthnk_random_point(work);
            work->mode = 1;
            work->step = 26;
        } else {
            work->mode = 0;
            work->step = 7;
        }
        work->step_time = 0;
        work->mode_time = 0;
    }
}

// The attacks with ninjthnk_hit_c, then mode 4 step 10.
void ninjthnk_attack_c(ninja_work *work)
{
    if (ninjthnk_hit_c(work)) {
        work->f19B8 = 1;
        work->step_time = 0;
        work->mode_time = 0;
        work->f19C0 &= ~2;
        return;
    }
    if (ninjthnk_steps_attack(work)) {
        work->mode = 4;
        work->step = 10;
        work->step_time = 0;
        work->mode_time = 0;
    }
}

// The attacks with ninjthnk_hit_d, then mode 0 step 7.
void ninjthnk_attack_d(ninja_work *work)
{
    if (ninjthnk_hit_d(work)) {
        work->step_time = 0;
        work->mode_time = 0;
        work->f19B8 = 1;
        return;
    }
    if (ninjthnk_steps_attack(work)) {
        work->mode = 0;
        work->step = 7;
        work->step_time = 0;
        work->mode_time = 0;
    }
}

// The attacks with the copies: then mode 7 step 23 (ninjthnk_c75D4 0), the copies ended and the body shown; a hit: mode
// 7 step 25 the same way; else shown on one frame in three.
void ninjthnk_attack_copies(ninja_work *work)
{
    if (ninjthnk_steps_attack(work)) {
        work->mode = 7;
        ninjthnk_c75D4 = 0;
        work->step = 23;
        if (work->copies[0]) {
            GV_DestroyActor(work->copies[0]);
            work->copies[0] = 0;
        }
        if (work->copies[1]) {
            GV_DestroyActor(work->copies[1]);
            work->copies[1] = 0;
        }
        work->body.head.objs->flags &= ~0x80;
        work->step_time = 0;
        return;
    }
    if (work->hit_now) {
        work->mode = 7;
        work->step = 25;
        if (work->copies[0]) {
            GV_DestroyActor(work->copies[0]);
            work->copies[0] = 0;
        }
        if (work->copies[1]) {
            GV_DestroyActor(work->copies[1]);
            work->copies[1] = 0;
        }
        work->step_time = 0;
        work->mode_time = 0;
        work->body.head.objs->flags &= ~0x80;
        return;
    }
    work->f19C0 |= 4;
}

// A copy's attacks: ended after them, or after 30 frames.
void ninjthnk_attack_copy(ninja_work *work)
{
    if (ninjthnk_steps_attack(work)) {
        GV_DestroyActor(&work->head);
        work->step_time = 0;
    }
    if (work->step_time >= 31) {
        GV_DestroyActor(&work->head);
    }
}

// Guarding: 24 guard (then mode 3 step 8), 5 appearing, 32 action 7 then 5, attacks 20, 13, 17, 16, 19 (then 23), 23 on
// guard (mode 5 step 24, or 19). A hit (not in action 7 or a step's first frame) ends it; camouflaged on difficulty 3.
void ninjthnk_steps_guard(ninja_work *work)
{
    switch (work->step) {
    case 24:
        ninjthnk_step_guard_8(work);
        break;
    case 5:
        ninjthnk_step_appear(work);
        break;
    case 32:
        ninjthnk_step_7(work);
        break;
    case 20:
        if (ninjthnk_step_punch_2(work)) {
            work->action = -1;
            work->step = 23;
            work->step_time = 0;
        }
        break;
    case 13:
        if (ninjthnk_step_attack(work)) {
            work->action = -1;
            work->step = 23;
            work->step_time = 0;
        }
        break;
    case 17:
        if (ninjthnk_step_punch(work)) {
            work->action = -1;
            work->step = 23;
            work->step_time = 0;
        }
        break;
    case 16:
        if (ninjthnk_step_run_kick(work)) {
            work->action = -1;
            work->step = 23;
            work->step_time = 0;
        }
        break;
    case 19:
        if (ninjthnk_step_jump_attack(work)) {
            work->action = -1;
            work->step = 23;
            work->step_time = 0;
        }
        break;
    case 23:
        ninjthnk_step_guard_8b(work);
        break;
    }
    if (work->action != 7 && work->step_time != 0 && ninjthnk_hit_a(work)) {
        work->step_time = 0;
        work->mode_time = 0;
        work->f19B8 = 1;
        return;
    }
    if (var_link[1] == 3) {
        work->f19C0 |= 2;
    }
}

// Step 21: the shot, then mode 1 step 6 under 15 counts of f19E0, else mode 7 step 29 (action -1). A hit of kind 3 or
// 4: mode 7 step 23.
void ninjthnk_steps_shoot(ninja_work *work)
{
    switch (work->step) {
    case 21:
        if (ninjthnk_step_shoot(work)) {
            if (work->f19E0 < 15) {
                work->mode = 1;
                work->step = 6;
            } else {
                work->mode = 7;
                work->step = 29;
            }
            work->action = -1;
            work->step_time = 0;
        }
        break;
    }
    if (work->hit_now == 3 || work->hit_now == 4) {
        work->mode = 7;
        work->step = 23;
        work->step_time = 0;
    }
}

// Steps of the sphere: 0 made (then its state 2, step 23), 22 action 29 (state 2 after, f19DC counting; 1 at frame 5),
// 23 action 30 then 22. A hit: its state 3 (ninjthnk_hit_e).
void ninjthnk_steps_sphere_2(ninja_work *work)
{
    switch (work->step) {
    case 0:
        if (ninjthnk_step_sphere_2(work)) {
            work->sphere_state = 2;
            work->step = 23;
            work->step_time = 0;
        }
        break;
    case 22:
        if (ninjthnk_step_29(work)) {
            work->sphere_state = 2;
            work->step = 23;
            work->step_time = 0;
            work->f19DC++;
        }
        if (work->step_time == 5) {
            work->sphere_state = 1;
        }
        break;
    case 23:
        if (ninjthnk_step_30(work)) {
            work->step = 22;
            work->step_time = 0;
        }
        break;
    }
    work->f1A08 = 1;
    if (work->hit_now) {
        work->sphere_state = 3;
        ninjthnk_hit_e(work);
        work->step_time = 0;
    }
}

void ninjthnk_phase_0(ninja_work *work)
{
    switch (work->mode) {
    case 0:
        ninjthnk_steps_meet(work);
        break;
    case 1:
        ninjthnk_steps_stalk(work);
        break;
    case 5:
        ninjthnk_steps_guard(work);
        break;
    case 3:
        ninjthnk_chase_a(work);
        break;
    case 7:
        ninjthnk_steps_c(work);
        break;
    case 9:
        ninjthnk_steps_d(work);
        break;
    case 8:
        ninjthnk_steps_p(work);
        break;
    }
}

void ninjthnk_phase_1(ninja_work *work)
{
    switch (work->mode) {
    case 0:
        ninjthnk_steps_face_off(work);
        break;
    case 1:
        ninjthnk_steps_patrol(work);
        break;
    case 2:
        ninjthnk_chase_b(work);
        break;
    case 5:
        ninjthnk_chase_c(work);
        break;
    case 6:
        ninjthnk_attack_b(work);
        break;
    case 7:
        ninjthnk_steps_g(work);
        break;
    case 9:
        ninjthnk_steps_e(work);
        break;
    case 8:
        ninjthnk_steps_o(work);
        break;
    }
}

// Phase 2 (the camouflage), its voices between turns (ninjthnk_taunts) each frame.
void ninjthnk_phase_2(ninja_work *work)
{
    switch (work->mode) {
    case 0:
        ninjthnk_steps_b(work);
        break;
    case 1:
        ninjthnk_steps_route(work);
        break;
    case 2:
        ninjthnk_chase_d(work);
        break;
    case 3:
        ninjthnk_chase_e(work);
        break;
    case 4:
        ninjthnk_steps_hide(work);
        break;
    case 6:
        ninjthnk_attack_c(work);
        break;
    case 7:
        ninjthnk_steps_h(work);
        break;
    case 9:
        ninjthnk_steps_f(work);
        break;
    case 8:
        ninjthnk_steps_n(work);
        break;
    }
    ninjthnk_taunts(work);
}

void ninjthnk_phase_3(ninja_work *work)
{
    switch (work->mode) {
    case 0:
        ninjthnk_steps_a(work);
        break;
    case 1:
        ninjthnk_steps_away(work);
        break;
    case 3:
        ninjthnk_chase_f(work);
        break;
    case 6:
        ninjthnk_attack_d(work);
        break;
    case 7:
        ninjthnk_steps_j(work);
        break;
    case 9:
        ninjthnk_steps_i(work);
        break;
    case 8:
        ninjthnk_steps_m(work);
        break;
    }
}

// Phase 4: with the copies.
void ninjthnk_phase_4(ninja_work *work)
{
    switch (work->mode) {
    case 0:
        ninjthnk_steps_copies(work);
        break;
    case 2:
        ninjthnk_chase_g(work);
        break;
    case 6:
        ninjthnk_attack_copies(work);
        break;
    case 7:
        ninjthnk_steps_k(work);
        break;
    }
}

// Phase 5: a copy's, shown on one frame in three.
void ninjthnk_phase_copy(ninja_work *work)
{
    switch (work->mode) {
    case 0:
        ninjthnk_steps_copy(work);
        break;
    case 2:
        ninjthnk_chase_h(work);
        break;
    case 6:
        ninjthnk_attack_copy(work);
        break;
    }
    work->f19C0 |= 4;
}

void ninjthnk_phase_6(ninja_work *work)
{
    switch (work->mode) {
    case 0:
        ninjthnk_steps_hold(work);
        break;
    case 1:
        ninjthnk_steps_spots(work);
        break;
    case 6:
        ninjthnk_steps_shoot(work);
        break;
    case 7:
        ninjthnk_steps_end(work);
        break;
    }
}

void ninjthnk_phase_7(ninja_work *work)
{
    switch (work->mode) {
    case 0:
        ninjthnk_steps_sphere(work);
        break;
    case 1:
        ninjthnk_steps_q(work);
        break;
    case 6:
        ninjthnk_steps_sphere_2(work);
        break;
    case 7:
        ninjthnk_steps_l(work);
        break;
    }
}

// The thinking each frame: no heading or action asked, f19C0 and f1A08 cleared, f1B20 -1; then the phase's (0 to 7);
// the mode's frames counted.
void ninjthnk_think(ninja_work *work)
{
    work->f19B4 = -1;
    work->action = -1;
    work->f19C0 = 0;
    work->f1A08 = 0;
    work->f1B20 = -1;
    switch (work->phase) {
    case 0:
        ninjthnk_phase_0(work);
        break;
    case 1:
        ninjthnk_phase_1(work);
        break;
    case 2:
        ninjthnk_phase_2(work);
        break;
    case 3:
        ninjthnk_phase_3(work);
        break;
    case 4:
        ninjthnk_phase_4(work);
        break;
    case 5:
        ninjthnk_phase_copy(work);
        break;
    case 6:
        ninjthnk_phase_6(work);
        break;
    case 7:
        ninjthnk_phase_7(work);
        break;
    }
    work->mode_time++;
}

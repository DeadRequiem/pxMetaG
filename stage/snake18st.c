// The player's states in d18a and s18a (snake18.c's actor), an older form of snakestate.c's: standing, lying and
// crawling, hits and the game over, the box, the weapons, the grab and throw, the scripted acts, and its frame.
#include "sdk.h"
#include "actor.h"
#include "pad.h"
#include "dg.h"
#include "bound.h"
#include "control.h"
#include "object.h"
#include "motion.h"
#include "target.h"
#include "geom.h"
#include "camera.h"
#include "approach.h"
#include "sound.h"
#include "homing.h"
#include "anime.h"
#include "vibrate.h"
#include "rmissile.h"
#include "jirai.h"
#include "menuman.h"
#include "gamed.h"
#include "gcl.h"
#include "util.h"
#include "snake18.h"

typedef void (*snake18st_fn)(snake18_work *work, int time);

extern int GM_GameStatus;
extern int gv_frame_count;
extern int player_action;
extern int player_action_frame;
extern int bakudan_count;
extern int gamed_over_state;
extern int gamed_noise_level;
extern int gamed_noise_frames;
extern SVECTOR noise_pos;
extern SVECTOR zero_vector;
extern SVECTOR gamed_player_pos;
extern short gamed_mag_size;
extern short gamed_mag_rounds;
void *bakudan_new();                    // bakudan.c's, here given four of its five arguments (open-items.md)
void gamed_game_over(void);
void camera_trap_clear(void);
int GM_ConfigMotionAdjust(gm_object *obj, SVECTOR *adjust);
int GM_ConfigMotionControl(gm_object *obj, motion_ctrl *m, int name, motion_joint *a_joints, motion_joint *b_joints,
                           control *ctrl, SVECTOR *rots);
// In each stage's data:
extern short snake18_stance_y[];        // snake18.c's: 750, 250, 250
extern unsigned char snake18_motion[];  // snake18.c's: "sne_18vs"
extern void *snake18st_stance_states[]; // by stance
extern short snake18st_heights[];       // by stance
extern SVECTOR snake18st_lean_4;        // the lean's point to each side
extern SVECTOR snake18st_lean_8;
extern SVECTOR snake18st_psg1_eye;      // from part 4
extern SVECTOR snake18st_c4_at;
extern SVECTOR snake18st_c4_offset;
extern snake_hit snake18st_reach_throw[2]; // at (-400, 0, 600) and (400, 0, 600), 400 by 600 by 400; 36, 5
extern snake_hit snake18st_reach_grab;  // at 0, 400 by 600 by 400; 7, 0
extern SVECTOR snake18st_grab_at;
extern snake_hit snake18st_punch_1;     // the punch's three blows
extern snake_hit snake18st_punch_2;
extern snake_hit snake18st_punch_3;
extern pad_state snake18st_pad_none;    // used while status 0x20000000
extern unsigned char snake18st_vib_a[]; // the pad's motors in the scripted acts
extern unsigned char snake18st_vib_b[];
extern unsigned char snake18st_vib_c[];
extern unsigned char snake18st_vib_d[];
extern char snake18st_global_text[];    // " work->global_data = %d \n"
extern char snake18st_force_text[];     // "force act dir=%d act=%d n_acts=%d\n"
extern char snake18st_pos_text[];       // "snake pos2 %d %d %d\n"
extern char snake18st_action_text[];    // " snake set action = %d \n"
extern char snake18st_next_text[];      // "next motion=%d  local_data=%d\n"
extern char snake18st_pos_text_2[];     // "pos %d %d %d\n"
extern char snake18st_floor_text[];     // "ceil floor %d %d\n"
extern char snake18st_status_text[];    // "status %4x\n"
extern char snake18st_weapon_text[];    // "weapon %d\n"
extern char snake18st_item_text[];      // "item %d\n"
extern char snake18st_flag_text[];      // "flag %4x\n"
extern char snake18st_stance_text[];    // "stance %d\n"
extern char snake18st_wind_text[];      // "kaze \n"

void snake18st_dead(snake18_work *work, int time);
void snake18st_dead_wait(snake18_work *work, int time);
void snake18st_down(snake18_work *work, int time);
void snake18st_box(snake18_work *work, int time);
void snake18st_act(snake18_work *work, int time);
void snake18st_routine_crawlspace_lie(snake18_work *work, int time);
void snake18st_routine_crawlspace_crawl(snake18_work *work, int time);
void snake18st_routine_down(snake18_work *work, int time);
void snake18st_routine_box(snake18_work *work, int time);
void snake18st_routine_box_move(snake18_work *work, int time);
void snake18st_look_crawlspace(snake18_work *work, int time);
void snake18st_look_hit(snake18_work *work, int time);
void snake18st_look_box(snake18_work *work, int time);
void snake18st_look_sneeze(snake18_work *work, int time);
void snake18st_routine_aim(snake18_work *work, int time);
void snake18st_routine_aim_walk_start(snake18_work *work, int time);
void snake18st_routine_aim_walk(snake18_work *work, int time);
void snake18st_weapon_reload(snake18_work *work, int time);
void snake18st_weapon_fire(snake18_work *work, int time);
void snake18st_routine_psg1(snake18_work *work, int time);
void snake18st_routine_stinger(snake18_work *work, int time);
void snake18st_routine_c4_floor(snake18_work *work, int time);
void snake18st_routine_claymore(snake18_work *work, int time);
void snake18st_hold(snake18_work *work, int time);
void snake18st_routine_punch(snake18_work *work, int time);
void snake18st_routine_hold(snake18_work *work, int time);
void snake18st_routine_choke(snake18_work *work, int time);

static __inline__ void snake18st_set_state(snake18_work *work, void *state)
{
    work->state = state;
    work->state_time = 0;
    work->f912 = 0;
    work->f910 = 0;
    work->ctrl.turn.vz = 0;
    work->ctrl.turn.vx = 0;
}

static __inline__ void snake18st_set_action(snake18_work *work, int action, int b)
{
    if (work->body.head.action != action) {
        GM_ConfigObjectAction(&work->body.head, action, 0, b);
    }
}

static __inline__ void snake18st_set_override(snake18_work *work, int action, int b, int mask)
{
    if (work->body.head.override != action) {
        GM_ConfigObjectOverride(&work->body.head, action, 0, b, mask);
    }
}

static __inline__ int snake18st_status_test(int bits)
{
    return (gamed_flags & bits) != 0;
}

static __inline__ void snake18st_status_set(int bits)
{
    gamed_flags |= bits;
}

static __inline__ void snake18st_status_clear(int bits)
{
    gamed_flags &= ~bits;
}

static __inline__ void snake18st_flags_set(snake18_work *work, int bits)
{
    work->flags |= bits;
}

static __inline__ void snake18st_flags_clear(snake18_work *work, int bits)
{
    work->flags &= ~bits;
}

static __inline__ int snake18st_flags_test(snake18_work *work, int bits)
{
    return (work->flags & bits) != 0;
}

static __inline__ void snake18st_noise(int level, int frames, SVECTOR *pos)
{
    if (level < gamed_noise_level) {
        return;
    }
    if (level == gamed_noise_level && frames < gamed_noise_frames) {
        return;
    }
    gamed_noise_level = level;
    gamed_noise_frames = frames;
    noise_pos = *pos;
}

static __inline__ void snake18st_release_held(snake18_work *work, int bits)
{
    if (work->held) {
        work->held->damaged &= ~bits;
        work->held = 0;
        work->f924 = 0;
    }
}

static __inline__ int snake18st_can_turn(snake18_work *work)
{
    if (work->actions->lists[4][3] == 158 || work->press_state == snake18st_weapon_reload) {
        return 0;
    }
    return 1;
}

// State: lying in a crawlspace (status 2; list 0 entry 3).
void snake18st_crawlspace_lie(snake18_work *work, int time)
{
    if (time == 0) {
        work->routine = snake18st_routine_crawlspace_lie;
        work->look = snake18st_look_crawlspace;
        snake18st_set_action(work, work->actions->lists[0][3], 4);
    }
}

// State: crawling in a crawlspace (status 16).
void snake18st_crawlspace_crawl(snake18_work *work, int time)
{
    if (time == 0) {
        work->routine = snake18st_routine_crawlspace_crawl;
        work->look = snake18st_look_crawlspace;
        snake18st_status_set(16);
    }
}

// State: hit while lying (list 3 entry 9, sounds 38 and 51), then down.
void snake18st_down_hit(snake18_work *work, int time)
{
    if (time == 0) {
        work->routine = snake18ut_routine_none;
        work->look = snake18ut_routine_none;
        snake18ut_targets_off(work, 0);
        snake18st_set_action(work, work->actions->lists[3][9], 4);
    }
    if (time == 20) {
        sound_play_at(&work->ctrl.pos, 38);
    }
    if (time == 45) {
        sound_play_at(&work->ctrl.pos, 51);
    }
    if (work->body.head.action_state) {
        snake18ut_targets_off(work, 32);
        work->f924 = 2;
        snake18st_set_state(work, snake18st_down);
        snake18st_status_clear(0x100);
    }
}

// State: a light hit (list 3 entry 0 or 1 by the frame, entry 8 lying), then back to standing or lying; with no life
// left, dying.
void snake18st_hit(snake18_work *work, int time)
{
    int action;

    if (time == 0) {
        work->routine = snake18ut_routine_none;
        work->look = snake18st_look_hit;
        if (work->body_target->life <= 0) {
            snake18st_set_state(work, snake18st_dead);
            return;
        }
        if (work->stance == 2) {
            action = work->actions->lists[3][8];
        } else {
            if (gv_frame_count & 1) {
                action = work->actions->lists[3][0];
            } else {
                action = work->actions->lists[3][1];
            }
            work->stance = 0;
        }
        work->body.head.action = -1;
        snake18st_set_action(work, action, 4);
        snake18ut_bleed(work, 6);
    }
    if (work->body.head.action_state) {
        snake18ut_targets_off(work, 32);
        snake18st_status_clear(0x100);
        if (work->stance == 2) {
            snake18st_set_state(work, snake18ut_lie);
        } else {
            snake18st_set_state(work, snake18ut_stand);
        }
    }
}

// State: knocked down (list 3 entry 2 or 3 by the frame, f924 1 or 2), turning for the first 12 frames of the one,
// the push slowing from frame 17; with no life left the game over.
void snake18st_hit_heavy(snake18_work *work, int time)
{
    int action;

    if (time == 0) {
        if (work->body_target->life <= 0 && gamed_over_state == 0) {
            sound_play_at(&work->ctrl.pos, 26);
            gamed_game_over();
            gamed_over_state = -3;
        }
        if (work->stance == 2) {
            snake18ut_bleed(work, 6);
            snake18st_status_clear(0x100);
            snake18ut_targets_off(work, 32);
            snake18st_set_state(work, snake18st_down);
            return;
        }
        work->routine = snake18ut_routine_none;
        work->look = snake18st_look_hit;
        snake18ut_targets_off(work, 0);
        if (gv_frame_count & 1) {
            action = work->actions->lists[3][2];
            work->f924 = 1;
        } else {
            action = work->actions->lists[3][3];
            work->f924 = 2;
        }
        snake18st_set_action(work, action, 4);
        snake18ut_bleed(work, 6);
    }
    if (work->body.head.action_state) {
        snake18st_status_clear(0x100);
        snake18ut_targets_off(work, 32);
        snake18st_set_state(work, snake18st_down);
        return;
    }
    if (time < 12 && work->f924 == 1) {
        work->ctrl.turn.vy += 170;
    }
    if (time >= 17) {
        approach_eighth_v(&work->f904.vx, &zero_vector.vx, 3);
    }
    if (time == 24 && work->stance == 0) {
        sound_play_kind(&work->ctrl.pos, 51, 1);
    }
    work->ctrl.step.vx = work->f904.vx;
    work->ctrl.step.vz = work->f904.vz;
}

// State: killed by a hit (sound 26, list 3 entry 10 or 12 lying, else 13), the game over, then lying dead.
void snake18st_dead(snake18_work *work, int time)
{
    int action;

    if (time == 0) {
        sound_play_at(&work->ctrl.pos, 26);
        GM_GameStatus |= 0x10000000;
        work->flags |= 0x12;
        if (work->f924 != 1 && work->f924 != 2) {
            work->f924 = 1;
        }
        if (work->stance == 2) {
            if (work->f924 == 1) {
                action = work->actions->lists[3][10];
            } else {
                action = work->actions->lists[3][12];
            }
        } else {
            work->f924 = 1;
            action = work->actions->lists[3][13];
        }
        snake18st_set_action(work, action, 4);
        snake18ut_targets_off(work, 0);
        if (gamed_over_state == 0) {
            gamed_game_over();
            gamed_over_state = -3;
        }
    }
    if (work->body.head.action_state) {
        printf(snake18st_global_text, work->f924);
        if (work->f924 == 1) {
            action = work->actions->lists[3][4];
        } else {
            action = work->actions->lists[3][5];
        }
        snake18st_set_action(work, action, 4);
        snake18st_set_state(work, snake18st_dead_wait);
        if (gamed_over_state == -3) {
            gamed_over_state = 1;
        }
    }
}

// State: killed while lying (list 3 entry 11 or 12), the game over, then lying dead.
void snake18st_down_dead(snake18_work *work, int time)
{
    int action;

    if (time == 0) {
        snake18ut_targets_off(work, 0);
        GM_GameStatus |= 0x10000000;
        work->flags |= 0x12;
        if (work->f924 != 1 && work->f924 != 2) {
            work->f924 = 1;
        }
        if (work->f924 == 1) {
            action = work->actions->lists[3][11];
        } else {
            action = work->actions->lists[3][12];
        }
        snake18st_set_action(work, action, 4);
        if (gamed_over_state == 0) {
            gamed_game_over();
            gamed_over_state = -3;
        }
    }
    if (time == 45 && gamed_over_state == -3) {
        gamed_over_state = 1;
    }
    if (work->body.head.action_state) {
        if (work->f924 == 1) {
            action = work->actions->lists[3][4];
        } else {
            action = work->actions->lists[3][5];
        }
        snake18st_set_action(work, action, 4);
        snake18st_set_state(work, snake18st_dead_wait);
    }
}

// State: lying dead; after 600 frames the game over again.
void snake18st_dead_wait(snake18_work *work, int time)
{
    if (time == 600) {
        gamed_over_state = 0;
        gamed_game_over();
    }
}

// State: down (stance 2, list 3 entry 4 or 5 by f924); with no life left, dying.
void snake18st_down(snake18_work *work, int time)
{
    int action;

    if (time == 0) {
        work->stance = 2;
        work->flags |= 0x12;
        snake18st_status_set(0x240);
        if (work->f924 != 1 && work->f924 != 2) {
            work->f924 = 1;
        }
        if (work->f924 == 1) {
            action = work->actions->lists[3][4];
        } else {
            action = work->actions->lists[3][5];
        }
        snake18st_set_action(work, action, 4);
        if (work->body_target->life <= 0) {
            snake18st_set_state(work, snake18st_down_dead);
        } else {
            work->routine = snake18st_routine_down;
            work->look = snake18st_look_hit;
        }
    }
}

// State: getting up from down (list 3 entry 6 or 7), then standing.
void snake18st_down_rise(snake18_work *work, int time)
{
    int action;

    if (time == 0) {
        work->routine = snake18ut_routine_none;
        work->look = snake18st_look_hit;
        snake18st_status_clear(64);
        snake18ut_targets_off(work, 0);
        if (work->f924 == 1) {
            action = work->actions->lists[3][6];
        } else {
            action = work->actions->lists[3][7];
        }
        snake18st_set_action(work, action, 4);
        work->f924 = 0;
    }
    if (time == 2) {
        work->ctrl.turn.vx = 0;
        work->stance = 0;
    }
    if (work->body.head.action_state) {
        snake18st_flags_clear(work, 0x16);
        snake18ut_targets_off(work, 24);
        snake18st_set_state(work, snake18ut_stand);
        snake18st_flags_set(work, 1);
        snake18st_status_clear(0x200);
    }
}

// Second state: a knock on the wall (list 0 entry 7 to the right, else 6, as an override), sound 55 and a noise.
void snake18st_knock(snake18_work *work, int time)
{
    int action;

    if (time == 0) {
        snake18st_status_set(0x20000);
        if (snake18ut_wall_press == 4) {
            action = work->actions->lists[0][7];
        } else {
            action = work->actions->lists[0][6];
        }
        GM_ConfigObjectOverride(&work->body.head, action, 0, 4, 1022);
        sound_play_at(&work->ctrl.pos, 55);
        snake18st_noise(100, 16, &work->ctrl.pos);
    }
    if (work->body.head.override_state != 0 || work->body.head.override == 0) {
        snake18st_set_override(work, 0, 4, 0);
        work->unique_state = 0;
        snake18st_status_clear(0x20000);
        snake18st_flags_clear(work, 0x100);
    }
}

// State: a sneeze (list 6 entry 7 in the box, else list 5 entry 0; lying, or with no such action, 32 frames of the
// view shaking), sound 55 and a noise, then back to the stance's state, the crawlspace or the box.
void snake18st_sneeze(snake18_work *work, int time)
{
    int action;

    if (time == 0) {
        work->routine = snake18ut_routine_none;
        work->look = snake18st_look_sneeze;
        if (snake18st_status_test(0x1000)) {
            action = work->actions->lists[6][7];
        } else {
            action = work->actions->lists[5][0];
        }
        if (action == 158 || work->stance == 2) {
            work->f910 = 32;
        } else {
            snake18st_set_action(work, action, 4);
        }
        sound_play_at(&work->ctrl.pos, 55);
        snake18st_noise(100, 16, &work->ctrl.pos);
    }
    if (work->f910) {
        if (--work->f910 == 0) {
            if (snake18st_status_test(2)) {
                snake18st_set_state(work, snake18st_crawlspace_lie);
            } else {
                snake18st_set_state(work, snake18st_stance_states[work->stance]);
            }
        } else {
            camera_subject.v.eye.vy += rand_below(16) * work->f910;
        }
    } else if (work->body.head.action_state) {
        if (snake18st_status_test(0x1000)) {
            snake18st_set_state(work, snake18st_box);
        } else {
            snake18st_set_state(work, snake18st_stance_states[work->stance]);
        }
    }
}

// Second state: a sneeze as an override (list 6 entry 7 in the box, else list 5 entry 0; lying, or with no such
// action, only the sound), sound 55 and a noise.
void snake18st_sneeze_over(snake18_work *work, int time)
{
    int action;
    int lying;

    if (time == 0) {
        lying = work->stance == 2;
        if (snake18st_status_test(0x1000)) {
            action = work->actions->lists[6][7];
        } else {
            action = work->actions->lists[5][0];
        }
        if (action == 158 || lying == 1) {
            sound_play_at(&work->ctrl.pos, 55);
            snake18st_noise(100, 16, &work->ctrl.pos);
            work->unique_state = 0;
            snake18st_flags_clear(work, 0x100);
            return;
        }
        GM_ConfigObjectOverride(&work->body.head, action, 0, 4, 1022);
        sound_play_at(&work->ctrl.pos, 55);
        snake18st_noise(100, 16, &work->ctrl.pos);
    }
    if (work->body.head.override_state != 0) {
        snake18st_set_override(work, 0, 4, 0);
        work->unique_state = 0;
        snake18st_flags_clear(work, 0x100);
    }
}

// State: the stance's first action.
void snake18st_stance(snake18_work *work, int time)
{
    if (time == 0) {
        work->routine = snake18ut_routine_none;
        work->look = snake18ut_routine_none;
        snake18st_set_action(work, snake18ut_stance_action(work, work->stance), 4);
        snake18st_status_clear(0x8000);
    }
}

// State: in the box (list 6 entry 2).
void snake18st_box(snake18_work *work, int time)
{
    if (time == 0) {
        work->routine = snake18st_routine_box;
        work->look = snake18st_look_box;
        snake18st_status_clear(0x60);
        work->stance = 0;
        snake18st_set_action(work, work->actions->lists[6][2], 4);
    }
}

// State: moving in the box (list 6 entry 3).
void snake18st_box_move(snake18_work *work, int time)
{
    if (time == 0) {
        work->routine = snake18st_routine_box_move;
        work->look = snake18st_look_box;
        snake18st_status_set(16);
        snake18st_set_action(work, work->actions->lists[6][3], 4);
        GM_ConfigControlInterp(&work->ctrl, 4);
    }
}

// State: the box's list 6 entry 4, then the box again.
void snake18st_box_stop(snake18_work *work, int time)
{
    if (time == 0) {
        work->routine = snake18ut_routine_none;
        work->look = snake18ut_routine_none;
        snake18st_set_action(work, work->actions->lists[6][4], 4);
    }
    if (work->body.head.action_state) {
        snake18st_set_state(work, snake18st_box);
    }
}

// State: thrown or knocked into a scripted act (sound 38, action 9 past the act's base), then the act.
void snake18st_act_hit(snake18_work *work, int time)
{
    if (time == 0) {
        sound_play_at(&work->ctrl.pos, 38);
        GM_ConfigControlHazard(&work->ctrl, 0, -2, -2);
        work->f900 = -2;
        work->routine = snake18ut_routine_none;
        work->look = snake18st_look_hit;
        snake18ut_targets_off(work, 0);
        work->body.head.action = -1;
        snake18st_set_action(work, work->act_base + 9, 4);
        snake18ut_bleed(work, 4);
    }
    if (work->body.head.action_state) {
        snake18st_set_state(work, snake18st_act);
        work->act_hit = 1;
        snake18st_status_clear(0x100);
    }
}

// State: a scripted act, n_acts actions of acts[] (dirs[] their headings) to their ends, the one at act_base * 3 + 1
// to 126 (not on difficulty 3: the game over), sped by 0xF0, 0x1000 at 31-118 to 120; then the end stance.
// Not built: kept as assembly until it matches (open-items.md).
void snake18st_act(snake18_work *work, int time)
{
    int action;
    int base;
    int done;
    int stance;
    int dir;
    int press;

    if (var_link[1] == 3) {
        if (time == 0 && gamed_over_state == 0) {
            sound_play_at(&work->ctrl.pos, 26);
            gamed_game_over();
            gamed_over_state = -3;
        }
        if (time == 15 && gamed_over_state == -3) {
            gamed_over_state = 1;
        }
        if (time < 60) {
            work->ctrl.floor -= time * 16;
        }
    }
    if (time == 0) {
        work->body.head.action = -1;
        if (work->act_hit) {
            snake18st_set_action(work, work->acts[1], 4);
            work->state_time = 120;
            work->f910 = 1;
            work->n_acts = 2;
        } else {
            snake18st_set_action(work, work->acts[0], 4);
        }
        dir = work->dirs[0];
        if (dir >= 0) {
            work->ctrl.rot.vy = work->ctrl.turn.vy = dir;
        }
        printf(snake18st_force_text, dir, work->body.head.action, work->n_acts);
        work->routine = snake18ut_routine_none;
        work->look = snake18ut_routine_none;
        snake18st_status_clear(0x60);
        GM_ConfigControlHazard(&work->ctrl, 0, -2, -2);
        work->f900 = -2;
        snake18ut_targets_off(work, 0);
        snake18st_flags_set(work, 0x234);
        snake18st_release_held(work, 2);
        work->unique_state = 0;
        snake18st_flags_clear(work, 0x100);
        snake18st_set_override(work, 0, 4, 0);
        *work->shadow_visible = 0;
        printf(snake18st_pos_text, work->ctrl.pos.vx, work->ctrl.pos.vy, work->ctrl.pos.vz);
        printf(snake18st_action_text, work->body.head.action);
    }
    action = work->body.head.action;
    base = work->act_base;
    switch (action % 3) {
    case 0:
        if (work->m.a.frame == 1 && var_link[1] != 3) {
            sound_play_at(&work->ctrl.pos, 178);
        }
        if (work->m.a.frame == 15 && var_link[1] != 3) {
            sound_play_at(&work->ctrl.pos, 24);
        }
        if (work->m.a.frame == 2 && !(GM_GameStatus & 2)) {
            vibrate_new_pattern(snake18st_vib_a, 1);
            vibrate_new_pattern(snake18st_vib_b, 2);
        }
        break;
    case 1:
        break;
    case 2:
        if (work->m.a.frame == 1 && !(GM_GameStatus & 2)) {
            vibrate_new_pattern(snake18st_vib_c, 1);
            vibrate_new_pattern(snake18st_vib_d, 2);
        }
        if (work->m.a.frame == 12) {
            sound_play_at(&work->ctrl.pos, 179);
        }
        break;
    }
    done = 0;
    if (action == base * 3 + 1) {
        press = work->pad->press;
        if ((press & 0x1000) && time >= 31 && time < 119) {
            work->state_time = 120;
        }
        if (press & 0xF0) {
            work->state_time++;
        }
        if (var_link[1] != 3 && time >= 126) {
            done = 1;
        }
    } else if (work->body.head.action_state) {
        done = 1;
    }
    if (done) {
        if (--work->n_acts != 0) {
            work->f910++;
            dir = work->dirs[work->f910];
            if (dir >= 0) {
                work->ctrl.turn.vy = work->ctrl.rot.vy = dir;
            }
            snake18st_set_action(work, work->acts[work->f910], 4);
            if (work->acts[work->f910] == base * 3 + 1) {
                snake18ut_targets_on(work);
                work->body_target->class &= ~8;
            } else {
                snake18ut_targets_off(work, 0);
            }
            printf(snake18st_next_text, work->acts[work->f910], work->f910);
        } else {
            GM_ConfigControlHazard(&work->ctrl, snake18_stance_y[work->stance], 450, 450);
            work->f900 = 450;
            snake18ut_targets_on(work);
            snake18st_flags_clear(work, 0x206);
            snake18st_flags_clear(work, 0x30);
            snake18st_status_clear(0x10810);
            work->prim->flags |= 0x100;
            camera_trap_clear();
            GM_ConfigMotionControl(&work->body.head, &work->m, name_code(snake18_motion), work->a_joints,
                                   work->b_joints, &work->ctrl, work->rots);
            dir = work->end_dir;
            if (dir >= 0) {
                work->ctrl.turn.vy = work->ctrl.rot.vy = dir;
            }
            stance = work->end_stance;
            work->body.head.action = -1;
            if (stance < 0) {
                if (snake18st_status_test(2)) {
                    stance = 3;
                } else {
                    stance = work->stance;
                }
            }
            if (stance < 3) {
                if (snake18st_status_test(2)) {
                    snake18st_status_clear(2);
                    snake18ut_crawlspace_off(work);
                }
                work->stance = stance;
                snake18st_set_action(work, snake18ut_stance_action(work, stance), 4);
                snake18st_set_state(work, snake18st_stance_states[stance]);
            } else {
                if (!snake18st_status_test(2)) {
                    work->stance = 2;
                    snake18st_status_set(0x42);
                    snake18ut_crawlspace_on(work);
                }
                snake18st_set_action(work, snake18ut_stance_action(work, 2), 4);
                snake18st_set_state(work, snake18st_crawlspace_lie);
            }
            *work->shadow_visible = 1;
            snake18st_status_clear(4);
            work->ctrl.height = work->body.head.height = snake18st_heights[work->stance];
            snake18ut_targets_off(work, 24);
            snake18st_flags_set(work, 1);
        }
    }
}

// The pad's turn buttons (0x8000 left, 0x2000 right), 32 a frame.
void snake18st_pad_turn(snake18_work *work)
{
    int s;
    int dir;

    s = work->pad->status;
    if (s & 0xA000) {
        dir = work->ctrl.turn.vy;
        if (s & 0x8000) {
            dir += 32;
        } else {
            dir -= 32;
        }
        work->ctrl.turn.vy = dir;
    }
}

// Routine: lying in a crawlspace; up or down crawls, else the turn buttons.
void snake18st_routine_crawlspace_lie(snake18_work *work, int time)
{
    if (work->pad->status & 0x5000) {
        snake18st_set_state(work, snake18st_crawlspace_crawl);
    } else {
        snake18st_pad_turn(work);
    }
}

// Routine: crawling in a crawlspace (list 1 entry 3 with up, 4 with down); out of it (status 2 off), state
// snake18ut_crawlspace_pass; without up or down, lying again.
void snake18st_routine_crawlspace_crawl(snake18_work *work, int time)
{
    int s;

    if (!snake18st_status_test(2)) {
        snake18st_set_state(work, snake18ut_crawlspace_pass);
        return;
    }
    s = work->pad->status;
    if (!(s & 0x5000)) {
        snake18st_status_clear(16);
        snake18st_set_state(work, snake18st_crawlspace_lie);
        return;
    }
    if (s & 0x1000) {
        snake18st_set_action(work, work->actions->lists[1][3], 4);
    } else {
        snake18st_set_action(work, work->actions->lists[1][4], 4);
    }
    snake18st_pad_turn(work);
}

// Routine: down; any button but 0x10 gets up.
void snake18st_routine_down(snake18_work *work, int time)
{
    if (work->pad->press & ~0x10) {
        snake18st_set_state(work, snake18st_down_rise);
        snake18st_status_clear(64);
    }
}

// Routine: in the box; with a direction, moving.
void snake18st_routine_box(snake18_work *work, int time)
{
    if (snake18ut_pad_dir >= 0) {
        snake18st_set_state(work, snake18st_box_move);
    }
}

// Routine: moving in the box; without a direction, stopping.
void snake18st_routine_box_move(snake18_work *work, int time)
{
    if (snake18ut_pad_dir < 0) {
        snake18st_set_state(work, snake18st_box_stop);
        snake18st_status_clear(16);
    } else {
        work->ctrl.turn.vy = snake18ut_away_from_wall(work, snake18ut_pad_dir);
    }
}

// The lean (buttons 4 and 8): pressed, a point to that side and the side; held, towards it, the step taken; let go,
// back to where it started over 4 frames. 1 while leaning.
int snake18st_lean(snake18_work *work)
{
    SVECTOR a;
    SVECTOR pos;
    int press;
    int status;

    press = work->pad->press;
    status = work->pad->status;
    if (press & 0xC) {
        if (press & 4) {
            a = snake18st_lean_4;
        } else {
            a = snake18st_lean_8;
        }
        if (press & 4) {
            work->f910 = 4;
        } else {
            work->f910 = 8;
        }
        geom_rotate(&a, &a, 1);
        if (work->lean_time == 0) {
            vec_add(&work->ctrl.pos, &a, &work->f914);
            work->f91C = work->ctrl.pos;
            snake18st_flags_set(work, 0x8000);
        } else {
            vec_add(&work->f91C, &a, &work->f914);
        }
        work->lean_time = 4;
        work->f928 = work->ctrl.pos.vy;
    }
    if (status & work->f910) {
        if (work->lean_time == 4) {
            pos = work->ctrl.pos;
            approach_quarter_v(&pos.vx, &work->f914.vx, 3);
            vec_sub(&pos, &work->ctrl.pos, &work->ctrl.step);
            work->ctrl.pos.vy = work->f928;
            geom_place(&work->ctrl.pos, &work->ctrl.rot);
            ReadRotMatrix(&work->body.head.objs->world);
            work->f904.vy = 0;
            return 1;
        }
    } else if (work->lean_time > 0) {
        approach_frames_v(&work->ctrl.pos.vx, &work->f91C.vx, work->lean_time, 3);
        if (--work->lean_time == 0) {
            work->ctrl.pos = work->f91C;
            snake18st_flags_clear(work, 0x8000);
        }
        work->ctrl.pos.vy = work->f928;
        geom_place(&work->ctrl.pos, &work->ctrl.rot);
        ReadRotMatrix(&work->body.head.objs->world);
        work->f904.vy = 0;
        return 1;
    }
    work->f910 = 0;
    return 0;
}

// The view's pitch (up 0x1000, down 0x4000; by the stick's y with flag 0x4000) within the view's limits, from 0
// with view s[0] 0; lying, from f902 and the limits around it (within -1023 to 1023).
void snake18st_view_pitch(snake18_work *work)
{
    snake_view *view;
    int lo;
    int hi;
    int status;
    int v;
    unsigned char n;
    int d;

    view = &work->view;
    lo = -view->s[3];
    hi = view->s[4];
    status = work->pad->status;
    if (view->s[0] == 0) {
        if (work->stance == 2) {
            v = work->f902;
        } else {
            v = 0;
        }
    } else {
        v = work->ctrl.turn.vx;
    }
    if (work->stance == 2) {
        lo += v;
        hi += v;
        if (lo < -1023) {
            lo = -1023;
        }
        if (hi > 1023) {
            hi = 1023;
        }
    }
    if (status & 0x1000) {
        if (snake18st_flags_test(work, 0x4000)) {
            n = 80 - work->pad->raw[3];
        } else {
            n = 1;
        }
        d = 1;
        if (snake18st_flags_test(work, 0x4000)) {
            d = 80;
        }
        v -= view->s[5] * n / d;
    } else if (status & 0x4000) {
        if (snake18st_flags_test(work, 0x4000)) {
            n = work->pad->raw[3] + 80;
        } else {
            n = 1;
        }
        d = 1;
        if (snake18st_flags_test(work, 0x4000)) {
            d = 79;
        }
        v += view->s[6] * n / d;
    }
    if (v < lo) {
        v = lo;
    }
    if (v > hi) {
        v = hi;
    }
    work->ctrl.turn.vx = v;
}

// The view's turn by the turn buttons (left 0x8000, right 0x2000; by the stick's x with flag 0x4000).
void snake18st_view_turn(snake18_work *work)
{
    snake_view *view;
    int s;
    int v;
    unsigned char n;
    int d;

    view = &work->view;
    s = work->pad->status;
    if (s & 0xA000) {
        v = work->ctrl.turn.vy;
        if (s & 0x8000) {
            if (snake18st_flags_test(work, 0x4000)) {
                n = 80 - work->pad->raw[2];
            } else {
                n = 1;
            }
            d = 1;
            if (snake18st_flags_test(work, 0x4000)) {
                d = 80;
            }
            v += view->s[8] * n / d;
        } else {
            if (snake18st_flags_test(work, 0x4000)) {
                n = work->pad->raw[2] + 80;
            } else {
                n = 1;
            }
            d = 1;
            if (snake18st_flags_test(work, 0x4000)) {
                d = 79;
            }
            v -= view->s[7] * n / d;
        }
        work->ctrl.turn.vy = v;
    }
}

// The view's pitch within 120 of f902 (and -1023 to 1023), 2 a frame (by the stick's y with flag 0x4000).
void snake18st_scope_pitch(snake18_work *work)
{
    int lo;
    int hi;
    int v;
    int s;
    unsigned char n;
    int d;

    lo = work->f902 - 120;
    hi = work->f902 + 120;
    v = work->ctrl.turn.vx;
    s = work->pad->status;
    if (lo < -1023) {
        lo = -1023;
    }
    if (hi > 1023) {
        hi = 1023;
    }
    if (s & 0x1000) {
        if (snake18st_flags_test(work, 0x4000)) {
            n = 80 - work->pad->raw[3];
        } else {
            n = 1;
        }
        d = 1;
        if (snake18st_flags_test(work, 0x4000)) {
            d = 80;
        }
        v -= n * 2 / d;
    } else if (s & 0x4000) {
        if (snake18st_flags_test(work, 0x4000)) {
            n = work->pad->raw[3] + 80;
        } else {
            n = 1;
        }
        d = 1;
        if (snake18st_flags_test(work, 0x4000)) {
            d = 79;
        }
        v += n * 2 / d;
    }
    if (v < lo) {
        v = lo;
    }
    if (v > hi) {
        v = hi;
    }
    work->ctrl.turn.vx = v;
}

// The view's turn by the turn buttons, 2 a frame (by the stick's x with flag 0x4000).
void snake18st_scope_turn(snake18_work *work)
{
    int s;
    int v;
    unsigned char n;
    int d;

    s = work->pad->status;
    if (s & 0xA000) {
        v = work->ctrl.turn.vy;
        if (s & 0x8000) {
            if (snake18st_flags_test(work, 0x4000)) {
                n = 80 - work->pad->raw[2];
            } else {
                n = 1;
            }
            d = 1;
            if (snake18st_flags_test(work, 0x4000)) {
                d = 80;
            }
            v += n * 2 / d;
        } else {
            if (snake18st_flags_test(work, 0x4000)) {
                n = work->pad->raw[2] + 80;
            } else {
                n = 1;
            }
            d = 1;
            if (snake18st_flags_test(work, 0x4000)) {
                d = 79;
            }
            v -= n * 2 / d;
        }
        work->ctrl.turn.vy = v;
    }
}

// Look: the first-person view (button 0x10 held; 320 higher lying), its pitch and turn; let go, back to the
// stance's state; button 0x40 crouches or stands.
void snake18st_look_first(snake18_work *work, int time)
{
    int status;
    int press;

    status = work->pad->status;
    press = work->pad->press;
    snake18st_status_clear(16);
    snake18st_set_action(work, snake18ut_stance_action(work, work->stance), 4);
    work->view.s[2] = (work->stance == 2) ? 320 : 0;
    camera_subject.v.eye.vy += work->view.s[2];
    if (!(status & 0x10)) {
        snake18ut_first_person_off(work);
        snake18st_set_state(work, snake18st_stance_states[work->stance]);
        return;
    }
    snake18st_view_pitch(work);
    snake18st_view_turn(work);
    if (press & 0x40) {
        if (work->stance == 0) {
            snake18st_set_state(work, snake18ut_crouch);
        } else {
            snake18st_set_state(work, snake18ut_stand);
            snake18st_status_clear(0x60);
        }
    }
}

// Look: against a wall (button 0x10 held; list 0 entry 4 standing, else 5, once); a direction pressed, or none held,
// back to the stance's state; button 0x40 to the other wall state.
void snake18st_look_wall(snake18_work *work, int time)
{
    int press;
    int action;

    press = work->pad->press;
    if (!(work->pad->status & 0x10)) {
        snake18ut_first_person_off(work);
        work->f910 = 2;
        return;
    }
    if (snake18st_status_test(16)) {
        snake18st_status_clear(16);
        if (work->stance == 0) {
            action = work->actions->lists[0][4];
        } else {
            action = work->actions->lists[0][5];
        }
        snake18st_set_action(work, action, 4);
    }
    if ((work->pad->press & 0xF000) || !(work->pad->status & 0xF000)) {
        snake18st_status_clear(0x10000);
        snake18st_set_state(work, snake18st_stance_states[work->stance]);
        camera_trap_clear();
        return;
    }
    if (press & 0x40) {
        if (work->stance == 0) {
            snake18st_set_state(work, snake18ut_wall_crouch);
        } else {
            snake18st_set_state(work, snake18ut_wall_stand);
            snake18st_status_clear(32);
        }
    }
}

// Look: in a crawlspace (list 0 entry 3); button 0x10 let go, lying again (status 0x8001 off); the view's pitch
// and turn.
void snake18st_look_crawlspace(snake18_work *work, int time)
{
    unsigned char *acts;

    acts = work->actions->lists[0];
    snake18st_status_clear(16);
    snake18st_set_action(work, acts[3], 4);
    if (!(work->pad->status & 0x10)) {
        work->lean_time = 0;
        snake18st_set_state(work, snake18st_crawlspace_lie);
        snake18st_status_clear(0x8001);
    }
    snake18st_view_pitch(work);
    snake18st_view_turn(work);
}

// Look: hit (button 0x10 let go, the view back); down, any other button gets up; the view 320 higher; but in the
// light hit, snake18ut_view_from_head.
void snake18st_look_hit(snake18_work *work, int time)
{
    if (!(work->pad->status & 0x10)) {
        snake18ut_first_person_off(work);
    }
    if (work->state == snake18st_down && (work->pad->press & ~0x10)) {
        snake18st_set_state(work, snake18st_down_rise);
        snake18st_status_clear(64);
    }
    camera_subject.v.eye.vy += 320;
    if (work->state != snake18st_hit) {
        snake18ut_view_from_head(work);
    }
}

// Look: in the box (list 6 entry 2); button 0x10 let go, the view back and the box again.
void snake18st_look_box(snake18_work *work, int time)
{
    snake18st_status_clear(16);
    snake18st_set_action(work, work->actions->lists[6][2], 4);
    if (!(work->pad->status & 0x10)) {
        snake18ut_first_person_off(work);
        snake18st_set_state(work, snake18st_box);
    }
}

// Look: the sneeze; the view shaking less each frame for 32 frames.
void snake18st_look_sneeze(snake18_work *work, int time)
{
    int n;

    if (!(work->pad->status & 0x10)) {
        snake18ut_first_person_off(work);
    }
    if (time <= 32) {
        n = 32 - time;
    } else {
        n = 0;
    }
    camera_subject.v.eye.vy += rand_below(16) * n;
}

// The weapon's press state with its frame count, for a weapon of kind 0x40 while aiming (status 0x800).
void snake18st_weapon_act(snake18_work *work)
{
    snake18st_fn fn;

    if ((work->weapon_kind & 0x40) && snake18st_status_test(0x800)) {
        fn = work->press_state;
        if (fn) {
            fn(work, work->press_time++);
        }
    }
}

// State: aiming the weapon (list 0 entry 1).
void snake18st_aim(snake18_work *work, int time)
{
    if (time == 0) {
        work->routine = snake18st_routine_aim;
        work->look = snake18ut_routine_none;
        snake18st_set_action(work, work->actions->lists[0][1], 4);
    }
}

// State: starting to walk with the weapon (list 1 entry 1).
void snake18st_aim_walk_start(snake18_work *work, int time)
{
    if (time == 0) {
        work->routine = snake18st_routine_aim_walk_start;
        work->look = snake18ut_routine_none;
        snake18st_status_set(16);
        snake18st_set_action(work, work->actions->lists[1][1], 4);
    }
}

// State: walking aiming the weapon (list 1 entry 0).
void snake18st_aim_walk(snake18_work *work, int time)
{
    if (time == 0) {
        work->routine = snake18st_routine_aim_walk;
        work->look = snake18ut_routine_none;
        snake18st_status_set(16);
        snake18st_set_action(work, work->actions->lists[1][0], 4);
    }
}

// State: steering the Nikita's missile (list 4 entry 4, then 0), turned towards it; from frame 8, without it,
// standing.
// Not built: kept as assembly until it matches (open-items.md).
void snake18st_nikita(snake18_work *work, int time)
{
    SVECTOR d;

    if (time == 0) {
        work->routine = snake18ut_routine_none;
        work->look = snake18ut_routine_none;
        snake18st_set_action(work, work->actions->lists[4][4], 4);
        snake18st_set_override(work, 0, 4, 0);
    }
    if (work->body.head.action_state) {
        snake18st_set_action(work, work->actions->lists[4][0], 4);
    }
    if (time >= 8) {
        if (!rmissile.guided) {
            snake18st_set_state(work, snake18ut_stand);
            snake18st_flags_clear(work, 4);
        } else {
            vec_sub(&rmissile.pos, &work->ctrl.pos, &d);
            work->ctrl.turn.vy = vec_dir(&d);
        }
    }
}

// Press state: the PSG1. Standing, list 0 entry 2 and 4 frames; then crouching (list 2 entry 0) and lying, the
// first-person view (list 4 entry 0), its eye at part 4 and, with status 0x800000, the view shaking by hit_time.
void snake18st_psg1(snake18_work *work, int time)
{
    MATRIX m;

    if (time == 0) {
        work->routine = snake18st_routine_psg1;
        work->look = snake18st_routine_psg1;
        snake18st_status_clear(16);
        snake18st_status_set(0x8000);
        camera_cam.mode = 0;
        work->body_wait = 0;
        switch (work->stance) {
        case 0:
            snake18st_set_action(work, work->actions->lists[0][2], 4);
            work->f904.vy = -128;
            work->f912 = 0;
            break;
        case 1:
            work->f912 = 1;
            break;
        case 2:
            work->f912 = 3;
            break;
        }
    }
    switch (work->f912) {
    case 0:
        if (time == 4) {
            work->f912 = 1;
        }
        break;
    case 1:
        work->stance = 1;
        snake18st_status_set(32);
        snake18st_set_action(work, work->actions->lists[2][0], 4);
        work->f912 = 2;
        break;
    case 2:
        if (work->body.head.action_state) {
            work->f912 = 3;
        }
        break;
    case 3:
        camera_cam.mode = 1;
        work->body_wait = -4;
        snake18st_status_set(64);
        snake18ut_first_person_on(work);
        work->stance = 2;
        work->ctrl.turn.vx = work->f902;
        snake18st_status_clear(0x8020);
        snake18st_set_action(work, work->actions->lists[4][0], 4);
        work->f912 = 4;
        break;
    default:
        geom_set_matrix(&work->body.head.objs->parts[4].world);
        geom_move(&snake18st_psg1_eye);
        ReadRotMatrix(&m);
        camera_subject.v.eye.vx = m.t[0];
        camera_subject.v.eye.vy = m.t[1];
        camera_subject.v.eye.vz = m.t[2];
        if (snake18st_status_test(0x800000) && camera_cam.mode != 0) {
            camera_subject.v.eye.vy += rand_below(16) * work->hit_time;
        }
        break;
    }
}

// Press state: the Stinger (list 4 entry 0), standing.
void snake18st_stinger(snake18_work *work, int time)
{
    if (time == 0) {
        work->routine = snake18st_routine_stinger;
        work->look = snake18st_routine_stinger;
        snake18st_set_action(work, work->actions->lists[4][0], 4);
        work->stance = 0;
        snake18st_status_clear(0x8060);
    }
}

// State: placing C4 (list 4 entry 5, crouching); with 16 placed, or bit 0 of snake18ut_floor_n, standing.
void snake18st_c4_floor(snake18_work *work, int time)
{
    if (time == 0) {
        if (bakudan_count >= 16 || (snake18ut_floor_n & 1)) {
            snake18st_set_state(work, snake18ut_stand);
            return;
        }
        work->routine = snake18st_routine_c4_floor;
        work->look = snake18ut_routine_none;
        work->stance = 1;
        snake18st_flags_set(work, 4);
        snake18st_status_set(32);
        snake18st_set_action(work, work->actions->lists[4][5], 4);
        snake18st_status_clear(16);
    }
}

// State: C4 on the held target (list 4 entry 6): moved a quarter of the way to its centre each of the first 4
// frames, the bomb made at frame 6 (sound 49); with 16 placed, standing.
void snake18st_c4_target(snake18_work *work, int time)
{
    SVECTOR *v;
    target *t;

    v = &work->f838;
    if (time == 0) {
        if (bakudan_count >= 16) {
            snake18st_set_state(work, snake18ut_stand);
            return;
        }
        work->routine = snake18ut_routine_none;
        work->look = snake18ut_routine_none;
        snake18st_flags_set(work, 4);
        snake18st_set_action(work, work->actions->lists[4][6], 4);
        t = work->held;
        geom_transform(&snake18st_c4_at, v, 1);
        vec_sub(&t->center, v, v);
        v->vx /= 4;
        v->vy /= 4;
        v->vz /= 4;
    }
    if (time < 4) {
        vec_add(&work->ctrl.step, v, &work->ctrl.step);
    }
    if (time == 6) {
        sound_play_at(&work->ctrl.pos, 49);
        bakudan_new((MATRIX *)work->held->c4, &snake18st_c4_offset, 1, work->player);
        work->f85C = 5;
        work->held->damaged &= ~0x40;
        work->held = 0;
    }
    if (work->body.head.action_state) {
        snake18st_set_state(work, snake18ut_stand);
        snake18st_flags_clear(work, 4);
    }
}

// Second state: C4 on a wall (list 4 entry 6 standing, else 7, as an override), facing the wall; f85C 3 at frame 6
// standing or 14 crouching.
void snake18st_c4_wall(snake18_work *work, int time)
{
    int stance;
    int action;

    stance = work->stance;
    work->ctrl.turn.vy = snake18ut_wall_dir;
    if (time == 0) {
        if (stance == 0) {
            action = work->actions->lists[4][6];
        } else {
            action = work->actions->lists[4][7];
        }
        snake18st_set_override(work, action, 4, 0xFFFF);
    }
    if ((stance == 0 && time == 6) || (stance == 1 && time == 14)) {
        work->f85C = 3;
    }
    if (work->body.head.override_state != 0 || work->body.head.override == 0) {
        snake18st_set_override(work, 0, 4, 0);
        work->unique_state = 0;
        snake18st_flags_clear(work, 0x100);
    }
}

// Press state: placing a claymore (list 4 entry 0, crouching); with 8 placed, or bit 0 of snake18ut_floor_n,
// standing.
void snake18st_claymore(snake18_work *work, int time)
{
    if (time == 0) {
        if (jirai_count == 8 || (snake18ut_floor_n & 1)) {
            snake18st_set_state(work, snake18ut_stand);
            return;
        }
        work->routine = snake18st_routine_claymore;
        work->look = snake18ut_routine_none;
        work->stance = 1;
        snake18st_flags_set(work, 4);
        snake18st_status_set(32);
        snake18st_set_action(work, work->actions->lists[4][0], 4);
        snake18st_status_clear(16);
    }
}

// Routine: aiming the weapon; out of the aim (status 0x800), standing; without a direction, list 0 entry 1; with
// button 0x40 or a weapon of kind 8, walking; turned right round, the aim's turn; else turning in place.
void snake18st_routine_aim(snake18_work *work, int time)
{
    int status;

    snake18st_status_clear(16);
    if (!snake18st_status_test(0x800)) {
        snake18st_set_override(work, 0, 4, 0);
        snake18st_set_state(work, snake18ut_stand);
        return;
    }
    if (snake18ut_pad_dir < 0) {
        snake18st_set_action(work, work->actions->lists[0][1], 4);
        return;
    }
    status = work->pad->status;
    snake18st_status_set(16);
    if ((status & 0x40) || (work->weapon_kind & 8)) {
        snake18st_set_state(work, snake18st_aim_walk_start);
        return;
    }
    if (snake18ut_angle_side(work->ctrl.turn.vy, snake18ut_pad_dir) == 3 && snake18st_can_turn(work)) {
        work->f924 = snake18ut_pad_dir;
        snake18st_set_state(work, snake18ut_aim_turn);
        return;
    }
    snake18ut_turn_in_place(work);
}

// Routine: starting to walk with the weapon; at frame 2 with a direction, walking aiming; at the action's end the
// aim.
void snake18st_routine_aim_walk_start(snake18_work *work, int time)
{
    if (time == 2 && snake18ut_pad_dir >= 0) {
        snake18st_set_state(work, snake18st_aim_walk);
        return;
    }
    if (work->body.head.action_state) {
        snake18st_set_state(work, snake18st_aim);
        snake18st_status_clear(16);
    }
}

// Routine: walking aiming the weapon; out of the aim, walking; for 5 frames without a direction (or without button
// 0x40, for a weapon not of kind 8), the aim; turned to the direction, away from walls.
void snake18st_routine_aim_walk(snake18_work *work, int time)
{
    int v;

    if (!snake18st_status_test(0x800)) {
        snake18st_set_override(work, 0, 4, 0);
        snake18st_set_state(work, snake18ut_walk);
        return;
    }
    if (snake18ut_pad_dir < 0 || (!(work->weapon_kind & 8) && !(work->pad->status & 0x40))) {
        if (++work->f912 >= 5) {
            snake18st_status_clear(16);
            snake18st_set_state(work, snake18st_aim);
            return;
        }
    } else {
        work->f912 = 0;
    }
    if (snake18ut_pad_dir < 0) {
        v = work->ctrl.turn.vy;
    } else {
        v = snake18ut_away_from_wall(work, snake18ut_pad_dir);
    }
    work->ctrl.turn.vy = v;
    snake18ut_lean_turn(work, v);
}

// The weapon's aim at the nearest target from part 6 (homing_find): the pitch at most 64 a frame (the arm's half as
// much again), the heading turned to it.
void snake18st_auto_aim(snake18_work *work)
{
    int dir;
    int pitch;
    int d;

    homing_find(&work->body.head.objs->parts[6].world, work->ctrl.rot.vy, &dir, &pitch, work->ctrl.map->bits);
    d = work->adjust[2].vx - pitch;
    if (d > 64) {
        pitch = work->adjust[2].vx - 64;
    } else if (d < -64) {
        pitch = work->adjust[2].vx + 64;
    }
    work->adjust[2].vx = pitch;
    work->adjust[6].vx = pitch;
    work->adjust[7].vx = pitch * 3 / 2;
    if (dir >= 0) {
        work->ctrl.turn.vy = dir;
    }
}

// Press state: the reload (list 4 entry 1 as an override, the magazine dropped); at frame 16 the magazine filled
// (sound 47); at its end firing again, or with the button let go the raise and the stance's state.
void snake18st_weapon_reload(snake18_work *work, int time)
{
    int mask;
    int size;
    int rounds;

    mask = snake18st_status_test(16) ? 1022 : 0xFFFF;
    if (time == 0) {
        GM_ConfigMotionAdjust(&work->body.head, 0);
        anime_magazine_drop(&work->body.head.objs->parts[4].world);
        snake18st_set_override(work, work->actions->lists[4][1], 4, mask);
    }
    snake18ut_set_mask(work, mask);
    if (time == 16) {
        size = gamed_mag_size;
        rounds = D_800B7534.ammo[work->weapon];
        if (size > 0 && size < rounds) {
            rounds = size;
        }
        gamed_mag_size = size;
        gamed_mag_rounds = rounds;
        sound_play_at(&work->ctrl.pos, 47);
    }
    if (work->body.head.override_state) {
        snake18ut_set_press(work, snake18st_weapon_fire);
        if (!(work->pad->status & 0x80)) {
            snake18st_status_clear(0x800);
            snake18st_set_override(work, 0, 4, 0);
            snake18ut_set_press(work, snake18ut_weapon_raise);
            snake18st_set_state(work, snake18st_stance_states[work->stance]);
        }
    }
}

// Press state: firing (list 4 entry 0, 4 on a shot; kind 1 while held, else on release; kind 2 aims itself), the
// reload when the magazine is out, the Nikita (kind 0x80) steered; held off 5 frames, or an empty magazine, the raise.
void snake18st_weapon_fire(snake18_work *work, int time)
{
    int mask;
    int kind;
    int fire;
    int status;
    int release;
    int n;

    mask = snake18st_status_test(16) ? 1022 : 0xFFFF;
    kind = work->weapon_kind;
    fire = 0;
    if (time == 0) {
        snake18st_set_override(work, work->actions->lists[4][0], 4, mask);
        fire = work->f910;
        work->f86C = 0;
        if (kind & 2) {
            GM_ConfigMotionAdjust(&work->body.head, work->adjust);
        }
    }
    snake18ut_set_mask(work, mask);
    if (gamed_mag_rounds == 0 && gamed_mag_size != 0 && D_800B7534.ammo[work->weapon] > 0) {
        snake18ut_set_press(work, snake18st_weapon_reload);
        return;
    }
    if (snake18ut_pad_dir < 0 && (kind & 2)) {
        snake18st_auto_aim(work);
    }
    status = work->pad->status;
    release = work->pad->release;
    n = 1;
    if (((kind & 1) && (status & 0x80)) || (release & 0x80)) {
        fire = 1;
    }
    if (fire) {
        n |= 2;
    }
    work->f85C = n;
    switch (work->f86C) {
    case 0:
        if (n & 2) {
            work->f86C = 1;
            snake18st_set_override(work, work->actions->lists[4][4], 2, mask);
            if (kind & 0x80) {
                snake18st_set_state(work, snake18st_nikita);
                snake18st_status_clear(0x810);
                snake18st_flags_set(work, 4);
                return;
            }
        }
        break;
    case 1:
        if (work->body.head.override_state && !(kind & 1)) {
            work->f86C = 0;
            snake18st_set_override(work, work->actions->lists[4][0], 2, mask);
        }
        break;
    }
    if (!(status & 0x80) || *work->rounds == 0) {
        if (++work->f86E >= 5 || (kind & 1)) {
            snake18ut_set_press(work, snake18ut_weapon_raise);
            GM_ConfigMotionAdjust(&work->body.head, 0);
            snake18st_status_clear(0x800);
        }
    } else {
        work->f86E = 0;
    }
}

// Routine: the PSG1's view (from its fourth step): reload when out, fire on release, the scope turned by a direction;
// every 90 frames once var_link[73] is out, the sway (action 152; var_link[13] & 4 cleared, and ending it when set).
void snake18st_routine_psg1(snake18_work *work, int time)
{
    int size;
    int rounds;
    int n;
    int x;
    int y;
    SVECTOR *r;

    if (work->f912 < 3) {
        return;
    }
    if (gamed_mag_rounds == 0 && D_800B7534.ammo[9] > 0) {
        rounds = D_800B7534.ammo[9];
        size = gamed_mag_size;
        if (size > 0 && size < rounds) {
            rounds = size;
        }
        gamed_mag_size = size;
        gamed_mag_rounds = rounds;
    }
    n = 1;
    if (work->pad->release & 0x80) {
        n = 3;
    }
    work->f85C = n;
    if (work->pad->status & 0xF000) {
        snake18st_scope_pitch(work);
        snake18st_scope_turn(work);
    }
    r = work->body.head.objs->rots;
    x = r->vx;
    y = r->vy;
    if (work->body.head.action == 152) {
        work->ctrl.turn.vy += y - work->f86C;
        work->ctrl.turn.vx += x - work->f86E;
    }
    work->f86C = y;
    work->f86E = x;
    if (var_link[73] > 0) {
        var_link[73]--;
    }
    if (work->body.head.action == work->actions->lists[4][0]) {
        if (++work->f910 == 90) {
            work->f910 = 0;
            if (var_link[73] <= 0) {
                var_link[13] &= ~4;
                snake18st_set_action(work, 152, 4);
            }
        }
    } else if (work->body.head.action_state || (var_link[13] & 4)) {
        GM_ConfigObjectAction(&work->body.head, work->actions->lists[4][0], 0, 4);
    }
}

// Routine: the Stinger's view, moved while a direction is held (its fields set first); fired on release with a
// round left.
void snake18st_routine_stinger(snake18_work *work, int time)
{
    int n;

    n = 1;
    if ((work->pad->release & 0x80) && *work->rounds > 0) {
        n = 3;
    }
    work->f85C = n;
    if (work->pad->status & 0xF000) {
        work->view.s[0] = 1;
        work->view.s[3] = 512;
        work->view.s[4] = 512;
        work->view.s[5] = 32;
        work->view.s[6] = 32;
        work->view.s[7] = 32;
        work->view.s[8] = 32;
        snake18st_view_pitch(work);
        snake18st_view_turn(work);
        snake18ut_view_reset(work);
    }
}

// Press state: a grenade (list 4 entry 0, sound 44): the pin's override (list 0 entry 0), held until the button is
// let go, the throw (list 4 entry 4) and at its sixth frame the grenade made; after it, out of the aim.
void snake18st_weapon_grenade(snake18_work *work, int time)
{
    int mask;
    int n;
    int frame;

    mask = snake18st_status_test(16) ? 1022 : 0xFFFF;
    if (time == 0) {
        snake18st_set_override(work, work->actions->lists[4][0], 4, mask);
        work->f86C = 0;
        sound_play_at(&work->ctrl.pos, 44);
    }
    snake18ut_set_mask(work, mask);
    n = 1;
    frame = work->m.b.frame;
    switch (work->f86C) {
    case 0:
        if (work->body.head.override_state) {
            snake18st_set_override(work, work->actions->lists[0][0], 1, mask);
            work->f86C = 1;
        }
        break;
    case 1:
        if (!(work->pad->status & 0x80)) {
            snake18st_set_override(work, work->actions->lists[4][4], 1, mask);
            work->f86C = 2;
        }
        break;
    case 2:
        if (frame == 6) {
            n = 3;
            work->f86C = 3;
        }
        break;
    case 3:
        n = 0;
        if (work->body.head.override_state) {
            snake18st_set_override(work, 0, 4, 0);
            snake18st_status_clear(0x800);
        }
        break;
    }
    work->f85C = n;
}

// Routine: placing C4 on the floor; from frame 6, the button let go, list 4 entry 8 and the bomb made; at its end
// standing.
void snake18st_routine_c4_floor(snake18_work *work, int time)
{
    int done;

    work->f85C = 1;
    if (time >= 6) {
        done = work->f910;
        if (done == 0) {
            snake18ut_turn_to_pad(work);
        }
        if (!(work->pad->status & 0x80) && done == 0) {
            snake18st_set_action(work, work->actions->lists[4][8], 1);
            done = 1;
            work->f910 = 1;
            work->f85C |= 2;
        }
        if (done && work->body.head.action_state) {
            snake18st_set_state(work, snake18ut_stand);
            snake18st_status_clear(32);
            snake18st_flags_clear(work, 4);
        }
        work->f904.vy = -100;
    }
}

// Routine: placing a claymore; from frame 6, its laser sight shown (its texture's rows moving with the frame), the
// button let go, list 4 entry 4 and the mine made; at its end the sight hidden and standing.
void snake18st_routine_claymore(snake18_work *work, int time)
{
    int done;
    int v;
    int i;
    POLY_GT4 *p;
    dg_texture *tex;
    int u;
    int u2;

    work->f85C = 1;
    if (time >= 6) {
        done = work->f910;
        if (done == 0) {
            snake18ut_turn_to_pad(work);
            work->prim->groups = dg_shown_groups;
            work->prim->flags &= ~0x100;
            geom_read_matrix_2(&work->prim->world);
            if (!(work->pad->status & 0x80)) {
                snake18st_set_action(work, work->actions->lists[4][4], 1);
                done = 1;
                work->f910 = 1;
                work->f85C |= 2;
            }
        }
        v = gv_frame_count & 63;
        if (v > 32) {
            v = 64 - v;
        }
        p = (POLY_GT4 *)work->prim->packs[gv_frame_count & 1];
        tex = work->tex;
        u = tex->u;
        u2 = u + 63;
        v += tex->v;
        for (i = 0; i < 2; i++) {
            p->u0 = u;
            p->v0 = v;
            p->u1 = u2;
            p->v1 = v;
            p->u2 = u;
            p->v2 = v;
            p->u3 = u2;
            p->v3 = v;
            p++;
        }
        if (done && work->body.head.action_state) {
            snake18st_flags_clear(work, 4);
            snake18st_status_clear(32);
            work->prim->flags |= 0x100;
            snake18st_set_state(work, snake18ut_stand);
        }
        work->f904.vy = -100;
    }
}

// State: a throw (list 4 entry 4 within the first reach, 5 within the second): f848 our turn half round, moved a
// quarter of the way to the held target for its first 4 frames, then let go; out of reach or class 0x20, the stance.
void snake18st_throw(snake18_work *work, int time)
{
    snake_hit *h;
    int action;
    target *t;
    SVECTOR *v;

    if (time == 0) {
        h = snake18st_reach_throw;
        work->routine = snake18ut_routine_none;
        work->look = snake18ut_routine_none;
        snake18st_status_clear(16);
        action = work->actions->lists[4][4];
        if (!snake18ut_reach(work, h)) {
            h++;
            action = work->actions->lists[4][5];
            if (!snake18ut_reach(work, h)) {
                snake18st_set_state(work, snake18st_stance_states[work->stance]);
                return;
            }
        }
        if (work->held->class & 0x20) {
            snake18st_release_held(work, 2);
            snake18st_set_state(work, snake18st_stance_states[work->stance]);
            return;
        }
        snake18st_flags_set(work, 4);
        snake18st_set_action(work, action, 4);
        work->f848 = work->ctrl.rot;
        work->f848.vy += 2048;
        v = &work->f838;
        t = work->held;
        geom_transform(&h->pos, v, 1);
        vec_sub(&t->center, v, v);
        v->vx /= 4;
        v->vy /= 4;
        v->vz /= 4;
    }
    if (time < 4) {
        vec_add(&work->ctrl.step, &work->f838, &work->ctrl.step);
    }
    if (work->body.head.action_state) {
        snake18st_flags_clear(work, 4);
        snake18st_release_held(work, 2);
        snake18st_set_state(work, snake18ut_stand);
    }
}

// State: a punch (list 4 entry 2).
void snake18st_punch(snake18_work *work, int time)
{
    if (time == 0) {
        work->routine = snake18st_routine_punch;
        work->look = snake18ut_routine_none;
        snake18st_status_clear(16);
        snake18st_set_action(work, work->actions->lists[4][2], 1);
        work->f910 = 0;
        snake18st_flags_set(work, 4);
    }
}

// State: a grab (list 6 entry 0) of a target within reach, not of class 0x20 and not while status 0x800000: moved a
// quarter of the way to it each of the first 4 frames, then holding it.
void snake18st_grab(snake18_work *work, int time)
{
    SVECTOR *rot;
    SVECTOR *v;

    if (time == 0) {
        work->routine = snake18ut_routine_none;
        work->look = snake18ut_routine_none;
        work->f924 = 0;
        snake18st_status_clear(16);
        if (!snake18ut_reach(work, &snake18st_reach_grab) || (work->held->class & 0x20) ||
            snake18st_status_test(0x800000)) {
            snake18st_release_held(work, 2);
            snake18st_set_state(work, snake18ut_stand);
            return;
        }
        rot = &work->ctrl.rot;
        geom_place(&work->held->center, rot);
        v = &work->f838;
        geom_transform(&snake18st_grab_at, v, 1);
        geom_place(&work->ctrl.pos, rot);
        vec_sub(v, &work->ctrl.pos, v);
        v->vx /= 4;
        v->vy /= 4;
        v->vz /= 4;
        snake18st_set_action(work, work->actions->lists[6][0], 4);
        snake18st_flags_set(work, 4);
    }
    if (time < 4) {
        vec_add(&work->ctrl.step, &work->f838, &work->ctrl.step);
    } else {
        snake18st_set_state(work, snake18st_hold);
    }
}

// State: holding (list 6 entry 0), the held target given the action's number.
void snake18st_hold(snake18_work *work, int time)
{
    int action;

    if (time == 0) {
        work->routine = snake18st_routine_hold;
        work->look = snake18ut_routine_none;
        action = work->actions->lists[6][0];
        snake18st_set_action(work, action, 4);
        work->held->hit_kind = action;
    }
}

// State: choking (list 4 entry 6), the held target given the action's number.
void snake18st_choke(snake18_work *work, int time)
{
    int action;

    if (time == 0) {
        work->routine = snake18st_routine_choke;
        work->look = snake18ut_routine_none;
        action = work->actions->lists[4][6];
        snake18st_set_action(work, action, 4);
        work->held->hit_kind = action;
    }
}

// State: the choke's end (list 4 entry 7): the held target takes 5 and loses one of f2A; then let go, standing.
void snake18st_choke_end(snake18_work *work, int time)
{
    int action;
    target *t;

    if (time == 0) {
        action = work->actions->lists[4][7];
        work->routine = snake18ut_routine_none;
        work->look = snake18ut_routine_none;
        t = work->held;
        snake18st_set_action(work, action, 4);
        t->hit_kind = action;
        t->taken = 5;
        t->f2A--;
        work->f924 = 0;
    }
    if (work->body.head.action_state) {
        snake18st_release_held(work, 2);
        snake18st_set_state(work, snake18ut_stand);
        snake18st_flags_clear(work, 4);
    }
}

// State: dragging the held target (list 6 entry 1), walking backwards; without a direction or the button, or with
// the target's life gone, holding again.
void snake18st_drag(snake18_work *work, int time)
{
    int action;

    if (time == 0) {
        work->routine = snake18ut_routine_none;
        work->look = snake18ut_routine_none;
        action = work->actions->lists[6][1];
        snake18st_status_set(16);
        snake18st_set_action(work, action, 4);
        work->held->hit_kind = action;
    }
    if (snake18ut_pad_dir < 0 || !(work->pad->status & 0x80) || work->held->life <= 0) {
        snake18st_set_state(work, snake18st_hold);
    } else {
        work->ctrl.turn.vy = snake18ut_pad_dir + 2048;
    }
}

// Routine: the punch's three blows, turned to the nearest target within 2,000: each a hit sound (52, 52, 53) or a
// miss (56, 56, 57) at frames 4, 11 and 22, the second and third only with button 0x20 pressed in time.
void snake18st_routine_punch(snake18_work *work, int time)
{
    int dir;
    int pitch;

    homing_find_within(&work->body.head.objs->parts[6].world, work->ctrl.rot.vy, &dir, &pitch, work->ctrl.map->bits,
                       2000, 512);
    if (dir >= 0) {
        work->ctrl.turn.vy = dir;
    }
    if (time == 4) {
        sound_play_at(&work->ctrl.pos, snake18ut_blow_hit(work, &snake18st_punch_1) ? 52 : 56);
    }
    if (time == 8) {
        if (!(work->f910 & 0x20)) {
            snake18st_set_state(work, snake18ut_stand);
            snake18st_status_clear(0x800);
            snake18st_flags_clear(work, 4);
            return;
        }
        work->f910 &= ~0x20;
    }
    if (time == 11) {
        sound_play_at(&work->ctrl.pos, snake18ut_blow_hit(work, &snake18st_punch_2) ? 52 : 56);
    }
    if (time == 13) {
        if (!(work->f910 & 0x20)) {
            snake18st_set_state(work, snake18ut_stand);
            snake18st_status_clear(0x800);
            snake18st_flags_clear(work, 4);
            return;
        }
        work->f910 = 0;
    }
    if (time == 22) {
        sound_play_at(&work->ctrl.pos, snake18ut_blow_hit(work, &snake18st_punch_3) ? 53 : 57);
    }
    if (work->body.head.action_state) {
        snake18st_set_state(work, snake18ut_stand);
        snake18st_status_clear(0x800);
        snake18st_flags_clear(work, 4);
        return;
    }
    work->f910 |= work->pad->press;
    snake18st_status_set(0x800);
}

// Routine: holding; a target with life and of class 2: button 0x80 pressed chokes, held drags (with a direction),
// let go for 9 frames lets go of it; else let go and standing.
void snake18st_routine_hold(snake18_work *work, int time)
{
    target *t;
    int press;
    int status;

    t = work->held;
    if (t->life <= 0 || !(t->class & 2)) {
        snake18st_release_held(work, 2);
        snake18st_set_state(work, snake18ut_stand);
        snake18st_flags_clear(work, 4);
        return;
    }
    press = work->pad->press;
    status = work->pad->status;
    if (press & 0x80) {
        snake18st_set_state(work, snake18st_choke);
        snake18st_flags_clear(work, 4);
        return;
    }
    if (!(status & 0x80)) {
        if (++work->f910 >= 9) {
            snake18st_release_held(work, 2);
            snake18st_set_state(work, snake18ut_stand);
            snake18st_flags_clear(work, 4);
        }
        return;
    }
    work->f910 = 0;
    if (snake18ut_pad_dir >= 0) {
        snake18st_set_state(work, snake18st_drag);
    }
}

// Routine: choking; on its first frame and each press of 0x80 the target loses one of f2A, at the 11th the choke's
// end; at the action's end holding again.
void snake18st_routine_choke(snake18_work *work, int time)
{
    if (time == 0 || (work->pad->press & 0x80)) {
        work->held->f2A--;
        if (++work->f924 >= 11) {
            snake18st_set_state(work, snake18st_choke_end);
            return;
        }
    }
    if (work->body.head.action_state) {
        snake18st_set_state(work, snake18st_hold);
    }
}

// The walk's footsteps (status 16 alone of 0x10054): sound 169 at the action's frame 8, 168 at 16.
void snake18st_footsteps(snake18_work *work)
{
    if ((gamed_flags & 0x10054) == 16) {
        if (player_action_frame == 8) {
            sound_play_at(&gamed_player_pos, 169);
        } else if (player_action_frame == 16) {
            sound_play_at(&gamed_player_pos, 168);
        }
    }
}

// Last each frame (snake18.c's act): heights and the fall; unless status 0x80, the checks, a debug page (pad 2's 0x20),
// the state, look or routine (status 1), press state, unique.c's, radius, step, action, footsteps; dead, wall mask 4.
void snake18st_frame(snake18_work *work)
{
    int h;
    int t;
    void *f;

    h = work->body.head.height;
    work->ctrl.height = h;
    if (h < 500) {
        h = 500;
    }
    work->body_target->size.vy = h;
    if (work->f904.vy < 0 && work->ctrl.level_hit) {
        work->f904.vy = 0;
    }
    work->f904.vy -= 32;
    if (snake18st_status_test(0x80)) {
        return;
    }
    if (snake18st_status_test(0x20000000)) {
        work->pad = &snake18st_pad_none;
    }
    work->f85C = 0;
    snake18ut_lie_pitch(work);
    work->ctrl.turn.vz = 0;
    snake18ut_surroundings(work);
    snake18ut_take_messages(work);
    snake18ut_sneeze_check(work);
    snake18ut_sneeze_over_check(work);
    snake18ut_none(work);
    snake18ut_crawlspace_check(work);
    snake18ut_hits(work);
    snake18ut_vibrate(work);
    snake18ut_weapon_change(work);
    snake18ut_item_change(work);
    snake18ut_drop_empty(work);
    snake18ut_view_body(work);
    snake18ut_act_start(work);
    if (pads[1].status & 0x20) {
        menu_text_at(32, 16, 0);
        menu_printf(snake18st_pos_text_2, work->ctrl.pos.vx, work->ctrl.pos.vy, work->ctrl.pos.vz);
        menu_printf(snake18st_floor_text, work->ctrl.ceiling, work->ctrl.floor);
        menu_printf(snake18st_status_text, gamed_flags);
        menu_printf(snake18st_weapon_text, work->weapon);
        menu_printf(snake18st_item_text, work->item);
        menu_printf(snake18st_flag_text, work->flags);
        menu_printf(snake18st_stance_text, work->stance);
        if (var_link[13] & 1) {
            menu_printf(snake18st_wind_text);
        }
    }
    t = work->state_time;
    work->state_time = t + 1;
    ((snake18st_fn)work->state)(work, t);
    if (snake18st_status_test(1)) {
        f = work->look;
    } else {
        f = work->routine;
    }
    ((snake18st_fn)f)(work, t);
    snake18st_weapon_act(work);
    unique_act(work);
    work->ctrl.radius = approach_quarter(work->ctrl.radius, work->f900);
    work->ctrl.step.vy = work->f904.vy;
    player_action = work->body.head.action;
    player_action_frame = work->m.a.frame;
    snake18st_footsteps(work);
    snake18ut_look_button(work);
    if (work->body_target->life <= 0) {
        work->ctrl.wall_mask = 4;
    }
}

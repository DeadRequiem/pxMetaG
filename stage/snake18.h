// snake18.c: the player's work in d18a and s18a, shared with snake18st.c (its states) and unique.c. Fields go by
// their address until their use is known.
#ifndef SNAKE18_H
#define SNAKE18_H

#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "control.h"
#include "object.h"
#include "motion.h"
#include "target.h"
#include "pad.h"
#include "snake.h"

typedef struct {
    actor head;
    control ctrl;
    gm_object_full body;
    motion_ctrl m;
    motion_joint a_joints[17];
    motion_joint b_joints[17];
    SVECTOR rots[16];
    SVECTOR adjust[16];
    int zone;                           // the zone address of its place (zone_locate)
    MATRIX light[2];
    actor *shadow;
    int *shadow_visible;
    int flags;                          // 0x800: the camera's eye at its place, not its head
    target *body_target;
    target hit;
    target *held;                       // what a grab or a throw reached
    SVECTOR f838;                       // a move towards the held target's centre
    SVECTOR f840;
    SVECTOR f848;
    actor *weapon_actor;
    void *press_state;                  // the weapon's, run while aiming (snake18st_weapon_act)
    int press_time;
    int f85C;                           // the weapon's fire bits: 1, 2 a shot, 3
    short *rounds;                      // the weapon's rounds (D_800B7534.ammo's)
    int weapon;
    int weapon_kind;
    short f86C;                         // the press state's step (the PSG1's view: the last root turn)
    short f86E;                         // frames the button is let go (the PSG1's view: the last root pitch)
    dg_texture *tex;
    dg_prim *prim;                      // two textured squares under it
    SVECTOR prim_verts[4];
    actor *item_actor;
    int item;                           // 2 to 4 starts it in state snake18st_box
    int item_kind;
    pad_state *pad;
    snake_actions *actions;             // the weapon's seven lists of action numbers
    void *state;
    int state_time;
    void *unique_state;                 // a press state of its own, run by unique.c with flag 0x100
    int unique_time;
    void *routine;                      // run after the state, or the look with status bit 1
    void *look;
    snake_view view;
    unsigned short n_acts;              // a scripted act: its actions left, the actions, their headings
    unsigned short acts[4];
    short dirs[4];
    short end_dir;                      // the heading and stance at its end (< 0 as they are)
    short end_stance;
    short act_height;                   // the control's height as the acts begin
    int act_base;                       // the act's held action is act_base * 3 + 1
    int act_hit;                        // 1 when it starts from a hit (snake18st_act_hit)
    short body_wait;                    // frames to the body shown (> 0) or hidden (< 0) with the first-person view
    short life;                         // var_link[11] as last set
    char hit_time;                      // frames the body's targets stay off
    char f8FD;
    short stance;                       // kept in var_link[16] for the next player made
    short f900;
    short f902;
    SVECTOR f904;                       // vy: a fall's step, less 32 a frame
    char f90C;
    char f90D;
    char f90E;
    char unknown_90F[1];
    short f910;
    short f912;
    SVECTOR f914;
    SVECTOR f91C;
    short f924;
    short lean_time;                    // the lean's frames
    short f928;
    unsigned short act_motion;          // the script's 'o' option: the scripted acts' motion
    unsigned short sneeze_time;         // frames to the next sneeze (snake18ut_sneeze_check)
    unsigned short f92E;
    int player;                         // 1 or 2
    int f934;
    SVECTOR f938;                       // where the climb put it back
} snake18_work;

// snake18ut.c's, and its variables in each stage's data:
extern int snake18ut_pad_dir;           // an angle to turn to, < 0 none
extern int snake18ut_wall_dir;          // the wall touched's heading, < 0 none
extern int snake18ut_floor_n;           // the floor's flags; bit 0: no C4 or claymore placed
extern int snake18ut_wall_press;        // 1 against the wall head on, 2 or 4 to a side
void snake18ut_stick_check(snake18_work *work);
int snake18ut_angle_side(int a, int b);
void snake18ut_surroundings(snake18_work *work);
int snake18ut_away_from_wall(snake18_work *work, int a);
void snake18ut_lie_pitch(snake18_work *work);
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
void snake18ut_set_mask(snake18_work *work, int mask);
void snake18ut_set_press(snake18_work *work, void *state);
void snake18ut_bleed(snake18_work *work, int n);
void snake18ut_vibrate(snake18_work *work);
int snake18ut_blow_hit(snake18_work *work, snake_hit *h);
int snake18ut_reach(snake18_work *work, snake_hit *h);
void snake18ut_look_button(snake18_work *work);
void snake18ut_drop_empty(snake18_work *work);
void snake18ut_sneeze_check(snake18_work *work);
void snake18ut_sneeze_over_check(snake18_work *work);
void snake18ut_none(snake18_work *work);
void snake18ut_crawlspace_check(snake18_work *work);
void snake18ut_take_messages(snake18_work *work);
void snake18ut_act_start(snake18_work *work);
void snake18ut_targets_off(snake18_work *work, int time);
void snake18ut_targets_on(snake18_work *work);
void snake18ut_hits(snake18_work *work);
void snake18ut_weapon_change(snake18_work *work);
void snake18ut_item_change(snake18_work *work);
void snake18ut_stand(snake18_work *work, int time);
void snake18ut_crouch(snake18_work *work, int time);
void snake18ut_lie(snake18_work *work, int time);
void snake18ut_walk(snake18_work *work, int time);
void snake18ut_wall_stand(snake18_work *work, int time);
void snake18ut_wall_crouch(snake18_work *work, int time);
void snake18ut_routine_none(snake18_work *work, int time);
void snake18ut_crawlspace_pass(snake18_work *work, int time);
void snake18ut_aim_turn(snake18_work *work, int time);
void snake18ut_weapon_raise(snake18_work *work, int time);
void unique_act(snake18_work *work);
void snake18st_crawlspace_lie(snake18_work *work, int time);
void snake18st_box(snake18_work *work, int time);
void snake18st_frame(snake18_work *work);

#endif

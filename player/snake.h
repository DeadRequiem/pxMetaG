// The player's actor (2,672 bytes; made by snake_actor_new, in snake.c) and the helpers its states share
// (snakeutil.c).
#ifndef SNAKE_H
#define SNAKE_H

#include "sdk.h"
#include "dg.h"
#include "actor.h"
#include "control.h"
#include "object.h"
#include "motion.h"
#include "message.h"
#include "walk.h"
#include "target.h"
#include "pad.h"

// An attack's or a weapon's box: its place and push, turned by the matrix set, its size, and two values the
// target is given.
typedef struct {
    SVECTOR pos;
    SVECTOR size;
    SVECTOR dir;
    int f18;
    int f1C;
} snake_hit;

// A weapon's action numbers: seven lists, by stance (snake_work's actions points at one).
typedef struct {
    unsigned char *lists[7];
} snake_actions;

// Ten halfwords the first-person view keeps (snake_view_reset copies them from a table).
typedef struct {
    short s[10];
} snake_view;

// An action the script asks for (snake_do_events's messages 0x937A and 0xBE0A, 28923 and 12856), as its states
// read it.
typedef struct {
    unsigned short action;
    short a2;
    short a4;
    short a6;
    short flags;
    short height;
    short fC;
    short fE;
    SVECTOR pos;                        // 28923's place to walk to; pad: how near counts as there
    void *state;                        // the state to go back to
} snake_act;

typedef struct snake_work {
    actor head;
    control ctrl;
    gm_object_full body;
    motion_ctrl m;
    motion_joint a_joints[17];
    motion_joint b_joints[17];
    SVECTOR rots[16];
    SVECTOR adjust[16];                 // the parts' extra turns (GM_ConfigMotionAdjust)
    int f798;
    int f79C;                           // 2 lets a wall be pressed against at once
    int n_messages;
    message messages[8];                // newest first
    int zone;                           // the zone address of the player's place (zone_locate), also in
                                        // gamed_player_zone
    MATRIX light[2];                    // light and colour (DG_GetLightMatrix2)
    actor *shadow;                      // its shadow (NewHumanShadow2), destroyed with it
    int *shadow_visible;                // the shadow's flag: set each frame to whether player_shadow_off is 0
    unsigned short f890;                // homing_find_within's range and limit (snake_auto_aim)
    unsigned short f892;
    int flags;
    target *body_target;                // its body's
    target hit;                         // its attacks' and weapons'
    target *f8E4;                       // what an attack reached and holds
    SVECTOR f8E8;                       // a move toward f8E4's center (snake_state_c4_target)
    SVECTOR f8F0;
    SVECTOR f8F8;
    int f900;                           // frames counted by the hold states (snake_state_drag)
    actor *weapon_actor;
    void *f908;                         // a state, set when the weapon's button is pressed
    int f90C;
    int f910;
    short *f914;
    int weapon;                         // -1 none
    int weapon_kind;                    // the weapon's kind bits (weapon_kinds)
    short f920;
    short f922;
    dg_texture *f924;                   // texture 2267 (snake.c)
    dg_prim *f928;                      // a primitive using it (snake.c)
    SVECTOR f92C[4];                    // f928's points
    POLY_FT4 f94C[2];                   // per buffer; added to D_800B4358 while f99C counts down
    int f99C;                           // frames to show f94C; set to 4 when the weapon is fired empty
    actor *item_actor;
    int item;                           // -1 none; 8 and 13 are tested
    int item_kind;                      // the item's kind bits (item_kinds)
    pad_state *pad;
    unsigned char **actions;            // the weapon's action numbers by stance (a table's entry: 7 lists)
    void *state;                        // run each frame
    int state_time;
    void *f9BC;                         // a second state
    int f9C0;
    void *f9C4;                         // two routines the state runs
    void *f9C8;
    snake_view view;
    snake_act act;
    walk_route route;
    short fA1C;                         // first-person view: counts to 0 before the body shows (> 0) or hides
    short life;                         // var_link[11] as last set
    char fA20;
    char fA21[0xA22 - 0xA21];
    short fA22;
    short fA24;
    short fA26;
    SVECTOR fA28;                       // a push, a step or a lean, by state
    unsigned char fA30;                 // frames left of the PSG1's reload (snake_routine_psg1)
    unsigned char fA31;                 // frames left to sound 10 after vibrate_new_pattern (snake_routine_psg1)
    char fA32[0xA34 - 0xA32];
    short fA34;
    short fA36;
    SVECTOR fA38;                       // snake_look_lean's points to either side
    SVECTOR fA40;                       // pad: a count (snake_state_psg1, snake_routine_psg1)
    SVECTOR fA48;                       // pad: a count (snake_state_psg1, snake_routine_psg1)
    short fA50;
    short fA52;                         // 4 or 8: the side snake_look_lean last moved to
    short fA54;
    unsigned short motion;              // the motion's name code (GM_ConfigMotionControl)
    unsigned short fA58;                // frames counted to 900 while var_link[13] & 1 (snake_frame)
    char fA5A[0xA5C - 0xA5A];
    SVECTOR fA5C;                       // vy: a height above the floor some states keep
    SVECTOR fA64;                       // a fall's step, kept while flag 0x800000 lasts
    int fA6C;                           // a script procedure run when it dies, or -1
} snake_work;

extern snake_work *snake_actor;

void snake_set_state(snake_work *work, void *state);
void snake_set_action(snake_work *work, int action, int b);
void snake_set_override(snake_work *work, int action, int b, int mask);
int snake_status_test(int bits);
void snake_status_set(int bits);
void snake_status_clear(int bits);
void snake_flags_set(snake_work *work, int bits);
void snake_flags_clear(snake_work *work, int bits);
int snake_flags_test(snake_work *work, int bits);
int snake_line_dist(SVECTOR *from, hzd_handler *hzd, int flags, int mask);
void snake_floor_heights(hzd_handler *hzd, SVECTOR *pos, int *heights);
void snake_set_mask(snake_work *work, int mask);
void snake_weapon_clear(snake_work *work);
void snake_item_clear(snake_work *work);
void snake_update_life(snake_work *work);
int snake_is_dead(void);
int snake_current_item(void);
int snake_ration_ready(void);
void snake_take_messages(snake_work *work);

// snakestate.c: the states other files start.
void snake_state_stand(snake_work *work, int time);
void snake_state_crouch(snake_work *work, int time);
void snake_state_lie(snake_work *work, int time);
void snake_state_wall_stand(snake_work *work, int time);
void snake_state_wall_crouch(snake_work *work, int time);
void snake_state_get_up(snake_work *work, int time);
void snake_state_unarmed(snake_work *work, int time);
void snake_state_turn_over(snake_work *work, int time);
void snake_state_crawlspace_lie(snake_work *work, int time);
void snake_state_down_rise(snake_work *work, int time);
void snake_unique_knock(snake_work *work, int time);
void snake_state_script_act(snake_work *work, int time);
void snake_state_script_walk(snake_work *work, int time);
void snake_state_script_stance(snake_work *work, int time);
void snake_state_bomb_discard(snake_work *work, int time);
void snake_state_aim(snake_work *work, int time);
void snake_state_aim_walk(snake_work *work, int time);
void snake_unique_c4_wall(snake_work *work, int time);
void snake_state_punch(snake_work *work, int time);

#endif

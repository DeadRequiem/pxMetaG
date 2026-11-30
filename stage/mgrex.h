// REX (s17a, s17ar): its work, shared by mgrex.c, rexthnk.c (its moves and attacks) and rexsense.c (its senses).
#ifndef MGREX_H
#define MGREX_H

#include "sdk.h"
#include "actor.h"
#include "control.h"
#include "object.h"
#include "motion.h"
#include "target.h"
#include "hzd.h"
#include "menuman.h"

// 6,904 bytes; copied whole to mgrex_saved when it is made and when it goes.
typedef struct {
    actor head;
    control ctrl;
    gm_object_full body;                // "mgrexw"
    gm_object_full lleg;                // "mgrexll", on the body's root
    gm_object_full rleg;                // "mgrexrl", likewise
    MATRIX light[2];                    // light[0].t from the 'a' option (16 each)
    int name;
    int map;
    int f390;                           // 1 when made; cleared each frame after the act's three calls
    char unknown_394[0x398 - 0x394];
    int f398;                           // half the left leg's part 8 in z
    target feet[2];                     // the 's' option's damage, sized by f398
    control radome_ctrl;
    target *radome;                     // class 148, on the body's part 6; its life the 'd' option's first
    control pit_ctrl;
    target *pit;                        // on pit_liq's part 1; its life the 'd' option's third
    control f52C;
    target *f5A8;
    int opt_e[4];
    int opt_d[6];                       // the radome's life and a timer set on its hits, the pit's two, two more
    int opt_c[4];
    int opt_s[3];
    int opt_g[13];
    int opt_l[15];
    int opt_m[9];
    SVECTOR *m_goal;                    // the 'm' option's last: 1 the player's place
    SVECTOR places[6];                  // the 'p' option's three place and turn pairs, each pad read first
    SVECTOR g_at[2];                    // from the body's part 2
    int g_limits[4];
    SVECTOR l_at;                       // from the body's part 9
    int l_limits[3];
    SVECTOR m_at[2];                    // from each leg's part 1
    int state;                          // what mgrex_fight runs (1 to 7)
    int attack;                         // the attack chosen: 1 the guns, 2 the laser, 3 the missiles, 4 a stomp
    char unknown_704[0x70C - 0x704];
    int action;                         // the body's and legs' (rexthnk_action)
    int f710;
    char unknown_714[0x720 - 0x714];
    int lost;                           // 2 the radome, 1 the pit
    int walk_step;                      // the walk to a 'p' place (rexthnk_walk_place); -1 done
    char unknown_728[0x758 - 0x728];
    int timers[8];                      // counted down to 0 each frame of the fight
    int f778;
    int f77C;
    char unknown_780[0x794 - 0x780];
    SVECTOR aim_turn;                   // the laser's turn for the body's part 9; pad 1 while it fires
    char unknown_79C[0x7AC - 0x79C];
    int range_min;                      // of the 'g', 'l' and 'm' options' ranges
    int range_max;
    int range_mid;
    int range2_min;                     // the same less the 'c' option's
    int range2_max;
    int range2_mid;
    char unknown_7C4[0x7C8 - 0x7C4];
    motion_ctrl body_m;
    motion_joint body_a[11];
    motion_joint body_b[11];
    control body_ctrl;                  // the body's motion's turn and step
    SVECTOR body_rots[10];
    SVECTOR body_adjust[10];
    motion_ctrl lleg_m;
    motion_joint lleg_a[14];
    motion_joint lleg_b[14];
    control lleg_ctrl;
    SVECTOR lleg_rots[13];
    SVECTOR lleg_adjust[13];
    motion_ctrl rleg_m;
    motion_joint rleg_a[14];
    motion_joint rleg_b[14];
    control rleg_ctrl;
    SVECTOR rleg_rots[13];
    SVECTOR rleg_adjust[13];
    int proc_radome;                    // run when the radome's end is over ('z', second value)
    int proc_pit;                       // run when the pit's end is over ('z', first value)
    int yaw;                            // body_rots[0].vy, put in the body's matrix each frame
    gm_object pit_t;                    // on the body's part 2
    gm_object_full pit_liq;             // on the body's part 3, with light2
    gm_object pit_u;                    // on the body's part 3
    gm_object radome_obj;               // "radar_f1"; "radar_f3" in modes 3 and 5; "radar_f2" once its life is gone
    gm_object l_hatch;                  // "l_hatch1" plus hatches[0], on the left leg's part 1
    gm_object r_hatch;                  // "r_hatch1" plus hatches[1], on the right leg's part 1
    MATRIX light2[2];
    target *feet_push[2];               // class 9, at each leg's part 8
    int move;                           // the move played (rexthnk_move); 7 or 9 the left foot's sound 192 (else
                                        // 184), 8 or 9 the right's
    int next_move;                      // the move asked for (rexthnk_ask), and its argument
    int next_arg;
    int move_step;                      // 0 the move's start, 1 its loop
    int move_done;                      // 1 once another move may be asked for
    int frames;
    int hit_wait;                       // after a hit: frames the target is class 1
    int mode;                           // what the act runs (0 to 7)
    int hatches[4];                     // the hatches' models used, left and right (of 3); each side's missile place
    int alert;                          // 0 none, 1 searching, 2 alert (rexsense_alert)
    int alert_time;                     // its frames left (255 at each change)
    int alert_hold;                     // frames the alert is kept at 1 (1 or 90 by GM_GameStatus bits 0 and 1)
    SVECTOR head_turn;                  // the head's, towards the view (rexsense_look)
    SVECTOR aim;                        // aim_turn as followed (rexsense_aim)
    SVECTOR guns_turn;                  // the guns', towards the goal (rexsense_look)
    SVECTOR f19A4;                      // body_rots[8] each frame (rexsense_aim)
    control ctrl2;                      // the radar cone (rexsense_search); attribute 1 once a target is lost
    MATRIX *f1A28;                      // the radome's part, or pit_liq's part 1: the radar's eye
    SVECTOR goal;
    int goal_dist;                      // from the body's part 4 (rexsense_search)
    int goal_dir;                       // its direction less the heading (-2048 to 2047)
    int heading;                        // the body's part 4 turn in y
    char unknown_1A40[0x1A44 - 0x1A40];
    SVECTOR look;                       // the view's turn (rexsense_search)
    int search_time;                    // to the search route's next place (256 frames)
    int search_place;                   // the route's place, -1 none
    int search_step;                    // 1 or -1 along it
    int turning;                        // 1 while turning for want of room (rexthnk_approach)
    int seen;                           // 1 when the sight's line ends near the player (rexsense_search)
    int attack_step;                    // the attack's step, side or shot count
    int attack_time;                    // its frames left; 25 sparks from both of a leg's parts 10 and 12
    SVECTOR aim_point;                  // the laser's and guns' point; the missiles' goal at their start
    int aim_speed;
    int aim_dir;
    void *laser;                        // the laser made (mg_laser_new)
    char unknown_1A7C[0x1A9C - 0x1A7C];
    int f1A9C;                          // the body's part 3 model's pos[1] as loaded, put back by die
    hzd_rec *walls;                     // 45: 37 (flags 127), then walls2's 8 (flags 81)
    hzd_rec *walls2;
    int f1AA8;                          // frames into an end
    char unknown_1AAC[0x1AB0 - 0x1AAC];
    menu_bar bar;
    int bar_max;
    int bar_shown;
    int bar_life;
    int bar_wait;
    int feet_down;                      // bits 0 and 1 the left and right foot; bit 2 asks for sound 199
    int near_sent;                      // 1 after the 3538 message, 0 after the 0xD5CC one
    char unknown_1AD4[0x1AF8 - 0x1AD4];
} mgrex_work;

extern mgrex_work mgrex_saved;

void rexthnk_approach(mgrex_work *work);
void rexthnk_walk_place(mgrex_work *work);
void rexthnk_walk_place_2(mgrex_work *work);
int rexthnk_fits(SVECTOR *pos, int yaw, SVECTOR *step, int turn);
int rexthnk_can_move(mgrex_work *work, SVECTOR *step, int turn);
int rexthnk_clip(SVECTOR *a, VECTOR *b, SVECTOR *out, int len);
int rexthnk_ask(mgrex_work *work, int n, int arg);
void rexthnk_action(mgrex_work *work, int action, int blend);
void rexthnk_repeat_off(mgrex_work *work);
void rexthnk_repeat_on(mgrex_work *work);
int rexthnk_move(mgrex_work *work);
int rexthnk_choose(mgrex_work *work);
int rexthnk_stomp(mgrex_work *work);
int rexthnk_laser(mgrex_work *work);
int rexthnk_guns(mgrex_work *work);
int rexthnk_missiles(mgrex_work *work);
int rexthnk_stomp_both(mgrex_work *work);
void rexthnk_look_at(SVECTOR *from, SVECTOR *to, MATRIX *m);

int rexsense_line_test(hzd_handler *hzd, SVECTOR *a, SVECTOR *b, int flags, int mask);
int rexsense_line_test_out(hzd_handler *hzd, SVECTOR *a, SVECTOR *b, int flags, int mask);
void rexsense_stinger_hits(mgrex_work *work);
void rexsense_walls_up(hzd_rec *out, SVECTOR *pts, SVECTOR *src, int n);
void rexsense_walls_order(hzd_rec *in, hzd_rec *out, int n);
void rexsense_walls(mgrex_work *work, hzd_rec *walls);
void rexsense_walls_low(hzd_rec *out, SVECTOR *pts, SVECTOR *src, int n);
void rexsense_feet_walls(mgrex_work *work, hzd_rec *walls);
void rexsense_alert(mgrex_work *work, int alert);
void rexsense_search(mgrex_work *work);
void rexsense_aim(mgrex_work *work);
void rexsense_look(mgrex_work *work);
void rexsense_nearest(mgrex_work *work, SVECTOR *pos);
int rexsense_turn_to(int cur, int goal, int step);

#endif

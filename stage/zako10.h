// zako10.c: a soldier's work in s10a and s10ar, shared with zk10com.c and their other code: watcher.h's guard with
// its scale and shown as ints, no mosaic, and a tail of its own. Fields go by offset until their use is known.
#ifndef ZAKO10_H
#define ZAKO10_H

#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "control.h"
#include "object.h"
#include "motion.h"
#include "target.h"
#include "homing.h"
#include "watcher.h"

struct zako10_work;
typedef void (*zako10_state)(struct zako10_work *work, int time);
typedef void (*zako10_task)(struct zako10_work *work);

// 3132 bytes.
typedef struct zako10_work {
    actor head;
    control ctrl;
    gm_object_full body;                // "ippanhei", with the "enemy" motions
    int model_own_on;                   // 1 while the body has its own model, 0 the 'y' one
    dg_kmd *model_y;                    // with 'y' 1: model 0xD7E3
    dg_kmd *model_own;
    motion_ctrl m;
    motion_joint a_joints[17];
    motion_joint b_joints[17];
    SVECTOR rots[16];
    SVECTOR adjust[16];
    gm_object_full weapon;              // "famas", on the body's part 4
    MATRIX light[2];
    watcher_act_info act;
    zako10_state state;
    zako10_state sub;
    int time;
    int sub_time;
    int state_done;
    target *body_target;
    target f904;                        // class 4
    target f94C;                        // class 0x80
    target f994;
    homing_target *homing;
    int scale;                          // 4096 + 's', on all three axes
    int shown;                          // 0 hides the body, the weapon, the shadow and the glow
    int n_points;
    SVECTOR points[32];                 // the 'r' route's, pad its n
    int none_near;
    actor *shadow;
    int *shadow_visible;
    actor *glight;
    int *glight_on;
    zako10_task tasks[8];
    short mode;
    short plan;
    short plan_step;
    short search_step;
    unsigned int step_time;
    int prints_followed;
    int look_time;
    int point_at;
    int orders;
    int run;
    int point_orders;
    int point_time;
    short goal_dir;
    short voice;
    short point_skip;
    short unknown_B4E;
    int grenade_bits;
    actor *grenade;
    short unknown_B58;
    short fB5A;
    short held_time;
    short unknown_B5E;
    actor *mark;
    int fB64;
    int mark_time;
    int doing;                          // 0x10000000 while out of play
    int unknown_B70;
    signed char slot;                   // zk10com.c's, -1 if none was free
    signed char fB75;                   // the 'b' option (65); 90 clears resets_left
    signed char fB76;                   // the 'a' option (65)
    signed char y;                      // the 'y' option (0)
    unsigned char zone;                 // the 'n' option (255)
    signed char route;                  // the 'r' option (0)
    unsigned char next_route;
    unsigned char fB7B;
    signed char drops_on;
    unsigned char resets_left;          // the 'g' option (255)
    short life;                         // the 'l' option (192)
    short fB80;                         // the 'f' option (7)
    char unknown_B82[0xB88 - 0xB82];
    short view_dir;
    short view_width;
    short view_range;
    short sight;                        // the player: 0 not seen, 1 beyond view_range, 2 within
    short last_sight;
    short unknown_B92;
    int alert;
    signed char fB98[6];
    unsigned char senses;               // each frame's: 1 noise, 2 player, 4 hit, 8 reached, 0x10 prints, 0x40, 0x80
    unsigned char senses_on;            // the senses that work: 0, as nothing in these stages sets it
    SVECTOR seen_at;
    int seen_dir;
    int times[8];                       // [1..4] the 't' option
    short dirs[4];                      // the 'i' option (0, 1024, 2048, 3072)
    SVECTOR home_pos;
    SVECTOR goal_pos;
    int home_zone;
    int home_map;
    int way_goal;
    int goal_zone;
    int goal_map;
    int rank_range;
    int rank;
    char unknown_C00[0xC08 - 0xC00];
    int zone_now;                       // the zone it was last found in
    int way_zone;
    char unknown_C10[0xC18 - 0xC10];
    SVECTOR way_pos;
    char unknown_C20[0xC28 - 0xC20];
    int player_dist;                    // zk10com.c sorts the soldiers by it
    int player_dir;
    int out;                            // 1 out of play (so made), until zk10com.c lets the soldiers back
    int fC34;
    char unknown_C38[0xC3C - 0xC38];
} zako10_work;

void *zako10_new(int name, int map);

#endif

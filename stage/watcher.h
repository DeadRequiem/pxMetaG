// watcher.c: a guard's work, shared with the guards' other files. Fields go by offset until their use is known.
#ifndef WATCHER_H
#define WATCHER_H

#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "control.h"
#include "object.h"
#include "motion.h"
#include "target.h"
#include "homing.h"
#include "command.h"

// A route's point in the map's file.
typedef struct {
    short x, z, y, n;
} watcher_route_point;

// A route in the map's file (hzd_header.entries).
typedef struct {
    short n;
    short pad;
    watcher_route_point *points;
} watcher_route;

// Cleared together when the guard is made (36 bytes).
typedef struct {
    int f00;
    short fall;                         // the step's y, 16 less each frame (kept from going below 0 on the floor)
    short f06;
    int f08;
    SVECTOR drop_at;                    // where an item it drops lands, before the random spread
    int damage;                         // the damage reaction's kind (1 to 6)
    short action;                       // the body's action, an index into wtact.c's table
    short override;                     // the overriding action, likewise
    short radius;                       // the control's radius moves towards it each frame (450)
    short no_walls;                     // set: the control's radius is -1
    int f20;
} watcher_act_info;

struct watcher_work;
typedef void (*watcher_state)(struct watcher_work *work, int time);
typedef void (*watcher_task)(struct watcher_work *work);

typedef struct watcher_work {
    actor head;
    control ctrl;
    gm_object_full body;                // "ippanhei", with the "enemy" motions
    int model_own_on;                   // 1 while the body has its own model, 0 the 'y' one
    dg_kmd *model_y;                    // with 'y' 1: model 0xD7E3, shown unless GM_GameStatus has 0x50 or
                                        // D_800B9F7A is set
    dg_kmd *model_own;
    motion_ctrl m;
    motion_joint a_joints[17];
    motion_joint b_joints[17];
    SVECTOR rots[16];
    SVECTOR adjust[16];
    gm_object_full weapon;              // "famas", on the body's part 4
    MATRIX light[2];
    watcher_act_info act;
    watcher_state state;                // run each frame with its frame count
    watcher_state sub;                  // the same for a state run beside it, or 0
    int time;
    int sub_time;
    int state_done;                     // 1 the frame a state goes back to idle of itself
    target *body_target;
    target f904;                        // class 4
    target f94C;                        // class 0x80
    target f994;                        // class 4, the guard's blows
    homing_target *homing;
    short scale;                        // 4096 + 's', in x and z
    short scale_y;
    short shown;                        // 0 hides the body, the weapon, the shadow and the glow
    short f9E6;
    int n_points;
    SVECTOR points[32];                 // the 'r' route's, pad its n
    int none_near;                      // 1: wtthink_goal_near found no free zone near
    actor *shadow;
    int *shadow_visible;
    actor *glight;
    int *glight_on;
    watcher_task tasks[8];              // each run every frame
    short mode;                         // wtthink.c's: 0 on its route, 1 alerted, 2 searching
    short plan;                         // the plan in the mode, and the plan's step
    short plan_step;
    short search_step;                  // plan 13's
    unsigned int step_time;             // frames in the step
    int prints_followed;                // footprints followed, 12 at most
    int look_time;                      // frames looking about
    int point_at;                       // the route point it goes to
    int orders;                         // the states each bit starts
    int run;                            // bit 0: run, not walk
    int point_orders;                   // the route point's orders, for point_time frames (32001: until a message)
    int point_time;
    short goal_dir;                     // the direction it walks to, or below 0 none
    short voice;                        // what it says this frame; command.c plays the nearest guard's
    short point_skip;                   // 1: the next route point's order is passed
    short unknown_B4E;
    int grenade_bits;                   // for grnad_e.c: 1 held, 2 or 4 let go
    actor *grenade;
    short unknown_B58;
    short fB5A;
    short held_time;
    short unknown_B5E;
    actor *mark;
    int fB64;
    actor *mosaic;                      // over its hips while it pees (mosaic.c)
    int mark_time;                      // frames the mark above its head has left
    int doing;                          // bits the states set each frame; 0x10000000 once out
    int unknown_B74;
    signed char slot;                   // command.c's, -1 if none was free
    signed char fB79;                   // the 'b' option (65); 90 clears resets_left
    signed char fB7A;                   // the 'a' option (65)
    signed char y;                      // the 'y' option (0)
    unsigned char zone;                 // the 'n' option's zone, or 255
    signed char route;                  // the 'r' option (0)
    unsigned char next_route;           // the route asked for (message 0x430F, or a point's order 31)
    unsigned char fB7F;
    signed char drops_on;               // 1: it drops an item (messages 0xEF15 and 0x566D)
    unsigned char resets_left;          // the 'g' option (255, no end)
    short life;                         // the 'l' option (192)
    short fB84;                         // the 'f' option (10)
    unsigned char drop_kind;            // the 'h' option (0 at random), with 3 a count
    unsigned char drop_count;           // SOCOM bullets for 'h' 3
    char unknown_B88[0xB8C - 0xB88];
    short view_dir;                     // the cone's direction
    short view_width;                   // half the cone's angle (512)
    short view_range;                   // the cone's length: command_range, 3000, or 0 for none
    short sight;                        // the player: 0 not seen, 1 beyond view_range, 2 within
    short last_sight;
    short unknown_B96;
    int alert;                          // 0 to 255
    signed char fB9C[5];
    unsigned char senses;               // this frame's: 1 a noise, 2 the player, 4 a hit, 8 reached, 0x10 prints
    unsigned char senses_kept;
    unsigned char senses_on;            // the senses that work: 7, with 0x10 for the 'c' option
    SVECTOR seen_at;                    // where the player stood when last seen near
    int seen_dir;                       // and its turn
    int times[8];                       // [1..4] the 't' option
    short dirs[4];                      // the 'i' option (0, 1024, 2048, 3072)
    SVECTOR home_pos;                   // its route's first point; home_zone its zone address, home_map its map bits
    SVECTOR goal_pos;                   // the goal; goal_zone its zone address, goal_map its map bits
    int home_zone;
    int home_map;
    int way_goal;                       // the goal_zone the way was found for
    int goal_zone;
    int goal_map;
    int rank_range;                     // by rank (by slot until sorted): 2500 to 30000 (command_rank_ranges)
    int rank;                           // 0 nearest the player: bit 0 picks the way's kind; 0 throws grenades
    int zone_now;                       // the zone it was last found in
    int way_zone;                       // the next zone on the way (an address); way_pos the place it walks to
    char unknown_C0C[0xC14 - 0xC0C];
    SVECTOR way_pos;
    char unknown_C1C[0xC24 - 0xC1C];
    int player_dist;
    int player_dir;
    short out;                          // 1 once taken out of play
    short fC2E;
    int fC30;
    unsigned char n_j;
    unsigned char j[7];                 // the 'j' option
    int proc;                           // the 'e' option, or -1
    char unknown_C40[0xC48 - 0xC40];
    short not_counted;                  // 1: its death is not counted (var_link[79])
    short unknown_C4A;
} watcher_work;

void *watcher_new(int name, int map);

#endif

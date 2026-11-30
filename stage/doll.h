// doll.c: a scripted figure; its work, which its think code's files share.
#ifndef DOLL_H
#define DOLL_H

#include "sdk.h"
#include "actor.h"
#include "control.h"
#include "object.h"
#include "motion.h"

// A route's point in the map's file.
typedef struct {
    short x, z, y, n;                   // n: the action (bits 0-4) and the direction (bits 8-9)
} doll_route_point;

// A route in the map's file (hzd_header.entries).
typedef struct {
    short n;
    short pad;
    doll_route_point *points;
} doll_route;

// The 'x' option: sounds at frames of a motion.
typedef struct {
    int n;
    struct {
        short frame;
        short se;
        short mode;
        short foot;
    } items[4];
} doll_se;

struct doll_work;
typedef void (*doll_state)(struct doll_work *work, int time); // run each frame with its frame count

typedef struct doll_work {
    actor head;
    control ctrl;
    gm_object_full body;
    motion_ctrl m;
    motion_joint a_joints[21];
    motion_joint b_joints[21];
    SVECTOR rots[20];
    SVECTOR adjust[16];
    char unknown_8D8[0x8F8 - 0x8D8];
    MATRIX light[2];
    int unknown_938;
    gm_object weapon;                   // the 'w' model, on the body's part 4
    char unknown_960[0xA20 - 0x960];
    actor *glight;
    char unknown_A24[0xA78 - 0xA24];
    int fall;                           // the speed down: 16 more each frame, 0 again on the floor
    char unknown_A7C[0xA86 - 0xA7C];
    short route_at;
    char unknown_A88[0xA8C - 0xA88];
    unsigned char routes[4];            // the 'r' option
    int n_points;
    SVECTOR points[32];                 // the route's, pad its n
    int point;                          // the index of goal_pos in points
    SVECTOR home_pos;                   // its route's first point; home_zone its zone address, home_map its map bits
    SVECTOR goal_pos;                   // the point it walks to; goal_zone its zone address, goal_map its map bits
    int home_zone;
    int home_map;
    int way_goal;                       // set at the start as the guards' (watcher.h), as are way_zone and way_pos;
                                        // no reader of the three found in the doll's files
    int goal_zone;
    int goal_map;
    char unknown_BBC[0xBC4 - 0xBBC];
    int way_zone;
    SVECTOR way_pos;
    doll_state state;                   // dollthnk.c's
    int unknown_BD4;
    int state_time;
    int unknown_BDC;
    int action;                         // its action, an index into dollthnk_actions
    int action_done;                    // 1 while the body's action is at its end
    int sounds[5];                      // the 's' option, read as five
    int orders;                         // bits 0 to 12: actions 2 to 14, the lowest set first; bits 0 and 1 also
                                        // face and turn to the player
    int unknown_C00;
    int point_orders;                   // its point's orders (dollroute_orders), added each frame it waits
    short wait;                         // its point's wait: frames, or 31000, 32000, 32001 (dollroute_wait)
    short dir;                          // the way to walk, below 0 none
    short unknown_C0C;
    short wait_code;                    // the code a wait for a message or a voice is for
    int route_off;                      // not 0: the route code does not run (only cleared in the doll's files)
    int mode;                           // 0 its route, 1 looking about (no setter of 1 found in the doll's files)
    int phase;                          // mode 0: 0 walking to the goal, 1 onto it exactly, 2 waiting at it;
                                        // mode 1: 3 still, 4 facing the player
    int count;                          // frames in the phase (two a frame in phase 1); only dollroute_look reads it
    int frames;                         // counted each frame; no reader found in the doll's files
    char unknown_C24[0xC30 - 0xC24];
    short times[8];                     // [1..4] the 'f' option
    short dirs[4];                      // the 'v' option
    doll_se se[12];                     // by motion
    int voice_chain;                    // the 'b' option (1): the next voice streamed once one ends
    short alt_walk_on;                  // 1 while the 'i' option's walk is used; point action 29 switches it
    short alt_walk;                     // the 'i' option (-1): that walk's action less 1
    short foot;                         // set by a motion frame's sound; asiato2.c reads it with sounds_on as one
                                        // word, bits 0-1 a foot
    short sounds_on;                    // 1 at first; message 0x2761 sets 1, 0xED7F 0
    actor *footprints;                  // the 'j' option's (asiato2_new)
    int player_dir;
    int player_dist;
    int unknown_E10;
    actor *shadow;
    int voices[8];                      // the 's' option, read as eight
    int voice;                          // the last voice streamed, an index into voices; -1 at first
    short head_part;                    // the 'k' option (6): the part the mouth and the smoke are at
    short smoke;                        // the 'h' option (0): smoke at frame smoke * 16 of each 64, 0 none
    int fE40;                           // fE40 and fE44: cleared at the start and when a voice wait begins;
    int fE44;                           // no reader found in the doll's files
    unsigned char text_counts[16];      // the 'n' option: a voice wait with code c also ends at text count [c - 1]
    int flags;                          // made: 1 control, 2 body, 4 shadow, 8 weapon, 0x10 glow, 0x20 'j'
    int proc;                           // the 'e' option: run when it ends, or -1
    int procs[8];                       // the 'a' option (-1)
    short exec_proc;                    // the 'z' option: the proc runs by GCL_ExecProc, else GCL_ForceExecProc
    short pad;
} doll_work;

// dollthnk.c: its think code.
void dollthnk_think(doll_work *work);
void dollthnk_order(doll_work *work);  // to doing its orders

// dollroute.c: its route.
void dollroute_think(doll_work *work);

#endif

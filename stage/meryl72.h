// meryl72.c: Meryl's work, shared with her other files. Fields go by offset until their use is known.
#ifndef MERYL72_H
#define MERYL72_H

#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "control.h"
#include "object.h"
#include "motion.h"
#include "target.h"
#include "homing.h"

// Cleared together when she is made (32 bytes).
typedef struct {
    int f00;
    short fall;                         // the step's y, 16 less each frame (kept from going below 0 on the floor)
    char unknown_06[0x14 - 6];
    int damage;                         // the damage reaction's kind (0 to 7)
    short action;                       // the body's action, an index into mel72act.c's table
    short radius;                       // the control's radius moves towards it each frame (450)
    short no_walls;                     // set: the control's radius is -1
    short unknown_1E;
} meryl72_act_info;

struct meryl72_work;
typedef void (*meryl72_state)(struct meryl72_work *work, int time);
typedef void (*meryl72_task)(struct meryl72_work *work);

typedef struct meryl72_work {
    actor head;
    control ctrl;
    gm_object_full body;                // "meryl", with the motions "mel_07a" ("mel_09a" with 's')
    motion_ctrl m;
    motion_joint a_joints[17];
    motion_joint b_joints[17];
    SVECTOR rots[16];
    SVECTOR adjust[16];
    gm_object_full weapon;              // "desert", on the body's part 4
    MATRIX light[2];
    meryl72_act_info act;
    meryl72_state state;                // run each frame with its frame count
    meryl72_state sub;                  // the same for a state run beside it, or 0
    int time;
    int sub_time;
    int f8EC;
    target *body_target;
    target f8F4;                        // class 0x84
    target f93C;                        // class 4, her blows
    homing_target *homing;
    int n_points;
    SVECTOR points[32];                 // the route's, pad its n
    actor *shadow;
    int *shadow_visible;
    char unknown_A94[0xA9C - 0xA94];
    meryl72_task tasks[8];              // each run every frame
    short mode;                         // her thinking's (mel72th7.c, mel72th9.c): 0 to 3
    short plan;                         // the plan in the mode (3 after a hit), and the plan's step
    short step;
    short unknown_AC2;
    int step_time;                      // frames in the step
    int point_at;                       // the route point she goes to
    int orders;                         // the states each bit starts
    int run;                            // bit 0: run, not walk
    int fAD4;
    short fAD8;
    short goal_dir;                     // the direction she walks to, or below 0 none
    short fADC;
    short unknown_ADE;
    int grenade_bits;                   // for grnad_e.c: 1 held, 4 let go
    actor *grenade;
    short unknown_AE8;
    short fAEA;
    short held_time;
    char unknown_AEE[0xAF4 - 0xAEE];
    int scene;                          // mel72th7.c's scene: 0, 100, 1 to 3, 255 over
    signed char slot;                   // her look frame, by gv_frame_count % 3 (0)
    signed char fAF9;                   // the 'b' option (65)
    signed char fAFA;                   // the 'a' option (65)
    signed char route_at;
    unsigned char zones[4];             // the 'n' option's zones, or 255
    signed char routes[4];              // the 'r' option's routes
    short life;                         // the 'l' option (the player's most life; 512 below 32)
    short life_shown;
    short fB08;                         // the 'f' option (20)
    unsigned char fB0A;
    unsigned char route;                // the route asked for (message "ruto henkou")
    char unknown_B0C[4];
    short view_dir;                     // the cone's direction
    short view_width;                   // half the cone's angle (2048)
    short view_range;                   // the cone's length: 4000, 2000, or 0 for none
    short sight;                        // the player: 0 not seen, 1 beyond view_range, 2 within
    int alert;                          // 0 to 255
    signed char fB1C[6];
    unsigned char senses;               // this frame's: 1 a noise, 4 a hit
    unsigned char senses_on;            // the senses that work (23)
    int doing;                          // bits the states set each frame
    SVECTOR fB28;
    char unknown_B30[4];
    SVECTOR home_pos;
    SVECTOR goal_pos;
    int home_zone;
    int home_map;
    int way_goal;
    int goal_zone;
    int goal_map;
    int fB58;
    int zone_now;                       // the zone she was last found in
    int way_zone;
    char unknown_B64[0xB6C - 0xB64];
    SVECTOR way_pos;
    char unknown_B74[0xB7C - 0xB74];
    int player_dist;
    int player_dir;
    int player_zone;                    // the player's zone, place and maps while in one zone
    SVECTOR player_pos;
    int player_map;
    short s;                            // the 's' option
    short c;                            // the 'c' option
    int fB98;
    int fB9C;
    int sounds[25];                     // the 'v' option
    int frames;
    short report;                       // what her state did this frame: 1 hit or held, 2 up again, 3 a punch over
    short stare;                        // 0 to 1000: how long the player has looked at her in the first-person view
    short stare_voice;                  // her next line when stared at (0 to 4: sounds 7 to 11)
    short blush;                        // 0 to 14: her light's red raised by it times 5
    int area_wait[3];                   // frames before her line in each of three places again
    int procs[6];                       // the 'a' option's list of procedures (-1 if none)
    short safe_time;                    // while above 0 her body target cannot be reached
    short hit_time;                     // 150 at a hit; while above 0, GM_GameStatus 0x8000 is not cleared
    int hall_time;                      // mel72th9.c's frames in the hall (mode 1)
    int end_proc;                       // the 'e' option: run with her life when she ends, or -1
    int z_proc;                         // the 'z' option, or -1
} meryl72_work;

#endif

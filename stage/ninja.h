// The ninja (s08b, s08br): its work, shared by ninja.c and the code after it that has no file name.
#ifndef NINJA_H
#define NINJA_H

#include "sdk.h"
#include "actor.h"
#include "control.h"
#include "object.h"
#include "motion.h"
#include "target.h"
#include "homing.h"
#include "dg.h"

// A route from the map's file, its points as positions (pad each point's own value).
typedef struct {
    int n;
    SVECTOR points[32];
} ninja_route;

typedef struct ninja_work ninja_work;

// A state's routine (ninjact.c), given the frames since it began.
typedef void (*ninja_state)(ninja_work *work, int time);

// A routine run each frame while in the events (ninjthnk.c).
typedef void (*ninja_event)(ninja_work *work);

// 6,964 bytes.
struct ninja_work {
    actor head;
    control ctrl;
    gm_object_full body;                // "nja_fist", with the motions "nja_08b"
    motion_ctrl m;
    motion_joint a_joints[17];
    motion_joint b_joints[17];
    SVECTOR rots[16];
    SVECTOR adjust[16];
    MATRIX light[2];
    int f7D8;                           // 0 when made; else no target, shadow or camera
    gm_object_full katana;              // "katana", on the body's part 4
    int f8C0;                           // 1 once the katana is drawn
    target *target;                     // class 31, side 2
    target attack;                      // the attacks' (ninjact_attack)
    homing_target *homing;              // the body's part 6
    int fall;                           // the fall's speed, 16 more each frame
    SVECTOR jump_from;                  // where a jump began
    ninja_route routes[16];             // all of the map's routes
    short n_routes;
    char unknown_1962[0x1964 - 0x1962];
    short route;                        // the route the goal is on
    short point;                        // and its point
    SVECTOR goal;                       // where the ninja goes (jumps and leaps too; the camera's scenes 5 to 8); pad:
                                        // the point's kind
    int goal_zone;                      // its zone address
    int route_goal;                     // the goal's zone the next zone was found for (ninjthnk_route_step)
    int here_zone;
    int next_zone;
    SVECTOR next;                       // the next zone's middle on the way to the goal (or the goal next door)
    int kept_zone;
    SVECTOR kept;                       // the goal kept over a jump to the next zone
    ninja_state state;                  // ninjact_idle if none
    ninja_state override;               // run after it each frame, or 0
    int state_time;                     // frames since the state began
    int override_time;
    int pose;                           // the state's own number for its action
    int f19A8;                          // 1 the frame a move ends
    int seen;                           // 1 on a look's frame (each 4 frames) with the player in sight
    int action;                         // the action asked for (1 to 30)
    int f19B4;                          // a heading to face, or -1
    int f19B8;                          // the stance (0 to 3)
    actor *kogaku;                      // the stealth camouflage (NewKogaku2); destroyed with the ninja
    int f19C0;                          // set by the thinking each frame: 2 the camouflage, 4 shown one frame in three
    int phase;                          // the fight's phase (ninjthnk_think): 0; 5 for a copy
    int mode;
    int step;
    int step_time;                      // frames in the step
    int mode_time;                      // frames in the mode
    int frames;
    int f19DC;
    int f19E0;
    int life;                           // 255 at first; on the bar times 4
    char unknown_19E8[0x19EC - 0x19E8];
    int scene;                          // the camera's scene (ninja_camera)
    int f19F0;
    int lamp_signal;                    // tenmetu.c's lamp on the body's part 6: the voice's state, -1 off
    int katana_on;                      // katana.c's flag, 1 at first; 0 hides the katana
    int bunsin_state;                   // bunsin2.c's: 1 shows the after-images
    int f1A00;                          // 1 sparks over the body, 2 none
    int sphere_state;                   // p_sphere.c's
    int f1A08;
    int f1A0C;
    int f1A10;                          // 1 or 2: the radius -1 or -2 (else towards 450)
    int f1A14;
    actor *copies[2];                   // the copies (ninjact_copy_new makes none)
    actor *bunsin[2];                   // after-images of the body, 4 and 8 frames behind
    int player_dir;                     // the direction to the player, which the attacks face
    int player_dist;
    char unknown_1A30[0x1A34 - 0x1A30];
    int hit_now;                        // what hit this frame (ninjthnk_hit_kind)
    int hit_last;
    int combo;                          // hits taken in a row
    ninja_event events[8];              // run each frame (ninjthnk_events_run)
    SVECTOR shadow_verts[4];
    dg_prim *shadow;                    // a square of 1000, texture "shadow", grey 52
    SVECTOR f1A84;
    int opt_e;                          // the options 'e', 'w' and 'b', -1 without
    int opt_w;
    int opt_b;
    int sounds[34];                     // the 'v' option's
    int f1B20;                          // -1 each frame of the thinking
    short sound_time;                   // 90 when started; sound 143 at 75
    short hit_sound;                    // 1 until a move's first hit (its sound)
    short f1B28;                        // a jump's heading
    char unknown_1B2A[0x1B2C - 0x1B2A];
    unsigned char damage[6];            // punch, kick ('y'); slash, another, jump, ele ('z'); else by difficulty
    char unknown_1B32[0x1B34 - 0x1B32];
};

void *ninjact_copy_new(int name, int map, SVECTOR *pos, int n);
void ninjact_frame(ninja_work *work);
void ninjthnk_spark(ninja_work *work, int part);
int ninjthnk_event_add(ninja_work *work, int n);
void ninjthnk_act(ninja_work *work);

#endif

// hind.c: the Hind D's work in s11b, s11g and s11h, shared with hindgun.c, its gun.
#ifndef HIND_H
#define HIND_H

#include "sdk.h"
#include "actor.h"
#include "control.h"
#include "object.h"
#include "target.h"
#include "menuman.h"
#include "demoplay.h"

// What act shows: play, or a fixed shot of the first or second missile in flight. Nothing found sets NONE.
typedef enum { HIND_VIEW_NONE = -1, HIND_VIEW_PLAY = 0, HIND_VIEW_MISSILE_1 = 11, HIND_VIEW_MISSILE_2 = 12 } hind_view;

typedef struct {
    actor head;
    control ctrl;
    gm_object_full body;
    gm_object_full pods[2];             // on the body's parts 7 and 8
    MATRIX body_light[2];               // light[0].t: 'a' (16, 16, 16)
    MATRIX pod_light[2][2];             // the body's, copied each frame
    target *targets[3];
    int f414;
    char unknown_418[4];
    int r[2];                           // 'r' (233, 205)
    int e[3];                           // 'e': speed (km/h), per 30 frames, turn (degrees)
    int d[6];                           // 'd': hits (d[1] those left), frames after a hit, then 3 more
    int g[9];                           // 'g'
    int m[9];                           // 'm'
    SVECTOR *m_target;                  // 'm' ninth: 1 the player
    int p_far[3];                       // 'p' after the turn and speed
    int p_wait;
    SVECTOR p_rot;
    int b;                              // 'b': 2 and 3 run other code
    int w;                              // 'w' (metres)
    int r_turn[2];
    VECTOR pos;                         // 'p' (metres)
    char unknown_4CC[16];
    VECTOR speed;
    char unknown_4EC[20];
    int f500;
    int g_half;
    int m_half;
    int hit_time;
    char unknown_510[4];
    int box;                            // half the box's width
    demo_plane planes[4];               // its sides at -x, +x, -z, +z
    VECTOR min;                         // the map's box
    VECTOR max;
    int proc;                           // 'z' (-1): run as it ends
    target target;
    int mode;                           // the fight's or the flight's mode (hindfly.c, hindfight.c)
    int step;                           // its step
    int kept_mode;                      // the mode and step a hit's dodge goes back to (hindfight_dodge)
    int kept_step;
    int firing;                         // 1 while the gun fires (hindgun.c)
    int f5D8;
    int clipped;                        // 1 when the box moved it this frame
    int sway_time;                      // frames, for the sway
    int step_time;                      // frames left in the step
    int count;                          // moves left
    int wait;
    int f5F0;
    int angle;                          // round the room (hindfight.c)
    int way;                            // 1 the angle grows, 0 it falls
    VECTOR pos2;
    VECTOR pos3;
    VECTOR home;                        // where the moves are picked about (hindfly_mode_2)
    VECTOR aim;                         // where the gun aims (hindgun.c)
    SVECTOR shown;                      // where it is drawn
    SVECTOR f644;
    int hit;                            // 1 hit this frame; 2 when also within 10000 of the eye
    int damage;                         // 1024 / 'd' first + 1
    int life;
    int phase;                          // 0 the fight, 1 and 2 the missiles, 3 the end (hindfight_act)
    SVECTOR aim_drift;                  // the aim's drift each frame left (hindfight_circle)
    SVECTOR aim_offset;
    int scale;
    int missile_scale;
    int pods_shown;                     // 0 to 4
    hind_view view;                     // also 999, which act leaves alone
    gm_object_full missile;
    VECTOR missile_pos;
    SVECTOR missile_last;               // where the missile was drawn the frame before
    SVECTOR f778;
    SVECTOR burn;                       // the missile's fire where it struck
    SVECTOR missile_rot;
    SVECTOR missile_goal;
    MATRIX missile_light[2];
    SVECTOR missile_shown;
    SVECTOR trail;                      // the trail's head (blastoff_new)
    menu_bar bar;
    int bar_shown;
    int bar_state;
    int voices[48];                     // 'v'
    int stream;                         // strctrl_status() each frame (hindfly_act)
    int f8C0;
    int f8C4;
    int sound_dist;                     // the sounds' distance
    int f8CC[3];
    int f8D8;
    int f8DC;
    void *cinema;                       // cinema_new's
    actor *blur;                        // blurpure_new's
    actor *fade;                        // fadeio_new's
    int f8EC;                           // 'c' (-1)
    int exec;                           // 's' (-1): run with 1 and 0
    int held_item;                      // the player's item and weapon at a cut-in, given back after
    int held_weapon;
    int missile_time;                   // frames to the first missile (5,400)
    int f900;
    char unknown_904[4];
    SVECTOR look_at;                    // the last cut-in's view
    SVECTOR look_goal;
    SVECTOR look_from;
    SVECTOR f920;
    char unknown_928[8];
    int guns_off;
    int name;
    int destroyed;
    int f93C;
    int f940;
    int f944;
    int motor;                          // the pad's motor level
    int over;
    int frames;
    int f954;
    int f958;
    int sound_wait;                     // frames to sound_se (hindfight_sound_later)
    int sound_se;
    SVECTOR sound_at;                   // where the sounds are placed
    char unknown_96C[4];
    SVECTOR f970[32];
    SVECTOR *fA70;
    int fA74;
    SVECTOR eye;
} hind_work;

int hindgun_aim(hind_work *work);
void hindfly_act(hind_work *work);
void hindfight_act(hind_work *work);

#endif

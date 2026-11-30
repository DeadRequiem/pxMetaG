// wolf2.c: Sniper Wolf's work in s10a, s10ar and s12a, shared with wolfthnk.c, her think code. Fields go by their
// address until their use is known.
#ifndef WOLF2_H
#define WOLF2_H

#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "control.h"
#include "object.h"
#include "motion.h"
#include "target.h"
#include "menuman.h"

// Drawn over the screen: two modes and two tiles, one each per buffer.
typedef struct {
    DR_TPAGE mode[2];
    TILE tile[2];
} wolf2_veil;

typedef struct {
    actor head;
    wolf2_veil *veil;
    control ctrl;
    gm_object_full obj;
    gm_object_full rifle;
    motion_ctrl m;
    motion_joint joints[17];
    SVECTOR rots[16];
    SVECTOR adjust[16];                 // the parts' extra turns
    MATRIX light[2];
    target *body;
    target *body2;
    char unknown_664[0x6AC - 0x664];
    SVECTOR body_offset;                // the first target's centre from part fA5C's place
    SVECTOR body2_offset;               // the second's from part fA60's
    int fall;
    int action;                         // the object's action
    char unknown_6C4[0x6CC - 0x6C4];
    int stage;                          // 0 starts her bar, then 1 runs her states
    int f6D0;                           // 0 lets her states run
    int mode;
    int laser_len;
    int shots;                          // shots left before a reload
    int f6E0;                           // shots after a reload
    int f6E4;
    int wait;
    int f6EC;                           // from 30, one less a frame
    int f6F0;                           // one less a frame
    int f6F4;                           // a count her states keep
    int f6F8;                           // one more a frame; some states clear it
    int lives;                          // copied from 'h'; under 1 the laser is not drawn
    int max_lives;                      // 'h' (5)
    int scoped;                         // 1 once seen down the PSG1's scope
    int glint_time;                     // from 150 then; at 1 her mode changes
    char unknown_70C[0x710 - 0x70C];
    int aim_dx;
    int aim_dy;
    int f718;                           // 1 while her shots come at the player (past 'o' on z)
    int f71C;
    int f720;
    int f724;
    int back;                           // 1 while the route is walked backwards
    char unknown_72C[0x748 - 0x72C];
    int f748;                           // 1 after a hit, until her targets' hits are cleared
    dg_prim *laser;
    dg_texture *laser_tex;
    SVECTOR laser_verts[16];            // the laser's eight segments
    int f7D4;
    int laser_step;                     // 1 or 2, chosen every 64 frames
    int laser_phase;
    dg_prim *dot;
    SVECTOR dot_verts[2];
    char unknown_7F4[0x7FC - 0x7F4];
    int n_points;                       // 'u'
    int point_values[32];               // 'm', one for each point
    int point;                          // the route's point now
    int next_point;
    SVECTOR points[34];                 // 'p'; [32] a place she faces, [33] a turn
    char unknown_998[0x99C - 0x998];
    int kind;                           // 'k': 1 her cold model
    char unknown_9A0[0x9A4 - 0x9A0];
    int f9A4;
    int f9A8;
    SVECTOR f9AC;
    char unknown_9B4[0x9BC - 0x9B4];
    int placed;                         // 1 when 'r' gave her place
    int f9C0;                           // 'c'
    int f9C4;
    int f9C8;                           // 'd'
    int f9CC;                           // 1 once her shot through 'd' takes the player's weapon; then the cut-in
    int f9D0;                           // 'o' (17250)
    int near;                           // 'g' (5000)
    int side;
    int side2;                          // -1 or 1: which side of her the player is on
    int f9E0;                           // 'i'
    int f9E4;                           // 'j'
    int f9E8;                           // 'q'
    int f9EC;
    int f9F0;                           // 1 once the cut-in's scope view is made
    int f9F4;
    int laser_on;
    SVECTOR aim;                        // where the laser points
    int fA04;                           // with 'q' 2, 1 while she aims at Meryl
    int fA08;
    int bar_state;                      // 1 starts the bar, 2 shows it
    SVECTOR glint;
    SVECTOR fA18;                       // the cut-in's eye
    int saved_item;                     // the player's, before her shot through 'd' took them
    int saved_weapon;
    int cut;                            // 1 while her cut-in plays
    int fA2C;                           // above 0 keeps her targets' hits
    void *cinema;
    menu_bar bar;
    int life;
    int shown;                          // the bar's length, following life down by 8 a frame
    int hit_damage;                     // 1024 / 'h' + 1
    int fA4C;                           // 'e'
    int full_frames;
    int fA54;                           // with 'k' 0 and the player's weapon 3, frames her targets stay changed
    int stream_stopped;
    int fA5C;
    int fA60;
    int glinted;
    int no_lives;                       // 'h' -1: she stands as given, no bar
    int fA6C;
    int fA70;                           // 1 once she has fired through 'd'
} wolf2_work;

void wolf2_laser(wolf2_work *work);
void wolf2_size_a(wolf2_work *work);
void wolf2_size_b(wolf2_work *work);
void wolf2_size_c(wolf2_work *work);
void wolf2_size_d(wolf2_work *work);
void wolf2_turn_to(int dist, SVECTOR *a, SVECTOR *b, SVECTOR *rot);
void wolf2_set_wait(wolf2_work *work);
void wolf2_set_mode(wolf2_work *work, int mode);
void wolf2_clear(SVECTOR *v, int n);
void wolf2_aim(wolf2_work *work, int a, int b, int c);
void wolfthnk_think(wolf2_work *work);
void wolfthnk_init(wolf2_work *work);

#endif

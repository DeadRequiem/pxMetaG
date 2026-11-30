// valcan.c: Vulcan Raven's work in s15a and s15c, shared with valthnk.c, his think code. Fields go by their address
// until their use is known.
#ifndef VALCAN_H
#define VALCAN_H

#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "control.h"
#include "map.h"
#include "object.h"
#include "motion.h"
#include "target.h"
#include "menuman.h"

typedef struct {
    short x;
    short z;
} valcan_cell;

typedef struct {
    actor head;
    int map;
    control ctrl;
    gm_object_full obj;
    gm_object_full barrel;
    motion_ctrl m;
    motion_joint joints[17];
    SVECTOR aim;                        // what he aims at: a steered Nikita missile, a Stinger missile or the player
    SVECTOR rots[16];
    SVECTOR adjust[16];                 // the parts' extra turns
    MATRIX light[2];
    target *body;
    target *push;
    int fall;
    int action;                         // the object's action
    char unknown_674[0x684 - 0x674];
    int task;                           // 0 walking, 1 looking round, 3 hurt
    int gun_mode;                       // the gun's step (valthnk_mode)
    int aim_dist;
    int f690;                           // the sway's frame
    int f694;                           // a gun mode's wait
    int f698;                           // a task's frames left
    int f69C;
    int route_i;                        // phase 3's place on his route
    int f6A4;                           // one more a frame; shots and voices go by it
    int max_life;                       // 'h', a multiple of 8
    char unknown_6AC[0x6B0 - 0x6AC];
    int f6B0;                           // the gun's state: 0 free, 1 readying a burst (or hurt), 2 firing, 3 ending
    int spin;                           // the barrel's turn a frame
    int f6B8;                           // 1 from a hit until hit_time runs out
    int vbl;                            // the time of the last firing sound
    int f6C0;                           // frames since the last "!" over him
    SVECTOR start_pos;
    SVECTOR start_rot;
    SVECTOR shadow_verts[4];
    dg_prim *shadow;
    valcan_cell cells[4][4];
    short cell_x;                       // 'p'
    short cell_z;
    short q_x;                          // 'q', the cell he walks to
    short q_z;
    int way;                            // his way: 0 -x, 1 +x, 2 -z, 3 +z
    int dirs[4];                        // the heading of each way
    short stop_x;                       // where his line ends
    short stop_z;
    int f758;                           // 0 on his line, -1 at its end, then 1 to turn back, 2 or 3 to a side
    int f75C;                           // the turn's frames left
    char unknown_760[0x764 - 0x760];
    int side;                           // 1 or -1, the side of a turn
    int next_way;
    int f76C;                           // how far short of the cell his line ends
    int phase;                          // 0 to 3, on as his life falls
    int last_phase;
    int f778;                           // his task and gun mode before he looked round
    int f77C;
    int f780;                           // his task and gun mode before he was hurt
    int f784;
    int f788;                           // 1 at a line's end, 2 once he sees his target there
    int f78C;
    int f790;
    int f794;                           // valthnk_sees this frame
    int f798;                           // and the frame before
    int f79C;
    valcan_cell cell_now;               // the cell he is in
    SVECTOR f7A4;                       // the turn to his target when last seen
    SVECTOR seen_pos;                   // his place when he saw his target
    int seen_turn;
    char unknown_7B8[0x7D4 - 0x7B8];
    int kind;                           // 's' (1)
    char unknown_7D8[0x7DC - 0x7D8];
    unsigned char route[21][2];         // phase 3's cells
    char unknown_806[0x81C - 0x806];
    int state;                          // from 1 (valthnk.c's, at his death) his end
    char unknown_820[0x828 - 0x820];
    int f828;                           // 1: no burst at this line's end
    int f82C;                           // 1: shoot down the Nikita's missile
    int f830;
    int f834;                           // frames before it blows up
    int f838;                           // 1: shoot down the Stinger's missile
    int f83C;
    int f840;                           // frames before it blows up
    char unknown_844[0x878 - 0x844];
    SVECTOR player_pos;                 // the player's place when made
    char unknown_880[0x8D0 - 0x880];
    int proc_n;                         // 'n': run when he ends
    int proc_i;                         // 'i': run each frame the player has no life
    int timer;
    int f8DC;
    int f8E0;                           // vertical blanks before his next voice
    int f8E4;
    int f8E8;
    int f8EC;                           // the time of his last voice
    int f8F0;                           // 1 while he looks round
    menu_bar bar;
    int life;
    int shown;                          // the bar's length, following life down by 8 a frame
    char unknown_908[0x90C - 0x908];
    int bar_state;
    SVECTOR sound_pos;                  // where his sounds come from
    int count;
    int spin_state;                     // 1 starts the barrel, 2 speeds it up, 3 fires
    int f920;                           // frames of an action
    int hit_time;                       // 90 after a hit, down to 0; -1 none
    hzd_rec wall;                       // his own, in the map's collision: 1000 wide at z -1000 in his frame
    char unknown_938[0x93C - 0x938];
    int f93C;                           // 1 after a hit, until he sees his target
    int f940;                           // frames with his target over 9000 away
    int radar_range;                    // his radar cone's
    int radar_width;
    int f94C;                           // frames walking, up to 300
    int f950;                           // 3 after he blew up the Nikita's missile, down to -10
} valcan_work;

void valcan_radar(valcan_work *work);
int valcan_distance(valcan_work *work, int to_player);
void valthnk_think(valcan_work *work);
void valthnk_init(valcan_work *work);

#endif

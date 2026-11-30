// zk10com.c: the s10a soldiers' commander, a smaller command.c. Fields go by their address until their use is known.
#ifndef ZK10COM_H
#define ZK10COM_H

#include "sdk.h"
#include "control.h"
#include "command.h"
#include "zako10.h"

// A soldier's slot, as command.h's.
typedef struct {
    int count;                          // frames before it may come back
    int state;                          // 2 in play, 1 out, 0 free
    int reset;                          // out: 0, 1 counting, 2 to come back at the reset zone
    zako10_work *work;
} zk10com_guard;

// In each stage's data: one structure (its code reaches it from one another's addresses; 272 bytes).
typedef struct {
    int name;                           // its messages' address
    int n_c;                            // procs the 'c' option ran
    int n_s;                            // procs the 's' option ran
    int n_guards;                       // procs the 'n' option ran: the soldiers
    int tick;
    int back_time;                      // frames since the soldiers were let back
    int phase_time;                     // phase 2's frames left (300)
    int level;                          // the alert's level: the soldiers' highest, falling 4 a frame
    int phase;                          // 0, 1 the alert, 2 evasion (300 frames)
    int target_seen;
    int target_zone;                    // the alert's target: its zone address, map bits and place
    int target_map;
    SVECTOR target_pos;
    short n_reset_zones;                // the 'v' option's zones (1 and zone 0 without)
    short reset_next;                   // the farthest from the player, where a soldier comes back
    short reset_zones[4];
    int order[8];                       // the slots by their soldiers' distance to the player, nearest first
    int resets;                         // soldiers gone out since the alert began (they come back while under 255)
    map_record *map;
    command_pairs pairs;                // the 'j' option's
    zk10com_guard guards[8];
} zk10com_data;

extern zk10com_data zk10com;
extern int zk10com_fAE8;                // bit 0: a soldier out may come back in phase 0; cleared each frame
extern int zk10com_fAEC;                // cleared by zk10com_init
extern int zk10com_vox;                 // the 'b' option: the voice stream played when they are let back (0)
extern int zk10com_alert_phase;         // the phase, as other files see it
extern int zk10com_level_floor;         // the level's least this frame
extern int zk10com_fB00;                // 1 from zk10com_init
extern int zk10com_back;                // 1 once message 1 has let the soldiers back
extern int zk10com_player_zone;         // the player's zone address while it is in one, its map bits and place
extern int zk10com_player_map;
extern SVECTOR zk10com_player_pos;

int zk10com_slot_new(zako10_work *work);    // a free slot, or -1
void zk10com_slot_free(int slot);
void zk10com_target_player(void);
void zk10com_noise_target(void);
int zk10com_pair_zone(int map, int key);

#endif

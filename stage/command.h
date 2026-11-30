// command.c: the guards' commander, its data and functions the guards' files use.
#ifndef COMMAND_H
#define COMMAND_H

#include "sdk.h"
#include "control.h"

struct watcher_work;

// A guard's slot.
typedef struct {
    int count;                          // frames before it may come back, from its slot + 1
    int state;                          // 2 in play, 1 out (dead), 0 free
    int reset;                          // out: 0, 1 counting, 2 to come back at a reset zone
    struct watcher_work *work;
} command_guard;

// The 'j' option's pairs for the commander's map: another map's bits (from) and the zone that leads there (to).
typedef struct {
    unsigned short map;
    unsigned short n;
    struct {
        unsigned short from, to;
    } e[8];
} command_pairs;

// In each stage's data. Its code reaches these from one another's addresses: one structure.
typedef struct {
    int n_c;                            // procs the 'c' option ran
    int n_s;                            // procs the 's' option ran
    int n_guards;                       // procs the 'n' and 'm' options ran: the guards
    int tick;                           // a guard looks on the frames tick % n_guards is its slot
    int phase_time;                     // phase 2's frames left (300)
    int level;                          // the alert's level: the guards' highest, falling 4 a frame; 255 starts
                                        // phase 1
    int phase;                          // 0: guards can be grabbed (target class 0x40); 1 the alert: no breath, no
                                        // sense but noise; 2 evasion, with phase_time 300: no sense of the player
    int voice_time;                     // frames before the next voice
    int f20[8];
    int target_seen;                    // 1: the target is where the player was (command_target_player), 0 a noise's
    int target_zone;                    // the alert's target: its zone address, map bits and place
    int target_map;
    SVECTOR target_pos;
    short n_reset_zones;                // the 'v' option's zones (4 at most), where guards come back
    short reset_next;                   // the one a guard comes back to next
    short reset_zones[4];
    int f60[2];
    int order[8];                       // the slots by their guards' distance to the player, nearest first
    SVECTOR ranges;                     // the view's length in phases 0, 1 and 2 ('l', 4000); pad the 't' option
    int resets;                         // guards come back in this alert
    int reset_max;                      // the 'b' option (5): in the alert, the most that come back
    int n_in_play;                      // guards in play this frame
    int f9C;
    map_record *map;
    command_pairs pairs;
    command_guard guards[8];
    int claims[8];                      // the zone each slot is going to, or 255
    int f168;                           // bit 0: a guard out may come back in phase 0; cleared each frame (no
                                        // setter found by address)
    int f16C;                           // cleared by command_init (no reader found by address)
    int nearest;                        // the nearest guard's distance to the player
    int sound_vbl;                      // the vertical-blank count at the last near sound
} command_data;

extern command_data command;
extern int command_range;               // the view's length in this phase
extern int command_shoot_range;         // command_range + 500: a guard shoots the player within it
extern int command_player_zone;         // the player's zone address, as command.c keeps it, its place and map
extern SVECTOR command_player_pos;
extern int command_player_map;
extern int command_noise_slot;          // the slot a noise of 100 is for
extern int command_noise_range;         // how near a noise of 200 is heard ('y', 8000)
extern int command_flags;               // the 'a' option's; 0x1000 the guard's camera on, 0x2000 while a guard
                                        // kicks a box
extern int command_alert_fall;          // the alert's fall a frame while the player is not seen
extern int command_vibrate_time;        // frames the pad shakes
extern int command_alert_phase;         // the phase, as other files see it
extern int command_alarm_flags;         // bit 0 a '!', with its caller's bit (so far 16 a guard, 32 a camera, 128 a
                                        // sensor); bit 1 no guard left in play; vr.c's maker clears it
extern SVECTOR command_alarm_pos;       // the last '!''s place
extern short command_steps_on[1];       // the guards' steps and the near sound on (1; messages 0x2761 on, 0xED7F off)
extern short command_loud_count;        // the loud noises (255) counted in evasion, one each phase 2
extern int command_slot_zones[8];       // each slot's place: its zone address, point and map bits
extern SVECTOR command_slot_points[8];
extern int command_slot_maps[8];
extern int command_rank_ranges[8];      // a guard's rank_range by its rank: 2500, 3500, 4000, 5000, 16000, 18000,
                                        // 20000, 30000

int command_slot_new(struct watcher_work *work);    // a free slot, or -1
void command_claim(int slot, int zone);
void command_set_level_floor(int n);                // the level's least this frame
void command_set_alert_phase(int n);
int command_claimed(int zone);                      // 1: a slot is going to zone
void command_target_player(void);                   // the alert's target at the player's place
void command_noise_target(void);                    // the alert's target at the noise
void command_alarm(SVECTOR *pos, int flags);        // a '!' at pos: the sound, and flags | 1 into command.c's
void command_camera_on(void);
void command_camera_off(void);
void *command_new(int name, int map);

#endif

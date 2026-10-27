// A control moves an actor through a map: position, turn, messages, collisions, floor and ceiling (control.c).
#ifndef CONTROL_H
#define CONTROL_H

#include "sdk.h"
#include "hzd.h"
#include "message.h"
#include "trapcmd.h"

// A map of the stage (map.c's table).
typedef struct {
    int bits;                           // this map's bit; GM_CurrentMap holds such bits
    unsigned short id;                  // the number messages give
    unsigned short added;               // 1 while the map is in use
    hzd_handler *hzd;
    int *lights;                        // its 'l' file: a count, then the lights; or 0
    int zones;                          // mapdef's z numbers, as bits
} map_record;

typedef struct {
    SVECTOR pos;
    SVECTOR rot;
    trap_event event;                   // for the trap checks: pos where the control was last put, pos.pad its turn
    map_record *map;
    unsigned short name;                // the owner's name code: where its messages go
    short height;                       // kept this far above the floor
    short fixed_y;                      // -32767 none; else the height collisions are tested at
    short radius;                       // > 0 tests walls; < 0 no walls (< -1 no floor either)
    short f38;
    short attribute;
    short radar[4];
    SVECTOR step;                       // this frame's move
    SVECTOR turn;                       // the rotation it turns to
    signed char interp;                 // frames left to turn in; 0 turns at once
    unsigned char skip;                 // 1 no messages, 2 no trap check, 4 no wall push; 4 or 8 test even a short step
    unsigned char n_messages;
    signed char level_hit;              // 1 held up by the floor, 2 by the ceiling
    signed char touch;                  // walls touched this frame (0 to 2)
    unsigned char wall_mask;            // walls whose flag byte has any of these bits are passed through
    unsigned char wall_codes[2];        // each touched wall's code, low byte: its flag bits, 0x80 if added to a handler
    message *messages;
    SVECTOR walls[2];                   // towards each wall touched; walls[0].pad gets the floor's flags
    hzd_rec *segs[2];                   // each wall's record (h0 < 0 counts as touching)
    short floor;
    short ceiling;
} control;

extern int GM_CurrentMap;
extern control control_none;
extern control *control_list[96];
extern int control_count;

int control_list_add(control *c);
void control_list_remove(control *c);
void control_list_init(void);
int InitControl(control *c, int name, int map);
void GM_ActControl(control *c);
void control_free(control *c);
void GM_ConfigControlVector(control *c, SVECTOR *pos, SVECTOR *rot);
void GM_ConfigControlMatrix(control *c, MATRIX *m);
void GM_ConfigControlString(control *c, unsigned char *pos, unsigned char *rot);
void GM_ConfigControlHazard(control *c, int height, int radius, int f38);
void GM_ConfigControlAttribute(control *c, int attribute);
void GM_ConfigControlInterp(control *c, int interp);
int control_touching(control *c, int dist);
void GM_ConfigControlRadarparam(control *c, unsigned short r0, unsigned short r1, unsigned short r2,
                                unsigned short r3);
void GM_ConfigControlTrapCheck(control *c);
message *GM_CheckMessage(void *unused, int address, int code);

#endif

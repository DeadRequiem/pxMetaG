// jirai.c: placed Claymore mines.
#ifndef JIRAI_H
#define JIRAI_H

#include "sdk.h"
#include "actor.h"
#include "control.h"
#include "object.h"
#include "target.h"

typedef struct {
    actor head;
    control ctrl;
    gm_object obj;
    MATRIX light[2];
    target *target;
    SVECTOR f104;                       // the player's turn when set down; its own when placed (not read in jirai.c)
    short shots;                        // shots left once it fires, one a frame
    short fired;
    int f110[8];                        // not used in jirai.c
    int frames;
    int state;                          // 0 set; 1 gone off; 2 being taken back; 3 'FULL' shown
    int proc;                           // the script's proc run at its end with the state, or -1
    int slot;                           // its place in jirai_list, or -1
    int taken;                          // 1 once taken back
    SVECTOR rot;                        // the way it fires
    int map;
    int full;                           // 1 when taking it back found the count full
} jirai_work;

// A placed mine's record.
typedef struct {
    int f0;                             // 5 (snake_actor_new)
    void *work;                         // the mine's actor; 0 for a free place
    control *ctrl;
    int on;                             // what it was set on (snake_place_rec): a floor's record, top bit cleared, or 0
} jirai_entry;

extern jirai_entry jirai_list[8];
extern int jirai_firing;
extern int jirai_set_off;               // while set, every mine goes off
extern int jirai_count;

void *jirai_new(MATRIX *m, int on);

#endif

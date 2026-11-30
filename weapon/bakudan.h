// bakudan.c: placed C4 charges.
#ifndef BAKUDAN_H
#define BAKUDAN_H

#include "sdk.h"
#include "actor.h"
#include "control.h"
#include "object.h"
#include "pad.h"
#include "target.h"

typedef struct {
    actor head;
    control ctrl;
    gm_object obj;
    MATRIX light[2];
    MATRIX *on;                         // the matrix it is stuck to, or 0
    SVECTOR *off;                       // its place in that matrix
    int fired;                          // 1 once the trigger has set it off
    int frames;                         // frames since; it goes off at 3
    pad_state *pad;
    int slot;                           // its place in bakudan_list
    int map;                            // the map bits it is drawn in
} bakudan_work;

// A placed charge's record.
typedef struct {
    int f0;                             // 6 (snake_actor_new)
    void *work;                         // the charge's actor; 0 for a free place
    control *ctrl;
    target *on;                         // a target it is stuck to; set down, what it is on (snake_place_rec)
} bakudan_entry;

extern bakudan_entry bakudan_list[16];
extern int bakudan_count;
extern int bakudan_set_off;             // while set, every charge goes off

void *bakudan_new(MATRIX *m, SVECTOR *off, int stick, int unused, target *t);

#endif

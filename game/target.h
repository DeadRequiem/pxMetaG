// Targets: boxes in the map that attacks, weapons, pushes and lines test against each other (target.c).
#ifndef TARGET_H
#define TARGET_H

#include "sdk.h"

// 72 bytes.
typedef struct {
    unsigned short class;               // 0 free; else 1 and what reaches it: 2 and 0x40 attacks, 4 weapons, 8 pushes,
                                        // 0x10 lines, 0x80 takes its life
    unsigned short side;                // targets of one side do not reach each other
    unsigned short map;                 // the map bits it is in
    unsigned short damaged;             // the class bits it reached or was reached by
    SVECTOR center;
    SVECTOR size;                       // half the box's size on each axis
    SVECTOR *f18;                       // an attack's (asserted set), given to the target it reaches
    SVECTOR *f1C;                       // likewise
    int c4;                             // set for a C4
    short mode;                         // a weapon's: bits 0-1 how life is taken (0 all, 1 by the other's, 2 all unless
                                        // the other's is less, 3 none); bit 2 pushes away
    short life;                         // its life, or the damage a weapon does
    short taken;                        // life taken from it
    short f2A;                          // lowered by an attack's or weapon's
    SVECTOR hit_push;                   // a weapon's push; on what it reaches, the pushes added up
    SVECTOR push;                       // the push test's move for it; pad the direction (1 to 4)
    unsigned short hit_flags;           // 1 lines meet it and pushes keep their direction; 2 pushes reach it without
                                        // moving it
    short hit_kind;                     // an attack's or weapon's kind, given to what it reaches
    unsigned short pushed_by;           // the side of what pushed it this frame
    short attacked;                     // 1 once an attack (class 2) reached it
    int f44;                            // a weapon's (-1 at first), given to what it reaches
} target;

void target_init(void);
target *target_alloc(void);
void GM_FreeTarget(target *t);
void GM_MoveTarget(target *t, SVECTOR *pos);
void target_set(target *t, int class, int side, SVECTOR *size);
void GM_SetC4Target(target *t, int c4);
target *target_hit_class2(target *self);
target *target_hit_class40(target *self);
int target_damage(target *self);
int GM_PushTarget(target *self);
void target_set_attack(target *t, int kind, int f2A, SVECTOR *f18, SVECTOR *f1C);
void target_set_weapon(target *t, int mode, int kind, int life, int f2A, SVECTOR *push);
int target_line_nearest(SVECTOR *a, SVECTOR *b, int map, SVECTOR *out, int side);
void target_get_table(int *count, target **table);

#endif

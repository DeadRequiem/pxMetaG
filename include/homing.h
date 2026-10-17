// Homing targets (homing.c).
#ifndef HOMING_H
#define HOMING_H

#include "sdk.h"
#include "control.h"

typedef struct {
    MATRIX *world;                      // aimed at its position
    control *ctrl;                      // its map must be among those searched
    int flag;                           // only 1 is aimed at; 0 when set
    int used;
} homing_target;

extern homing_target homing_targets[8];

void homing_clear(void);
homing_target *GM_SetHomingTarget(MATRIX *world, control *ctrl);
void GM_ResetHomingTarget(homing_target *t);
void homing_find(MATRIX *from, int dir, int *out_dir, int *out_pitch, int maps);
void homing_find_within(MATRIX *from, int dir, int *out_dir, int *out_pitch, int maps, int range, int limit);

#endif

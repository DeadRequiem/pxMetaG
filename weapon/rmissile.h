// rmissile.c: the Nikita's missile.
#ifndef RMISSILE_H
#define RMISSILE_H

#include "sdk.h"

// What other files read of the missile.
typedef struct {
    int guided;                         // 1 while a missile is steered (the script's var_link[5])
    int on;                             // 1 while there is a missile
    int lose;                           // while set, the missile is lost (no longer steered)
    SVECTOR pos;                        // where it is (the script's var_link[8..10])
} rmissile_state;

extern rmissile_state rmissile;
extern int Nik_Blast;                   // while set, the missile blows up

void *rmissile_new(MATRIX *m, int side);

#endif

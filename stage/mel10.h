// mel10.c: Meryl's work in s10a and s10ar, shared with melthnk.c, her think code. Fields go by their address until
// their use is known.
#ifndef MEL10_H
#define MEL10_H

#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "control.h"
#include "object.h"
#include "motion.h"
#include "target.h"
#include "homing.h"
#include "menuman.h"

typedef struct {
    actor head;
    int map;
    control ctrl;
    gm_object_full obj;
    char unknown_184[0x268 - 0x184];
    motion_ctrl m;
    motion_joint joints[17];
    SVECTOR rots[16];
    SVECTOR adjust[16];                 // the parts' extra turns
    MATRIX light[2];
    target *body;
    target *body2;
    homing_target *homing;
    MATRIX place;                       // 300 above the body's centre, for homing
    int action;                         // the object's action
    int fall;
    int mode;                           // her think code's, 0 to 7
    char unknown_694[0x69C - 0x694];
    int drain;                          // frames the bar has drained
    int f6A0;                           // mode 6's frames left (90)
    int f6A4;                           // f6A4 and f6A8: cleared, not read
    int f6A8;
    int voice;                          // 0, 1 a hurt voice asked for, 2 while it plays
    int hit2;                           // 1 when the last hit was on the second target or of kind 2
    SVECTOR shadow_verts[4];
    dg_prim *shadow;
    char unknown_6D8[0x6EC - 0x6D8];
    int v[33];                          // 'v': her voices' codes
    int voice_a;                        // the next of voices 0 to 3; -1 once she is out of health
    int voice_b;                        // the next of voices 4 to 6
    int state;                          // 1 or 2 (set by the think code) ends her
    int timer;
    int n;                              // 'n' and 'c': not read in mel10.c or melthnk.c
    int o;                              // 'o': run with her health at each hit
    int a;                              // 'a': run when a hurt voice ends after a hit on the second target
    int b;                              // 'b': run when she is out of health
    menu_bar bar;
    int shown;                          // the bar's length, following life down by 8 a frame
    int life;
    int health;                         // 'h' (128): 256ths of the player's maximum life, hits take from it
    int quick;                          // 'm'
    int c;
    int stopped;                        // 1 once the stream is stopped at the game's end
} mel10_work;

void melthnk_think(mel10_work *work);
void melthnk_init(mel10_work *work);

#endif

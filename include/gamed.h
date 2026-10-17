// The game's daemon (gamed.c): its functions and variables other files use.
// gamed.c does not include this: an extern seen first would make it reach its own small data by full address.
#ifndef GAMED_H
#define GAMED_H

#include "control.h"

extern int gamed_stage_request;
extern int gamed_flags;
extern control *gamed_player_control;
extern int gamed_shake_level;
extern int gamed_shake_frames;

void GM_InitReadError(void);
void DrawReadError(void);
void GM_SetSystemCallbackProc(int id, int proc);
void GM_CallSystemCallbackProc(int id, int arg);
void gamed_request_restart(int proc);
void GM_ContinueStart(void);
void gamed_start(void);

#endif

// sight.c: the sights over the first-person view.
#ifndef SIGHT_H
#define SIGHT_H

#include "sdk.h"

extern short sight_flag;                // watched by the sights sight_new_flag makes
extern int sight_view;                  // the view up (its code), or -1

// code: the resource ('s' file); view: the code that counts as this view; it ends when *watch is no longer value;
// offset (or 0) moves it.
void *sight_new(int code, int view, short *watch, int value, DVECTOR *offset);
void *sight_new_flag(int code, DVECTOR *offset);
void *sight_new_instant(int code, int view, short *watch, int value, DVECTOR *offset);
void *sight_new_flag_instant(int code, DVECTOR *offset);
void sight_flag_clear(void);

#endif

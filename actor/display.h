#ifndef DISPLAY_H
#define DISPLAY_H

#include "sdk.h"

extern int display_hold;                // frames to hold the picture; pads ignored meanwhile

void display_init(int x, int y, int w, int h, int width);
void display_reset(void);
void display_frame(void);
void display_redraw(void);
struct dg_chanl;
void display_look_at(struct dg_chanl *chanl, SVECTOR *eye, SVECTOR *at, int screen_dist);
void display_squash(MATRIX *m);
void display_set_screen(RECT *r, int h);
void display_set_matrix(MATRIX *a, MATRIX *b);
void display_narrow(int d);
void display_resize(int w, int h);
void display_set_drawenv(void);
void display_darken(int c);
DISPENV *display_get_env(void);

#endif

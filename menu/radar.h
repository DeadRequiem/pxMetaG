// The radar (radar.c), drawn by the menu actor.
#ifndef RADAR_H
#define RADAR_H

#include "menuman.h"

typedef void (*radar_draw_fn)(menu_work *work, unsigned long *ot);

void radar_set_scale(int scale);
void radar_set_draw(radar_draw_fn f);
void radar_init(menu_work *work);
void radar_die(menu_work *work);
void radar_load_image(void);

#endif

// The debug pages (menudebug.c).
#ifndef MENUDEBUG_H
#define MENUDEBUG_H

#include "menuman.h"

typedef int (*debug_page_fn)(menu_work *work, unsigned long *ot);

extern int menu_prims_used;

void debug_pages_draw(menu_work *work, unsigned long *ot);
void debug_pages_init(menu_work *work);
void debug_pages_reset(menu_work *work);

#endif

// The item menu (menuitem.c).
#ifndef MENUITEM_H
#define MENUITEM_H

#include "menuman.h"

void menuitem_load_current(menu_work *work);
void menuitem_init(menu_work *work);
void menuitem_die(menu_work *work);
void menuitem_forget(void);

#endif

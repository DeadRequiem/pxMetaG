// The weapon menu (menuweapon.c).
#ifndef MENUWEAPON_H
#define MENUWEAPON_H

#include "menuman.h"

void menuweapon_reset_images(void);
void menuweapon_load_current(menu_work *work);
void menuweapon_init(menu_work *work);
void menuweapon_die(menu_work *work);
void menuweapon_forget(void);

#endif

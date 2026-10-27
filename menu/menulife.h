// The life bar and the description panel (menulife.c).
#ifndef MENULIFE_H
#define MENULIFE_H

#include "menuman.h"

void menu_bar_draw_below(menu_prims *prims, int dy, int value, int life, int max, menu_bar *look);
void menu_bar_draw_below_at(menu_prims *prims, int x, int dy, int value, int life, int max, menu_bar *look);
void menu_life_init(menu_work *work);
void menu_life_die(menu_work *work);
int menu_desc_open(int n);
void menu_desc_print(char *s);
void menu_desc_draw(menu_work *work, unsigned long *ot, char *s);
void menu_desc_close(void);

#endif

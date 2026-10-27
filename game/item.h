// Items on the ground (item.c).
#ifndef ITEM_H
#define ITEM_H

#include "sdk.h"

// What an item dropped is.
typedef struct {
    char *name;
    short kind;                         // as the script's b option (item_check)
    short id;
    short amount;
    short timer;                        // frames before it goes
} item_drop_info;

int item_add_weapon(int weapon, int n);
int item_add_ammo(int weapon, int n);
int item_add(int item, int n);
void item_take_all(void);
void item_give_back(void);
void *item_new(int name, int map, unsigned char *args, int x);
void *item_drop(SVECTOR *pos, SVECTOR *step, item_drop_info *info);

#endif

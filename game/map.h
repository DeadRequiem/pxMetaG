// The stage's maps (map.c); a map's layout is control.h's map_record. map.c's own variables stay out of here:
// declared here first, map.c would reach them by full address. map_hzd_areas is not one (its file is not known).
#ifndef MAP_H
#define MAP_H

#include "control.h"
#include "dg.h"
#include "hzd.h"

extern int map_hzd_areas;

void map_update_shown(int shade);
map_record *map_new(int id);
void map_add_obj(int code, map_record *m);
hzd_handler *map_make_handler(int code, int area, int bits, int max_walls, int max_floors);
void map_update(void);
void GM_DieMap(void);
void map_free_objs(void);
void map_init(void);
map_record *map_def(void);
void map_load(int id, int code);
map_record *map_load_list(void);
int map_add(int id);
int map_del(int id);
int map_set_list(int shade);
map_record *map_from_bits(int bits);
map_record *map_find(int id);
int map_in_use(map_record *map);
// The collision handler of the next map in use (the first for 0; prev only says which: the place is kept in a
// variable of map.c's own).
hzd_handler *map_next_hzd(hzd_handler *prev);
map_record *map_find_zone(int bits);
void map_reshade_obj(dg_obj *obj);
void map_reshade_all(void);

#endif

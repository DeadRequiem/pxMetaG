#ifndef FLOOR_H
#define FLOOR_H

#include "sdk.h"
#include "hzd.h"

int floor_find(hzd_handler *hzd, SVECTOR *pos, int flags);
void floor_hit_recs(hzd_floor **out);
void floor_hit_heights(int *out);
int floor_height_at(SVECTOR *pos, hzd_floor *f);
int floor_find_one(hzd_floor *f, SVECTOR *pos);
int floor_hit_flags(void);

#endif

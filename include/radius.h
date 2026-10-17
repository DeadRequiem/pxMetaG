#ifndef RADIUS_H
#define RADIUS_H

#include "sdk.h"
#include "hzd.h"

int radius_test(hzd_handler *hzd, SVECTOR *pos, int r, int flags, int mask);
void radius_hit_recs(hzd_rec **out);
void radius_hit_codes(unsigned char *out);
void radius_hit_vectors(SVECTOR *out);

#endif

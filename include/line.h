#ifndef LINE_H
#define LINE_H

#include "sdk.h"
#include "hzd.h"

struct hzd_rec;

int line_test(hzd_handler *hzd, SVECTOR *from, SVECTOR *to, int flags, int mask);
struct hzd_rec *line_hit_rec(void);
int line_hit_code(void);
void line_hit_offset(SVECTOR *out);
void line_hit_point(SVECTOR *out);

#endif

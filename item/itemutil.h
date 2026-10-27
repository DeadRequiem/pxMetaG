// itemutil.c: helpers of the items' files.
#ifndef ITEMUTIL_H
#define ITEMUTIL_H

#include "sdk.h"
#include "dg.h"
#include "object.h"

void itemutil_copy_texture(unsigned short *from, unsigned short *to);
void itemutil_swap_textures(char *a, char *b);
void itemutil_part6_set(gm_object *body, short *polys, short *ot_offset);
void itemutil_part6_restore(gm_object *body, short *polys, short *ot_offset);
void itemutil_set_colors(dg_obj *obj, int color, int check);
int itemutil_screen_uv(short *xy, unsigned char *uv);
POLY_GT4 *itemutil_screen_texture(POLY_GT4 *pack, int n);
POLY_GT4 *itemutil_screen_texture_below(POLY_GT4 *pack, int n, int y);

#endif

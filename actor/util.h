#ifndef UTIL_H
#define UTIL_H

#include "sdk.h"

// Name hash (rotate left 5, add each char): resource ids, area and trap names, message addresses ("trap" = 0xD4CB).
int name_code(unsigned char *name);
void vec_add(SVECTOR *a, SVECTOR *b, SVECTOR *out);
void vec_sub(SVECTOR *a, SVECTOR *b, SVECTOR *out);
int vec_length(SVECTOR *v);
void vec_scale(SVECTOR *in, SVECTOR *out, int div, int mul);
int vec_distance(SVECTOR *a, SVECTOR *b);
int vec_dir(SVECTOR *v);                // x/z only, 0-4095
void vec_from_dir(int angle, int len, SVECTOR *out);
void vec_from_rot(SVECTOR *rot, int len, SVECTOR *out);
int angle_diff(int a, int b);           // b - a, 0-4095
int angle_diff_signed(int a, int b);    // b - a, -2047..2048
int angle_dist(int a, int b);           // 0-2048
int rand_below(int n);
int rand_around(int n);                 // -n..n-1

#endif

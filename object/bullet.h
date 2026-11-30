// bullet.c: the guns' shots.
#ifndef BULLET_H
#define BULLET_H

#include "sdk.h"

// side: the target side the shot does not hurt; kind: the trail (0 none, 1 grey, 2 red); range: 0 short and slow,
// 1 short, 2 long. Returns the shot, or 0.
void *bullet_new(MATRIX *m, int side, int kind, int range);
void *bullet_new_test(MATRIX *m, int side, int kind, int range, int test);
void *bullet_new_full(int flags, MATRIX *m, int side, int kind, int range, int width, int damage, int max, int speed);
void *bullet_new_turned(MATRIX *m, int side, int kind, int range, int width, int damage, int max, int speed);

#endif

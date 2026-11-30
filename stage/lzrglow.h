// lzrglow.c: glow sprites the laser and light code makes.
#ifndef LZRGLOW_H
#define LZRGLOW_H

#include "sdk.h"

void lzrglow_at_matrix(MATRIX *m);
void lzrglow_at(SVECTOR *pos, int script);
void lzrglow_small(SVECTOR *pos);
void lzrglow_large(SVECTOR *pos, int script);
void lzrglow_dot(SVECTOR *pos);
void lzrglow_faint(SVECTOR *pos);
void lzrglow_spark(MATRIX *m, int size, unsigned char r, unsigned char g, unsigned char b, unsigned char life,
                   unsigned char f6, unsigned char f7, unsigned char f8, unsigned char *out);

#endif

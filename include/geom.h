#ifndef GEOM_H
#define GEOM_H

#include "sdk.h"

void geom_set_matrix(MATRIX *m);
void geom_place(SVECTOR *pos, SVECTOR *rot);
void geom_move(SVECTOR *v);
void geom_turn(SVECTOR *rot);
void geom_read_matrix(MATRIX *m);
void geom_read_matrix_2(MATRIX *m);
void geom_transform(SVECTOR *in, SVECTOR *out, int n);
void geom_rotate(SVECTOR *in, SVECTOR *out, int n);
void geom_project(SVECTOR *in, DVECTOR *out, int n);
void geom_mark_visible(SVECTOR *v, int n);
int geom_is_visible(SVECTOR *v);

#endif

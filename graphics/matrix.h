#ifndef MATRIX_H
#define MATRIX_H

#include "sdk.h"

void matrix_angles_xyz(MATRIX *m, SVECTOR *r);
void matrix_angles_yxz(MATRIX *m, SVECTOR *r);
void matrix_angles_zyx(MATRIX *m, SVECTOR *r);
void matrix_transpose(MATRIX *from, MATRIX *to);
void matrix_flatten(MATRIX *m, MATRIX *dir, int h);
void matrix_reflect_vector(SVECTOR *n, SVECTOR *v, SVECTOR *out);
void matrix_reflect(SVECTOR *n, MATRIX *from, MATRIX *to);

#endif

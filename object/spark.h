// spark.c: sparks.
#ifndef SPARK_H
#define SPARK_H

#include "sdk.h"

// n + 1 actors of eight sparks each at m (long ones unless n is 0). Returns the last made, or 0.
void *spark_new(MATRIX *m, int n);

#endif

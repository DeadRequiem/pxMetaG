// lit_mdl.c: a searchlight's beam, from a followed matrix down to a floor.
#ifndef LIT_MDL_H
#define LIT_MDL_H

#include "sdk.h"

void *lit_mdl_new(MATRIX *follow, int floor, int size, int ot_offset);
void lit_mdl_set_size(void *work, int size);

#endif

#ifndef DELAY_H
#define DELAY_H

#include "gcl.h"

void *delay_new(int proc, script_args *args, int time); // runs proc (a procedure, or a block's address) after time frames

#endif

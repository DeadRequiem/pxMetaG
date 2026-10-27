#ifndef DELAY_H
#define DELAY_H

#include "gcl.h"

// Runs proc (a procedure, or a block's address) after time frames.
void *delay_new(int proc, script_args *args, int time);

#endif

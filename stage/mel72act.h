// mel72act.c: Meryl's behaviour, her states, senses and the tasks she runs each frame.
#ifndef MEL72ACT_H
#define MEL72ACT_H

#include "meryl72.h"

int mel72act_queue_add(meryl72_work *work, int kind);  // kind 0 and 1 nothing, 2 the steps, 3 a shot, 4 the breath
void mel72act_think(meryl72_work *work);
void mel72act_mark(meryl72_work *work, int kind);
void mel72act_take_push(meryl72_work *work);            // the body target's push into the step, and the turn
                                                        // eased in actions 1 and 2

#endif

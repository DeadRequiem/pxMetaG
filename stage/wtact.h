// wtact.c: a guard's behaviour, its states, senses and the tasks it runs each frame.
#ifndef WTACT_H
#define WTACT_H

#include "watcher.h"

int wtact_queue_add(watcher_work *work, int kind);      // kind 0 the steps, 1 the breath, 2 the sight line, 3 a shot
void wtact_think(watcher_work *work);
void wtact_mark(watcher_work *work, int kind);
void wtact_take_push(watcher_work *work);               // the body target's push into the step, and the turn
                                                        // eased in actions 1 and 2

#endif

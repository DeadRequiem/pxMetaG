// zk10act.c: the s10a soldiers' behaviour, their states, senses and the tasks they run each frame.
#ifndef ZK10ACT_H
#define ZK10ACT_H

#include "zako10.h"

int zk10act_queue_add(zako10_work *work, int kind);
void zk10act_mark(zako10_work *work, int kind);
void zk10act_think(zako10_work *work);
void zk10act_take_push(zako10_work *work);

#endif

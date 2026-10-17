#ifndef TRAPAREA_H
#define TRAPAREA_H

#include "sdk.h"
#include "hzd.h"
#include "trapcmd.h"

void trap_area_check(hzd_handler *hzd, trap_event *ev);
hzd_named *HZD_CheckBehindTrap(hzd_handler *hzd, SVECTOR *pos);

#endif

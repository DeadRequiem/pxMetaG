// cine_ctl.c: the cinema bars for a scene, one at a time.
#ifndef CINE_CTL_H
#define CINE_CTL_H

void cine_ctl_start(int dark, int time);
void cine_ctl_stop(void);
void cine_ctl_tick(void);

#endif

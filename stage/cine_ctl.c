// The cinema bars for a scene, one at a time: started once, ended early, or counted down to their end with them.
#include "sdk.h"
#include "cine_ctl.h"

// In each stage's data:
extern int cine_ctl_on;                 // 1 while started
extern int cine_ctl_left;               // frames left
extern void *cine_ctl_bars;             // the cinema.c actor

// In cinema.c:
void *cinema_new(int time, int dark);
int cinema_stop(void *work);

// The bars for time frames, unless started already.
void cine_ctl_start(int dark, int time)
{
    if (!cine_ctl_on) {
        cine_ctl_on = 1;
        cine_ctl_left = time;
        cine_ctl_bars = cinema_new(time, dark);
    }
}

// The bars ended early.
void cine_ctl_stop(void)
{
    if (cine_ctl_left && cine_ctl_on && cine_ctl_bars) {
        cinema_stop(cine_ctl_bars);
        cine_ctl_bars = 0;
        cine_ctl_on = 0;
    }
}

// A frame counted; at the end the bars forgotten (they end themselves).
void cine_ctl_tick(void)
{
    if (cine_ctl_left) {
        if (--cine_ctl_left == 0) {
            cine_ctl_bars = 0;
            cine_ctl_on = 0;
        }
    }
}

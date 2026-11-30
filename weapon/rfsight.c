// The PSG1's sight (0x8006B748-0x8006BC84): sight.c's three views of it, two of them swaying with the pad.

#include "sdk.h"
#include "actor.h"
#include "gamed.h"
#include "pad.h"
#include "util.h"
#include "sight.h"

typedef void *(*rfsight_maker)(int code, int code2, short *flag, int a, DVECTOR *offs);

typedef struct {
    actor head;
    DVECTOR *offs;                      // rfsight_offs: the views' offsets
    int frames;                         // to 16000
    int shown;                          // frames the views have been up
    rfsight_maker maker;                // sight.c's maker for the views
} rfsight_work;

short rfsight_on;                       // 1 while there is a rifle sight

extern DVECTOR rfsight_offs[3];

void snake_invert_pad(unsigned short *p);

// After 10 frames, an offset moved by step a frame within max either way by the pad's left and right (axes 1)
// and up and down (axes 2), the other way with axes 4, and back toward 0 while they are let go.
void rfsight_sway(int n, pad_state *pad, DVECTOR *off, int axes, short step, short max)
{
    unsigned short buttons;

    if (n < 10) {
        return;
    }
    buttons = pad->status;
    snake_invert_pad(&buttons);
    if (actor_pause_mask || (gamed_flags & 0x20000000)) {
        buttons = 0;
    }
    if (axes & 1) {
        if (buttons & 0xA000) {
            if (buttons & 0x2000) {
                if (!(axes & 4)) {
                    if (off->vx < max) {
                        off->vx += step;
                    }
                } else if (off->vx > -max) {
                    off->vx -= step;
                }
            } else if (!(axes & 4)) {
                if (off->vx > -max) {
                    off->vx -= step;
                }
            } else if (off->vx < max) {
                off->vx += step;
            }
        } else if (off->vx > 0) {
            off->vx -= step;
        } else if (off->vx < 0) {
            off->vx += step;
        }
    }
    if (axes & 2) {
        if (buttons & 0x5000) {
            if (buttons & 0x4000) {
                if (!(axes & 4)) {
                    if (off->vy < max) {
                        off->vy += step;
                    }
                } else if (off->vy > -max) {
                    off->vy -= step;
                }
            } else if (!(axes & 4)) {
                if (off->vy > -max) {
                    off->vy -= step;
                }
            } else if (off->vy < max) {
                off->vy += step;
            }
        } else if (off->vy > 0) {
            off->vy -= step;
        } else if (off->vy < 0) {
            off->vy += step;
        }
    }
}

// Until sight.c's view is the rifle's, the offsets cleared and the three views made (0xA796 and 0xA798 with an
// offset each, 0xA797 without); then the first two sway by 1 a frame within 8.
void rfsight_act(rfsight_work *work)
{
    rfsight_maker maker;
    pad_state *pad;
    int n;
    int i;

    if (work->frames < 16000) {
        work->frames++;
    }
    pad = &pads[0];
    if (sight_view != name_code("rifle")) {
        for (i = 0; i < 3; i++) {
            work->offs[i].vx = work->offs[i].vy = 0;
        }
        maker = work->maker;
        work->shown = 0;
        maker(0xA796, name_code("rifle"), &rfsight_on, 1, &work->offs[0]);
        maker(0xA798, name_code("rifle"), &rfsight_on, 1, &work->offs[1]);
        maker(0xA797, name_code("rifle"), &rfsight_on, 1, 0);
    } else {
        n = work->shown++;
        rfsight_sway(n, pad, &work->offs[0], 3, 1, 8);
        rfsight_sway(n, pad, &work->offs[1], 3, 1, 8);
    }
}

void rfsight_die(rfsight_work *work)
{
    rfsight_on = 0;
    work->frames = 0;
}

int rfsight_init(rfsight_work *work)
{
    int i;

    work->offs = rfsight_offs;
    for (i = 0; i < 3; i++) {
        work->offs[i].vx = work->offs[i].vy = 0;
    }
    work->shown = 0;
    return 0;
}

// Level 6. Made by rifle_act.
void *rfsight_new(void)
{
    rfsight_work *work;

    work = actor_new(6, sizeof(rfsight_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)rfsight_act, (actor_routine)rfsight_die, "rfsight.c");
        if (rfsight_init(work) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        rfsight_on = 1;
        work->maker = (rfsight_maker)sight_new;
    }
    return work;
}

// As rfsight_new, with sight.c's other maker. Called by stage code (a unit of 10a_demo.c and one other).
void *rfsight_new_demo(void)
{
    rfsight_work *work;

    work = actor_new(6, sizeof(rfsight_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)rfsight_act, (actor_routine)rfsight_die, "rfsight.c");
        if (rfsight_init(work) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        rfsight_on = 1;
        work->maker = (rfsight_maker)sight_new_instant;
    }
    return work;
}

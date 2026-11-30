// A stream that a pad button skips: on the button the stream stops, the picture is held and darkened, and the
// actor ends once the stream has; 'p' a procedure run when it ends.
#include "sdk.h"
#include "actor.h"
#include "display.h"
#include "gcl.h"
#include "strctrl.h"
#include "paddrv.h"

typedef struct {
    actor head;
    int proc;                           // 'p': run when the actor ends, or -1
    int buttons;                        // 'm': the buttons that skip, 0xFFFF any
    int level;                          // the darkening so far, held at 255 past 256
    int step;                           // 's': the darkening a frame (8)
} cancel_work;

// In each stage's data:
extern char cancel_file[];              // "cancel.c"

// After the button: the picture darkens by step a frame; once dark, the actor ends when the stream has.
void cancel_fade(cancel_work *work)
{
    work->level += work->step;
    if (work->level > 256) {
        work->level = 255;
        display_darken(work->step);
        if (strctrl_status() == -1) {
            GV_DestroyActor(&work->head);
        }
    } else {
        display_darken(work->step);
    }
}

void cancel_act(cancel_work *work)
{
    if (paddrv_buttons(1) & work->buttons) {
        strctrl_cancel();
        GM_StreamPlayStop();
        work->head.act = (actor_routine)cancel_fade;
        display_hold = 0x7FFF0000;
        work->level = 0;
        actor_pause_mask |= 4;
    }
}

void cancel_die(cancel_work *work)
{
    actor_pause_mask &= ~4;
    if (work->proc >= 0) {
        GCL_ExecProc(work->proc, 0);
    }
}

int cancel_init(cancel_work *work)
{
    if (GCL_GetOption('p')) {
        work->proc = parse_int(parse_next());
    } else {
        work->proc = -1;
    }
    if (GCL_GetOption('m')) {
        work->buttons = parse_int(parse_next());
    } else {
        work->buttons = 0xFFFF;
    }
    if (GCL_GetOption('s')) {
        work->step = parse_int(parse_next());
    } else {
        work->step = 8;
    }
    return 0;
}

void *cancel_new(int name, int map)
{
    cancel_work *work;

    work = actor_new(3, sizeof(cancel_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)cancel_act, (actor_routine)cancel_die, cancel_file);
        if (cancel_init(work) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}

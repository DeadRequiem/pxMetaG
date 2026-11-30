// Pad recording played back from the 'd' cache file into pad_fixed while the stream runs: a halfword per frame (bit 9:
// held for the next halfword's count; bit 11: the end). With 'c', button 0x40 on pad 2 stops it.
#include "sdk.h"
#include "actor.h"
#include "pad.h"
#include "display.h"
#include "cache.h"
#include "error.h"
#include "gcl.h"
#include "map.h"
#include "strctrl.h"
#include "paddrv.h"
#include "menuitem.h"
#include "menuweapon.h"

typedef struct {
    actor head;
    int map;
    int name;
    int on;                             // the stream's map is in use
    int count;                          // frames left of this pad state
    int unknown_30;
    int h;                              // GM_GameStatus bit 29 too
    unsigned short *data;
    unsigned short pad;
    short unknown_3E;
    int proc;
    int c;                              // 'c' given; 1 when the button ended it
} pad_demo_work;

extern int GM_GameStatus;
// In each stage's data:
extern char pad_demo_text[];                // "Pad rec start\n"
extern char pad_demo_file[];                // "pad_demo.c"

void pad_demo_wait(pad_demo_work *work)
{
    if (strctrl_status() == -1) {
        GV_DestroyActor(&work->head);
    }
}

void pad_demo_act(pad_demo_work *work)
{
    int hold;
    int pad;
    int prev;

    if (actor_pause_mask & 8) {
        return;
    }
    hold = display_hold;
    if (hold == 1 && map_from_bits(work->map)->added == hold) {
        work->on |= 1;
        GM_GameStatus |= 0x40000000;
        if (work->h) {
            GM_GameStatus |= 0x20000000;
        }
    }
    if (!work->on) {
        return;
    }
    if (work->c && (paddrv_buttons(1) & 0x40)) {
        work->c = 1;
        if (strctrl_status() != -1) {
            GM_StreamPlayStop();
            pad_fixed.pad[0] = 0;
            work->head.act = (void (*)(actor *))pad_demo_wait;
            GM_GameStatus &= 0x9FFFFFFF;
        } else {
            GV_DestroyActor(&work->head);
        }
    }
    pad = work->pad;
    pad_fixed.pad[0] = pad & 0xF1FF;
    prev = pad & 0xF9FF;
    if (--work->count == 0) {
        work->pad = *work->data++;
        if (work->pad & 0x200) {
            work->count = *work->data++;
        } else {
            work->count = 1;
        }
    }
    if (prev & 0x800) {
        work->c = 0;
        GM_GameStatus &= 0x8FFFEFFF;
        GV_DestroyActor(&work->head);
    }
}

// Waits for the stream to start.
void pad_demo_start(pad_demo_work *work)
{
    if (strctrl_status() == 0) {
        display_hold = 3;
        actor_pause_mask |= 4;
        GM_GameStatus |= 0x10000000;
    } else {
        printf(pad_demo_text);
        work->head.act = (void (*)(actor *))pad_demo_act;
        display_hold = 4;
        GM_GameStatus |= 0x10001000;
        actor_pause_mask &= ~4;
        pad_demo_act(work);
    }
}

void pad_demo_die(pad_demo_work *work)
{
    script_args args;
    int arg;

    if (work->proc > 0) {
        args.argc = 1;
        args.argv = &arg;
        arg = work->c;
        GCL_ExecProc(work->proc, &args);
    }
}

int pad_demo_init(pad_demo_work *work, int name, int map)
{
    GM_CurrentMap = map;
    work->map = map;
    work->name = name;
    work->pad = 0;
    pad_fixed.pad[0] = 0;
    pad_fixed.pad[1] = 0;
    GM_GameStatus |= 0x10000000;
    if (GCL_GetOption('d')) {
        work->data = GV_GetCache(cache_id(parse_int(parse_next()), 'c'));
        if (!work->data) {
            assertion_failed(pad_demo_file, 293);
        }
        work->data += 2;
    }
    work->pad = *work->data++;
    if (work->pad & 0x200) {
        work->count = *work->data++;
    } else {
        work->count = 1;
    }
    if (GCL_GetOption('h')) {
        work->h = parse_int(parse_next());
    } else {
        work->h = 1;
    }
    menuitem_forget();
    menuweapon_forget();
    if (GCL_GetOption('f')) {
        work->proc = parse_int(parse_next());
    } else {
        work->proc = -1;
    }
    work->c = GCL_GetOption('c') != 0;
    return 0;
}

void *pad_demo_new(int name, int map)
{
    pad_demo_work *work;

    work = actor_new(1, sizeof(pad_demo_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)pad_demo_start, (actor_routine)pad_demo_die, pad_demo_file);
        if (pad_demo_init(work, name, map) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}

// Actors that drive pad 1's motors (gamed_motor_on, the small one; gamed_motor_level, the big one) through a list
// of (level, time) pairs: from a byte table, or from the script's values (chara 0xFED1 in the stages' tables).
// Each pair's time is doubled into gv_frame_time's units. A table ends at a pair of zeros, the script's list at
// its last value.

#include "sdk.h"
#include "actor.h"
#include "gcl.h"
#include "vibrate.h"

typedef struct {
    actor head;
    unsigned char flags;                // bit 0 the small motor, else the big; 0x10 the script's values, 0x20 a table
    unsigned char level;
    short time;
    unsigned char *data;                // the next pair
} vibrate_work;

extern int GM_GameStatus;
extern int gv_frame_time;
extern int gamed_motor_on;
extern int gamed_motor_level;

// The next pair from the table; 0 at the end.
int vibrate_table_step(vibrate_work *work)
{
    unsigned char *p;

    p = work->data;
    work->level = p[0];
    work->time = p[1] * 2;
    if (work->level == 0 && work->time == 0) {
        return 0;
    }
    work->data = p + 2;
    return 1;
}

// The next pair from the script's values; 0 at the end.
int vibrate_script_step(vibrate_work *work)
{
    GCL_SetArgTop(work->data);
    if (!work->data || !parse_next()) {
        return 0;
    }
    work->level = parse_int(parse_next());
    work->time = parse_int(parse_next()) * 2;
    work->data = parse_next();
    return 1;
}

// Not while GM_GameStatus has 0x4000000.
void vibrate_act(vibrate_work *work)
{
    int t;
    int ok;

    t = gv_frame_time;
    if (work->time <= 0) {
        if (work->flags & 0x10) {
            ok = vibrate_script_step(work);
        } else {
            ok = vibrate_table_step(work);
        }
        if (!ok) {
            GV_DestroyActor(&work->head);
        }
    }
    work->time -= t;
    if (GM_GameStatus & 0x4000000) {
        return;
    }
    if (work->flags & 1) {
        gamed_motor_on += work->level;
    } else {
        gamed_motor_level += work->level;
    }
}

// The script's maker: name 0x922B drives the small motor, any other the big one.
void *vibrate_new(int name, int map, unsigned char *args, int x)
{
    vibrate_work *work;
    int motor;

    work = actor_new(5, sizeof(vibrate_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)vibrate_act, 0, "vibrate.c");
        if (name == 0x922B) {
            motor = 1;
        } else {
            motor = 2;
        }
        work->data = parse_arg_top;
        work->flags = motor | 0x10;
        work->time = 0;
    }
    return work;
}

void *vibrate_new_pattern(unsigned char *pattern, int motor)
{
    vibrate_work *work;

    work = actor_new(5, sizeof(vibrate_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)vibrate_act, 0, "vibrate.c");
        work->data = pattern;
        work->flags = motor | 0x20;
        work->time = 0;
    }
    return work;
}

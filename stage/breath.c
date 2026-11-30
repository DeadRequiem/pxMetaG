// The player's breath, from the script: every 't' frames (64), smoke from the player's model's part 6, while on, not
// in alert phase 3 and with none of gamed_flags 0x2013. Starts on; message 0x0DD2 ("go in") on, any other off.
#include "sdk.h"
#include "actor.h"
#include "object.h"
#include "message.h"
#include "gamed.h"
#include "gcl.h"
#include "smokefx.h"

typedef struct {
    actor head;
    unsigned short name;
    unsigned short on;
    int every;
} breath_work;

extern int gamed_alert_phase;
extern int gv_frame_count;
extern gm_object *player_object;
// In each stage's data:
extern char breath_file[];              // "breath.c"

void breath_act(breath_work *work)
{
    message *msg;
    int n;

    n = message_receive(work->name, &msg);
    for (; n > 0; n--, msg++) {
        if (msg->data[0] == 0xDD2) {
            work->on = 1;
        } else {
            work->on = 0;
        }
    }
    if (work->on && gamed_alert_phase != 3 && !(gamed_flags & 0x2013) && player_object &&
        gv_frame_count % work->every == 0) {
        smoke_drift(&player_object->objs->parts[6].world);
    }
}

void breath_die(breath_work *work)
{
}

int breath_init(breath_work *work, int name, int map)
{
    if (GCL_GetOption('t')) {
        work->every = parse_int(parse_next());
    } else {
        work->every = 64;
    }
    work->name = name;
    work->on = 1;
    return 0;
}

void *breath_new(int name, int map)
{
    breath_work *work;

    work = actor_new(5, sizeof(breath_work));
    if (!work) {
        return 0;
    }
    actor_set_routines(&work->head, (actor_routine)breath_act, (actor_routine)breath_die, breath_file);
    if (breath_init(work, name, map) < 0) {
        GV_DestroyActor(&work->head);
        return 0;
    }
    return work;
}

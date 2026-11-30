// While on, the guards' alert level is kept at 255 or more and their target at the player's place. Starts off;
// message 0x0DD2 ("go in") on, 0xD5CC ("come out") off.
#include "sdk.h"
#include "actor.h"
#include "message.h"
#include "command.h"

typedef struct {
    actor head;
    int on;
    int name;
} kiken_work;

// In each stage's data:
extern char kiken_file[];               // "kiken.c"

// The first message's word, or -1 with none.
int kiken_receive(kiken_work *work)
{
    message *msg;
    int code;

    if (message_receive(work->name, &msg) > 0) {
        code = msg->data[0];
        if (code == 0xD5CC) {
            work->on = 0;
        } else if (code == 0x0DD2) {
            work->on = 1;
        }
        return code;
    }
    return -1;
}

void kiken_act(kiken_work *work)
{
    kiken_receive(work);
    if (work->on) {
        command_set_level_floor(255);
        command_target_player();
    }
}

void kiken_die(kiken_work *work)
{
}

int kiken_init(kiken_work *work, int name)
{
    work->name = name;
    work->on = 0;
    return 0;
}

void *kiken_new(int name)
{
    kiken_work *work;

    work = actor_new(4, sizeof(kiken_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)kiken_act, (actor_routine)kiken_die, kiken_file);
        if (kiken_init(work, name) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}

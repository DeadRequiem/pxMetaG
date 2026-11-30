// The second controller (s07b, Psycho Mantis's, and s07c): one maker lets it drive the game (gamed_flags 0x10000000,
// which dgd.c reads); the other shows a subtitle from the script while it is held, closed at a press on the first.
#include "sdk.h"
#include "actor.h"
#include "pad.h"
#include "gamed.h"
#include "gcl.h"

typedef struct {
    actor head;
    int shown;
    int unknown_24;
    char *text;
} second_work;

// In jimaku.c:
void jimaku_set(char *text, int timer);
void jimaku_close(void);
// In each stage's data:
extern char second_debug[];             // "SECOND!!\n"
extern char second_file[];              // "second.c"

void second_act(second_work *work)
{
    if (pads[1].status && !work->shown) {
        work->shown = 1;
        printf(second_debug);
        jimaku_set(work->text, 20000);
    } else if (work->shown == 1 && pads[0].status) {
        work->shown = 0;
        jimaku_close();
    }
}

void *second_new(void)
{
    second_work *work;

    work = actor_new(5, sizeof(second_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)second_act, 0, second_file);
        work->text = parse_string(parse_next());
        work->shown = 0;
    }
    return work;
}

int second_on(void)
{
    gamed_flags |= 0x10000000;
    return 1;
}

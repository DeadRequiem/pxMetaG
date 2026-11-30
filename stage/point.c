// A point (s03a, s03d): a control at 'p' turned by 'd', of attribute 9 and 'c' (times 4096; 1 without). Messages
// 0x0E4E ("on") and 0xC927 ("off") set and clear its attribute bit 0, 0x3223 ("kill") ends it.
#include "sdk.h"
#include "actor.h"
#include "message.h"
#include "control.h"
#include "gcl.h"

// 156 bytes.
typedef struct {
    actor head;
    control ctrl;
} point_work;

extern char point_file[];               // "point.c"

// The loop reads the newest message each time round, as many times as there are messages.
void point_act(point_work *work)
{
    control *ctrl;
    message *msg;
    unsigned short code;
    int n;

    n = message_receive(work->ctrl.name, &work->ctrl.messages);
    ctrl = &work->ctrl;
    if (n > 0) {
        msg = work->ctrl.messages;
        while (--n >= 0) {
            code = msg->data[0];
            if (code == 0x0E4E) {
                ctrl->attribute |= 1;
            }
            if (code == 0xC927) {
                ctrl->attribute = (unsigned short)ctrl->attribute & 0xFFFE;
            }
            if (code == 0x3223) {
                GV_DestroyActor(&work->head);
            }
        }
    }
}

void point_die(point_work *work)
{
    control_free(&work->ctrl);
}

int point_init(point_work *work, int map, int name)
{
    control *ctrl;
    int attribute;

    ctrl = &work->ctrl;
    if (InitControl(ctrl, name, map) < 0) {
        return 0;
    }
    GM_ConfigControlString(ctrl, GCL_GetOption('p'), GCL_GetOption('d'));
    attribute = 4096;
    if (GCL_GetOption('c')) {
        attribute = parse_next_int() << 12;
    }
    GM_ConfigControlAttribute(ctrl, attribute | 9);
    return 1;
}

void *point_new(int name, int map)
{
    point_work *work;

    work = actor_new(5, sizeof(point_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)point_act, (actor_routine)point_die, point_file);
        if (!point_init(work, map, name)) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}

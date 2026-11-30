// Camera move: on "on" the subject's eye is moved to 'p' over 8 frames while gamed_flags bit 1 is set; "off" stops
// it; "kill" ends it the next frame the bit is set.
#include "sdk.h"
#include "actor.h"
#include "message.h"
#include "approach.h"
#include "camera.h"
#include "gamed.h"
#include "gcl.h"

typedef struct {
    actor head;
    int name;
    int mode;                           // 1 moving, 2 off, 3 to end
    int time;                           // frames left of the move
    SVECTOR target;                     // 'p'
    SVECTOR eye;
} intr_cam_work;

// In each stage's data:
extern char intr_cam_file[];            // "intr_cam.c"

void intr_cam_messages(intr_cam_work *work)
{
    message *msg;
    int n;

    n = message_receive(work->name, &msg);
    if (n <= 0) {
        return;
    }
    for (n--; n >= 0; n--) {
        switch (msg->data[0]) {
        case 0x3223:                    // "kill"
            work->mode = 3;
            break;
        case 0x0E4E:                    // "on"
            work->mode = 1;
            work->eye = camera_subject.v.eye;
            break;
        case 0xC927:                    // "off"
            work->mode = 2;
            break;
        }
        msg++;
    }
}

void intr_cam_act(intr_cam_work *work)
{
    int time;

    intr_cam_messages(work);
    if (!(gamed_flags & 2)) {
        work->time = 8;
        return;
    }
    if (work->mode >= 2) {
        if (work->mode == 3) {
            GV_DestroyActor(&work->head);
        }
        work->time = 8;
        return;
    }
    time = work->time;
    if (time > 0) {
        work->time = time - 1;
    }
    approach_frames_v((short *)&work->eye, (short *)&work->target, time, 3);
    camera_subject.v.eye = work->eye;
}

void intr_cam_die(intr_cam_work *work)
{
}

int intr_cam_init(intr_cam_work *work)
{
    GCL_GetOption('p');
    parse_vector(parse_next(), (short *)&work->target);
    work->mode = 2;
    work->time = 8;
    return 0;
}

void *intr_cam_new(int name, int where)
{
    intr_cam_work *work;

    work = actor_new(7, sizeof(intr_cam_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)intr_cam_act, (actor_routine)intr_cam_die, intr_cam_file);
        if (intr_cam_init(work) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        work->name = name;
    }
    return work;
}

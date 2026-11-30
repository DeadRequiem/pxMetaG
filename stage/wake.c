// A steered view (d18a and s18a): the first-person turn eases toward 'd' moved by the held direction's 'b' amount
// (scaled by a tilted stick), seen from 'p'; message 0x7E11 (word not found) sets the angle it moves from.
#include "sdk.h"
#include "actor.h"
#include "pad.h"
#include "message.h"
#include "camera.h"
#include "approach.h"
#include "gamed.h"
#include "gcl.h"

typedef struct {
    actor head;
    short offset[4];                    // up, down, left, right
    SVECTOR pos;
    SVECTOR rot;
    SVECTOR base;                       // the angle the pad turns about
    pad_state *pad;
    int f44;                            // f44 and f48: not read in this file
    int f48;
    int name;
} wake_work;

extern SVECTOR gamed_player_pos;        // gamed.c's
// In each stage's data:
extern char wake_file[];                // "wake.c"

void snake_invert_pad(unsigned short *p);
void snake_invert_stick(unsigned char *p);

void wake_messages(wake_work *work)
{
    message *msg;
    int n;

    n = message_receive(work->name, &msg);
    if (n > 0) {
        for (n--; n >= 0; n--) {
            if (msg->data[0] == 0x7E11 && msg->n >= 4) {
                work->base.vx = msg->data[1];
                work->base.vy = msg->data[2];
                work->base.vz = msg->data[3];
            }
            msg++;
        }
    }
}

// An analog pad with a direction held and either stick byte outside 64 to 192.
int wake_stick_tilted(pad_state *pad)
{
    unsigned char *p;
    int i;

    if (pad->analog == 0) {
        return 0;
    }
    if (!(pad->status & 0xF000)) {
        return 0;
    }
    p = &pad->raw[2];
    for (i = 0; i < 2; i++, p++) {
        if ((unsigned char)(*p - 64) > 128) {
            return 1;
        }
    }
    return 0;
}

void wake_steer(wake_work *work)
{
    pad_state *pad;
    unsigned short buttons;
    unsigned char y;
    int a;

    pad = work->pad;
    buttons = pad->status;
    y = work->pad->raw[3];
    snake_invert_pad(&buttons);
    snake_invert_stick(&y);
    if (wake_stick_tilted(pad)) {
        a = work->base.vx;
        if (buttons & 0x1000) {
            a -= work->offset[0] * (unsigned char)(64 - y) / 64;
        } else if (buttons & 0x4000) {
            a += work->offset[1] * (unsigned char)(y + 64) / 64;
        }
        work->rot.vx = a;
        a = work->base.vy;
        if ((short)buttons & 0x8000) {
            a += work->offset[2] * (unsigned char)(64 - pad->raw[2]) / 64;
        } else if (buttons & 0x2000) {
            a -= work->offset[3] * (unsigned char)(pad->raw[2] + 64) / 64;
        }
        work->rot.vy = a;
    } else {
        a = work->base.vx;
        if (buttons & 0x1000) {
            a -= work->offset[0];
        } else if (buttons & 0x4000) {
            a += work->offset[1];
        }
        work->rot.vx = a;
        a = work->base.vy;
        if ((short)buttons & 0x8000) {
            a += work->offset[2];
        } else if (buttons & 0x2000) {
            a -= work->offset[3];
        }
        work->rot.vy = a;
    }
    if (work->rot.vx < -1000) {
        work->rot.vx = -1000;
    }
    approach_angle_quarter_v((short *)&camera_subject.rot2, (short *)&work->rot, 3);
    camera_subject.v.eye = work->pos;
}

void wake_act(wake_work *work)
{
    if (gamed_flags & 0x8000000) {
        work->pad = &pads[1];
    } else {
        work->pad = pads;
    }
    wake_messages(work);
    wake_steer(work);
    gamed_player_pos = work->pos;
}

void wake_die(wake_work *work)
{
    gamed_flags &= ~0x8000;
}

// 'b' the four amounts, 'p' the point and 'd' the angle (all needed).
int wake_init(wake_work *work, int name)
{
    if (!GCL_GetOption('b')) {
        return -1;
    }
    work->offset[0] = parse_int(parse_next());
    work->offset[1] = parse_int(parse_next());
    work->offset[2] = parse_int(parse_next());
    work->offset[3] = parse_int(parse_next());
    if (!GCL_GetOption('p')) {
        return -1;
    }
    parse_vector(parse_next(), (short *)&work->pos);
    if (!GCL_GetOption('d')) {
        return -1;
    }
    parse_vector(parse_next(), (short *)&work->rot);
    work->base = work->rot;
    work->f44 = 0;
    work->f48 = 0;
    work->name = name;
    camera_cam.mode = 2;
    camera_subject.rot2 = work->rot;
    gamed_flags |= 0x8000;
    return 0;
}

void *wake_new(int name)
{
    wake_work *work;

    work = actor_new(5, sizeof(wake_work));
    if (!work) {
        return 0;
    }
    actor_set_routines(&work->head, (actor_routine)wake_act, (actor_routine)wake_die, wake_file);
    if (wake_init(work, name) < 0) {
        GV_DestroyActor(&work->head);
        return 0;
    }
    return work;
}

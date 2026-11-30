// A camera cut from the script: for 't' frames the view looks from the first 'c' vector at the second ('a' the
// screen distance, 320), then 'e' runs; "kill" ends it at once, and with 'm' 1 so does a button.
#include "sdk.h"
#include "actor.h"
#include "chanl.h"
#include "display.h"
#include "object.h"
#include "pad.h"
#include "gamed.h"
#include "gcl.h"
#include "stageutil.h"

typedef struct {
    actor head;
    SVECTOR eye;
    SVECTOR at;
    int dist;
    int mode;                           // 1: a button ends the cut, and the pad reads as untouched meanwhile
    int *time;                          // the cut's
    int *gone;                          // the cut's: set when this ends
} cat_in_cam;

typedef struct {
    actor head;
    int name;
    cat_in_cam *cam;
    int gone;                           // the camera has ended
    int time;
    int proc;
} cat_in_work;

extern int GM_GameStatus;
extern gm_object *player_object;
// In each stage's data:
extern unsigned short cat_in_messages[1];   // "kill"
extern char cat_in_file[];                  // "cat_in.c"

void cat_in_cam_act(cat_in_cam *work)
{
    display_look_at(&chanl_channels[1], &work->eye, &work->at, work->dist);
    GM_GameStatus |= 0x40;
    gamed_flags |= 0x4000000;
    if (player_object) {
        player_object->objs->flags &= ~0x80;
    }
    if (work->mode == 1) {
        if (pads[0].press & 0xFF) {
            *work->time = 0;
        }
        pads[0].status = 0;
        pads[0].press = 0;
        pads[0].release = 0;
        pads[0].quick = 0;
        pads[0].dir = -1;
        pads[0].analog = 0;
    }
}

void cat_in_cam_die(cat_in_cam *work)
{
    *work->gone = 1;
}

int cat_in_cam_init(cat_in_cam *work, int name, int where)
{
    if (!GCL_GetOption('c')) {
        return -1;
    }
    parse_vector(parse_next(), (short *)&work->eye);
    parse_vector(parse_next(), (short *)&work->at);
    work->dist = option_int('a', 320);
    work->mode = option_int0('m');
    return 0;
}

void cat_in_act(cat_in_work *work)
{
    if (message_which(work->name, 1, cat_in_messages) == 0) {
        work->time = -1;
    }
    if (--work->time < 0) {
        if (work->proc) {
            GCL_ExecProc(work->proc, 0);
        }
        GV_DestroyActor(&work->head);
    }
}

// The player's object is hidden again if gamed_flags has 0x4000.
void cat_in_die(cat_in_work *work)
{
    if (!work->gone) {
        GV_DestroyActorQuick(&work->cam->head);
    }
    GM_GameStatus &= ~0x40;
    gamed_flags &= ~0x4000000;
    if (player_object) {
        if (gamed_flags & 0x4000) {
            player_object->objs->flags |= 0x80;
        } else {
            player_object->objs->flags &= ~0x80;
        }
    }
}

int cat_in_init(cat_in_work *work, int name, int where)
{
    cat_in_cam *cam;

    work->name = name;
    work->gone = 1;
    work->time = option_int0('t');
    work->proc = option_int0('e');
    cam = actor_new(2, sizeof(cat_in_cam));
    work->cam = cam;
    if (!cam) {
        return -1;
    }
    actor_set_routines(&cam->head, (actor_routine)cat_in_cam_act, (actor_routine)cat_in_cam_die, cat_in_file);
    cat_in_cam_init(cam, name, where);
    cam->time = &work->time;
    cam->gone = &work->gone;
    work->gone = 0;
    return 0;
}

void *cat_in_new(int name, int where)
{
    cat_in_work *work;

    work = actor_new(5, sizeof(cat_in_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)cat_in_act, (actor_routine)cat_in_die, cat_in_file);
        if (cat_in_init(work, name, where) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}

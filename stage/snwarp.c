// Player's warp (VR): a second "snake" model on the player's joints, scaled through a thin column to the player's
// shape on "go in" (0x0DD2), then the player shown; back on "come out" (0xD5CC). The player is hidden meanwhile.
#include "sdk.h"
#include "actor.h"
#include "message.h"
#include "gcl.h"
#include "control.h"
#include "object.h"
#include "light.h"
#include "gamed.h"
#include "util.h"

typedef struct {
    actor head;
    gm_object_full obj;
    int time;                           // frames
    int name;
    int start;                          // the 's' option
    int show;                           // this frame: 0x0DD2 the player, 0xD5CC the warp, 0 no change
    short step;                         // 31 to 16 growing, 32 to 47 shrinking, 15 gone, 0 idle
    short unknown_116;
    short scale_xz;
    short scale_y;
    MATRIX light[2];
} snwarp_work;

extern gm_object *player_object;
extern SVECTOR gamed_player_pos;
// In each stage's data:
extern short snwarp_scale_xz[16];       // by step & 15: 4096, 1024, 256, 64, 16, 4, 2 six times, 0 four times
extern short snwarp_scale_y[16];        // 4096, 8000, 12000, 16000, 8000, 4096, 2048, 512, 128, 32, 16, 1, 0 x 4
extern unsigned char snwarp_model[];    // "snake"
extern char snwarp_file[];              // "snwarp.c"

void snwarp_follow(snwarp_work *work)
{
    dg_obj *objs;

    objs = work->obj.head.objs;
    objs->world = player_object->objs->world;
    objs->rots = player_object->objs->rots;
}

void snwarp_messages(snwarp_work *work)
{
    message *msg;
    int n;

    if (work->start & 1) {
        work->start &= ~1;
        player_object->objs->flags |= 0x80;
        work->step = 15;
    }
    n = message_receive(work->name, &msg);
    for (; n > 0; n--, msg++) {
        if (msg->data[0] == 0x0DD2) {
            work->step = 31;
        } else if (msg->data[0] == 0xD5CC) {
            work->step = 32;
        }
    }
}

void snwarp_step(snwarp_work *work)
{
    int unused[2];
    int i;

    if (work->step & 0x10) {
        if (--work->step == 16) {
            work->show = 0x0DD2;
            work->step = 0;
        }
    }
    if (work->step & 0x20) {
        if (++work->step == 47) {
            work->step = 15;
        }
    }
    if (work->step) {
        work->show = 0xD5CC;
    }
    i = work->step & 15;
    work->scale_xz = snwarp_scale_xz[i];
    work->scale_y = snwarp_scale_y[i];
}

void snwarp_scale(snwarp_work *work)
{
    VECTOR scale;

    scale.vx = scale.vz = work->scale_xz;
    scale.vy = work->scale_y;
    ScaleMatrix(&work->obj.head.objs->world, &scale);
}

void snwarp_show(snwarp_work *work)
{
    if (work->show == 0x0DD2) {
        work->obj.head.objs->flags |= 0x80;
        player_object->objs->flags &= ~0x80;
    } else if (work->show == 0xD5CC) {
        work->obj.head.objs->flags &= ~0x80;
        player_object->objs->flags |= 0x80;
    }
}

void snwarp_act(snwarp_work *work)
{
    if (gamed_player_control) {
        work->show = 0;
        snwarp_messages(work);
        snwarp_follow(work);
        snwarp_step(work);
        snwarp_scale(work);
        snwarp_show(work);
        if (!(work->obj.head.objs->flags & 0x80)) {
            DG_GetLightMatrix2(&gamed_player_pos, work->light);
        }
    }
    work->time++;
}

void snwarp_die(snwarp_work *work)
{
    GM_FreeObject(&work->obj.head);
}

int snwarp_init(snwarp_work *work, int name)
{
    gm_object_full *obj;
    unsigned char *opt;
    int model;

    model = name_code(snwarp_model);
    obj = &work->obj;
    GM_InitObject(obj, model, 813, 0);
    GM_ConfigObjectJoint(&obj->head);
    GM_ConfigObjectLight(&obj->head, work->light);
    work->name = name;
    work->step = 0;
    work->start = 0;
    opt = GCL_GetOption('s');
    if (opt) {
        work->start = parse_int(opt);
    }
    return 0;
}

void *snwarp_new(int name, int map)
{
    snwarp_work *work;

    work = actor_new(6, sizeof(snwarp_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)snwarp_act, (actor_routine)snwarp_die, snwarp_file);
        if (snwarp_init(work, name) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}

// A screen fade: a tile over the screen, subtracted from it (to black) or with flag 2 added (to white), its level
// rising from 0 to 255 over 'frames' frames, or falling back with flag 1 and then ending; "kill" ends it at once.
#include "sdk.h"
#include "actor.h"
#include "mem.h"
#include "stageutil.h"
#include "fadeio.h"

typedef struct {
    DR_TPAGE tpage[2];                  // the blending: subtractive, or additive with flag 2
    TILE tile[2];
} fadeio_prims;

typedef struct {
    actor head;
    int name;
    fadeio_prims *prims;
    int frames;
    int frame;
    int level;                          // the tiles' colour (not read here)
    int flags;                          // 1 fading in, 2 to white
    int half;                           // a refresh left over, while a movie plays
} fadeio_work;

extern int GM_GameStatus;
extern int gv_buffer;
extern int gv_frame_time;               // gvd.c's
extern unsigned long *D_800B4358[2];    // chanl_channels[2].ot
// In each stage's data:
extern unsigned short fadeio_messages[2];   // "kill" ends it, 0x71F1 (word not found) fades back in
extern char fadeio_file[];                  // "fadeio.c"


void fadeio_act(fadeio_work *work)
{
    unsigned long *ot;
    int buf;
    int level;

    if (actor_pause_mask == 0) {
        switch (message_which(work->name, 2, fadeio_messages)) {
        case 0:
            GV_DestroyActor(&work->head);
            return;
        case 1:
            work->frame = 0;
            work->flags |= 1;
            break;
        }
    }
    buf = gv_buffer;
    ot = D_800B4358[buf];
    addPrim(ot, &work->prims->tile[buf]);
    addPrim(ot, &work->prims->tpage[buf]);
    if (work->frame > work->frames) {
        work->frame = work->frames;
    }
    level = work->frame * 255 / work->frames;
    if (work->flags & 1) {
        level = 255 - level;
    }
    // while a movie plays (the status's top bit), the frame counts refreshes, two to a step
    if (actor_pause_mask == 0) {
        if (GM_GameStatus >= 0) {
            work->frame++;
        } else {
            work->half += gv_frame_time;
            work->frame += work->half >> 1;
            work->half &= 1;
        }
    }
    work->level = level;
    (gv_buffer + work->prims->tile)->r0 = level;
    (gv_buffer + work->prims->tile)->g0 = level;
    (gv_buffer + work->prims->tile)->b0 = level;
    if ((work->flags & 1) && work->frame >= work->frames) {
        GV_DestroyActor(&work->head);
    }
}

void fadeio_die(fadeio_work *work)
{
    if (work->prims) {
        mem_void_area2((char *)work->prims);
    }
}

int fadeio_init(fadeio_work *work, int flags, int frames)
{
    fadeio_prims *prims;

    prims = mem_alloc_area2(sizeof(fadeio_prims));
    work->prims = prims;
    if (!prims) {
        return -1;
    }
    if (flags & 2) {
        setlen(&prims->tpage[0], 1);
        prims->tpage[0].code[0] = 0xE1000220;
        setlen(&prims->tpage[1], 1);
        prims->tpage[1].code[0] = 0xE1000220;
    } else {
        setlen(&prims->tpage[0], 1);
        prims->tpage[0].code[0] = 0xE1000240;
        setlen(&prims->tpage[1], 1);
        prims->tpage[1].code[0] = 0xE1000240;
    }
    setlen(&prims->tile[0], 3);
    setcode(&prims->tile[0], 0x62);
    prims->tile[0].x0 = 0;
    prims->tile[0].y0 = 0;
    prims->tile[0].w = 320;
    prims->tile[0].h = 224;
    prims->tile[1] = prims->tile[0];
    if (!(flags & 1)) {
        prims->tile[0].r0 = 0;
        prims->tile[0].g0 = 0;
        prims->tile[0].b0 = 0;
        prims->tile[1].r0 = 0;
        prims->tile[1].g0 = 0;
        prims->tile[1].b0 = 0;
        work->level = 0;
    } else {
        prims->tile[0].r0 = 255;
        prims->tile[0].g0 = 255;
        prims->tile[0].b0 = 255;
        prims->tile[1].r0 = 255;
        prims->tile[1].g0 = 255;
        prims->tile[1].b0 = 255;
        work->level = 255;
    }
    work->flags = flags;
    work->frames = frames;
    work->frame = 1;
    return 0;
}

void *fadeio_new(int flags, int frames)
{
    fadeio_work *work;

    work = actor_new(3, sizeof(fadeio_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)fadeio_act, (actor_routine)fadeio_die, fadeio_file);
        if (fadeio_init(work, flags, frames) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        work->name = 0x62FE;
    }
    return work;
}

// 'm' the flags, 's' the frames.
void *fadeio_new_script(int name)
{
    fadeio_work *work;
    int flags;

    work = actor_new(3, sizeof(fadeio_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)fadeio_act, (actor_routine)fadeio_die, fadeio_file);
        flags = option_int0('m');
        if (fadeio_init(work, flags, option_int0('s')) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        work->name = name;
    }
    return work;
}

// The stun grenade's screen flash (0x80077578-0x80077AF4): a tile over the whole screen, added to what is
// drawn, its colour faded through a fixed list of steps, white at once, then to black over 80 frames.

#include "sdk.h"
#include "actor.h"
#include "chanl.h"
#include "gvd.h"
#include "mem.h"
#include "stgfd_io.h"

typedef struct {
    DR_TPAGE tpage[2];                  // per buffer: adding, dithered
    TILE tile[2];
} stgfd_packs;

typedef struct {
    actor head;
    stgfd_packs *packs;
    int time;                           // frames of this step
    int frame;
    SVECTOR from;                       // the colour, as three shorts
    SVECTOR to;
    int step;
} stgfd_work;

extern SVECTOR zero_vector;

// The step's colour at the next frame, unless paused; past the step's time the colour would be a local never
// set (stgfd_act starts the next step at it).
void stgfd_colour(stgfd_work *work)
{
    SVECTOR c;
    int n;

    if (!actor_pause_mask) {
        n = ++work->frame;
        if (n <= work->time) {
            c.vx = work->from.vx + (work->to.vx - work->from.vx) * n / work->time;
            c.vy = work->from.vy + (work->to.vy - work->from.vy) * work->frame / work->time;
            c.vz = work->from.vz + (work->to.vz - work->from.vz) * work->frame / work->time;
        }
        (work->packs->tile + gv_buffer)->r0 = c.vx;
        (work->packs->tile + gv_buffer)->g0 = c.vy;
        (work->packs->tile + gv_buffer)->b0 = c.vz;
    }
}

// The next step: its colour and frames.
void stgfd_set(stgfd_work *work, int time, int r, int g, int b)
{
    work->time = time;
    work->to.vx = r;
    work->to.vy = g;
    work->to.vz = b;
}

// The tile and its mode into channel 1's table each frame; at a step's end, the next: 250 (4 frames), then
// (190, 190, 170), 240, (190, 190, 60), (220, 220, 170) for 2 each, the same for 40, black over 80; then
// the end.
void stgfd_act(stgfd_work *work)
{
    unsigned long *ot;

    ot = chanl_channels[1].ot[gv_buffer];
    addPrim(ot, &work->packs->tile[gv_buffer]);
    addPrim(ot, &work->packs->tpage[gv_buffer]);
    stgfd_colour(work);
    if (work->frame == work->time) {
        work->frame = 0;
        work->from = work->to;
        switch (work->step) {
        case 0:
            stgfd_set(work, 4, 250, 250, 250);
            break;
        case 1:
            stgfd_set(work, 2, 190, 190, 170);
            break;
        case 2:
            stgfd_set(work, 2, 240, 240, 240);
            break;
        case 3:
            stgfd_set(work, 2, 190, 190, 60);
            break;
        case 4:
            stgfd_set(work, 2, 220, 220, 170);
            break;
        case 5:
            stgfd_set(work, 40, 220, 220, 170);
            break;
        case 6:
            stgfd_set(work, 80, 0, 0, 0);
            break;
        default:
            GV_DestroyActor(&work->head);
            break;
        }
        work->step++;
    }
}

// The packets freed.
void stgfd_die(stgfd_work *work)
{
    if (work->packs) {
        mem_void_area2((char *)work->packs);
    }
}

// The packets: per buffer the drawing mode and a black tile over the screen; the first step, to 240 in a frame.
int stgfd_init(stgfd_work *work)
{
    stgfd_packs *p;

    p = mem_alloc_area2(sizeof(stgfd_packs));
    work->packs = p;
    if (!p) {
        return -1;
    }
    setlen(&p->tpage[0], 1);
    p->tpage[0].code[0] = 0xE1000220;
    setlen(&p->tpage[1], 1);
    p->tpage[1].code[0] = 0xE1000220;
    setlen(&p->tile[0], 3);
    setcode(&p->tile[0], 0x62);
    p->tile[0].x0 = -160;
    p->tile[0].y0 = -112;
    p->tile[0].w = 320;
    p->tile[0].h = 224;
    p->tile[1] = p->tile[0];
    p->tile[0].r0 = 0;
    p->tile[0].g0 = 0;
    p->tile[0].b0 = 0;
    p->tile[1].r0 = 0;
    p->tile[1].g0 = 0;
    p->tile[1].b0 = 0;
    work->frame = 0;
    work->from = zero_vector;
    work->to.vx = 240;
    work->to.vy = 240;
    work->to.vz = 240;
    work->time = 1;
    work->step = 0;
    return 0;
}

// Level 3.
void *stgfd_new(void)
{
    stgfd_work *work;

    work = actor_new(3, sizeof(stgfd_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)stgfd_act, (actor_routine)stgfd_die, "stgfd_io.c");
        if (stgfd_init(work) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}

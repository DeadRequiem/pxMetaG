// Depth of field: the screen drawn again over itself, half see-through and moved by (dx, dy), with mask-bit packets
// at the near and far depths so what lies between keeps its picture; the depth eases toward a "FocusView" message's.
#include "sdk.h"
#include "actor.h"
#include "message.h"
#include "mem.h"
#include "error.h"
#include "util.h"
#include "approach.h"

typedef struct {
    DR_STP stp[2][4];                   // by buffer: the bottom, far, near and top packets
    struct {
        DR_TPAGE tpage[2];              // by buffer
        SPRT sprt[2];
    } half[2];                          // the screen's left and right halves
} focus_prims;

typedef struct {
    actor head;
    focus_prims *prims;
    int dx;
    int dy;
    int near;                           // the depths, by 256
    int far;
    int value;
    int target;                         // from the messages
    int range;
} focus_work;

extern int gv_buffer;
extern unsigned long *D_800B416C[2];        // chanl_channels[1].ot
// In each stage's data:
extern unsigned char focus_name[];          // "FocusView"
extern char focus_file[];                   // "focus.c"

void focus_act(focus_work *work)
{
    message *msg;
    unsigned long *ot;
    SPRT *sprt;
    DR_STP *stp;
    int v;
    int near;
    int far;
    int buf;

    if (!actor_pause_mask) {
        if (message_receive(name_code(focus_name), &msg)) {
            work->target = msg->data[0];
        }
        work->value = approach_quarter(work->value, work->target);
    }
    v = work->value;
    work->near = (v - work->range) / 256;
    work->far = (v * 2 + work->range) / 256;
    near = work->near;
    if (near < 0) {
        near = 0;
    }
    far = work->far;
    if (far > 255) {
        far = 255;
    }
    buf = gv_buffer;
    ot = D_800B416C[buf];
    sprt = &work->prims->half[1].sprt[buf];
    sprt->x0 = -work->dx;
    sprt->y0 = -112 - work->dy;
    addPrim(ot, sprt);
    addPrim(ot, &work->prims->half[1].tpage[buf]);
    sprt = &work->prims->half[0].sprt[buf];
    sprt->x0 = -160 - work->dx;
    sprt->y0 = -112 - work->dy;
    addPrim(ot, sprt);
    addPrim(ot, &work->prims->half[0].tpage[buf]);
    stp = work->prims->stp[buf];
    addPrim(ot, &stp[3]);
    addPrim(&ot[near], &stp[2]);
    addPrim(&ot[far], &stp[1]);
    addPrim(&ot[255], &stp[0]);
}

void focus_die(focus_work *work)
{
    if (work->prims) {
        mem_void_area2((char *)work->prims);
    }
}

int focus_init(focus_work *work, int value, int range)
{
    focus_prims *prims;
    SPRT *sprt;

    work->prims = prims = mem_alloc_area2(sizeof(focus_prims));
    if (!prims) {
        assertion_failed(focus_file, 177);
    }
    SetDrawStp(&prims->stp[0][0], 1);
    SetDrawStp(&prims->stp[1][0], 1);
    SetDrawStp(&prims->stp[0][1], 0);
    SetDrawStp(&prims->stp[1][1], 0);
    SetDrawStp(&prims->stp[0][2], 1);
    SetDrawStp(&prims->stp[1][2], 1);
    SetDrawStp(&prims->stp[0][3], 0);
    SetDrawStp(&prims->stp[1][3], 0);
    SetDrawTPage(&prims->half[0].tpage[0], 0, 1, GetTPage(2, 0, 0, 0));
    SetDrawTPage(&prims->half[0].tpage[1], 0, 1, GetTPage(2, 0, 320, 0));
    SetDrawTPage(&prims->half[1].tpage[0], 0, 1, GetTPage(2, 0, 128, 0));
    SetDrawTPage(&prims->half[1].tpage[1], 0, 1, GetTPage(2, 0, 448, 0));
    sprt = &prims->half[0].sprt[0];
    setlen(sprt, 4);
    setcode(sprt, 0x66);
    sprt->x0 = -160;
    sprt->y0 = -112;
    sprt->w = 160;
    sprt->h = 224;
    sprt->u0 = 0;
    sprt->v0 = 0;
    sprt->r0 = 128;
    sprt->g0 = 128;
    sprt->b0 = 128;
    prims->half[0].sprt[1] = prims->half[0].sprt[0];
    prims->half[1].sprt[0] = prims->half[0].sprt[0];
    prims->half[1].sprt[0].x0 = 0;
    prims->half[1].sprt[0].u0 = 32;
    prims->half[1].sprt[1] = prims->half[1].sprt[0];
    work->dx = 2;
    work->dy = 0;
    work->near = 0;
    work->far = 0;
    work->value = value;
    work->target = value;
    work->range = range;
    return 0;
}

// value: the first depth; the packets go at depths (value - range) / 256 and (value * 2 + range) / 256.
void *focus_new(int value, int range)
{
    focus_work *work;

    work = actor_new(7, sizeof(focus_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)focus_act, (actor_routine)focus_die, focus_file);
        if (focus_init(work, value, range) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}

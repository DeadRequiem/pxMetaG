// The goggles' screen mask (0x8007AF90-0x8007B350): a tint added over the whole screen, green for the goggles
// (kind 0) or red for goggleir.c's (1), and grey taken away on every other row.

#include "sdk.h"
#include "actor.h"
#include "chanl.h"
#include "gvd.h"
#include "mem.h"
#include "error.h"
#include "scn_mask.h"

// Per buffer; drawn in this order (each one added to the table goes before the last).
typedef struct {
    DR_TPAGE add[2];                    // additive
    TILE screen[2];                     // the tint
    DR_TPAGE sub[2];                    // subtractive
    TILE lines[2][112];                 // one pixel high, every other row
} scn_mask_prims;

typedef struct {
    actor head;
    scn_mask_prims *prims;
    int unused[2];                      // not read or written
} scn_mask_work;

void scn_mask_act(scn_mask_work *work)
{
    TILE *line;
    unsigned long *ot;
    int i;

    line = work->prims->lines[gv_buffer];
    ot = chanl_channels[1].ot[gv_buffer];
    for (i = 112; i > 0; i--) {
        addPrim(ot, line);
        line++;
    }
    addPrim(ot, &work->prims->sub[gv_buffer]);
    addPrim(ot, &work->prims->screen[gv_buffer]);
    addPrim(ot, &work->prims->add[gv_buffer]);
}

void scn_mask_die(scn_mask_work *work)
{
    if (work->prims) {
        mem_void_area2((char *)work->prims);
    }
}

// 3,648 bytes of primitives (asserts without them): the tint 56, 120, 40 for kind 0, else 80, 0, 0; the lines
// grey 64.
int scn_mask_init(scn_mask_work *work, int kind)
{
    scn_mask_prims *p;
    TILE *a, *b;
    int i;

    p = mem_alloc_area2(sizeof(scn_mask_prims));
    work->prims = p;
    if (!p) {
        assertion_failed("scn_mask.c", 101);
    }
    setlen(&p->add[0], 1);
    p->add[0].code[0] = 0xE1000220;
    setlen(&p->add[1], 1);
    p->add[1].code[0] = 0xE1000220;
    setlen(&p->screen[0], 3);
    setcode(&p->screen[0], 0x62);
    p->screen[0].x0 = -160;
    p->screen[0].y0 = -112;
    p->screen[0].w = 320;
    p->screen[0].h = 224;
    p->screen[1] = p->screen[0];
    if (kind == 0) {
        setRGB0(&p->screen[0], 56, 120, 40);
        setRGB0(&p->screen[1], 56, 120, 40);
    } else {
        setRGB0(&p->screen[0], 80, 0, 0);
        setRGB0(&p->screen[1], 80, 0, 0);
    }
    setlen(&p->sub[0], 1);
    p->sub[0].code[0] = 0xE1000240;
    setlen(&p->sub[1], 1);
    p->sub[1].code[0] = 0xE1000240;
    a = p->lines[0];
    b = p->lines[1];
    for (i = 0; i < 112; i++) {
        setlen(a, 3);
        setcode(a, 0x62);
        setRGB0(a, 64, 64, 64);
        a->x0 = -160;
        a->y0 = i * 2 - 112;
        a->w = 320;
        a->h = 1;
        *b = *a;
        a++;
        b++;
    }
    return 0;
}

// Level 2. Made by goggle_act (0) and goggleir.c (1).
actor *scn_mask_new(int kind)
{
    scn_mask_work *work;

    work = actor_new(2, sizeof(scn_mask_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)scn_mask_act, (actor_routine)scn_mask_die, "scn_mask.c");
        if (scn_mask_init(work, kind) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return &work->head;
}

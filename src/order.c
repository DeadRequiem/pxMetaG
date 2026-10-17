// Ordering renderer (seventh, last before drawing): packets the other renderers left in chanl_render_ot are
// linked into the channel's table at the slots their tags name, then each shown primitive's packets by depth.
// Not built: this file does not match yet; the build uses the original assembly (open-items.md).
#include "sdk.h"
#include "dg.h"
#include "chanl.h"
#include "bound.h"
#include "order.h"

typedef struct {
    unsigned long *queued;              // chanl_render_ot
    unsigned long *ot;                  // channel's table for this buffer, from its second entry
    long offset;                        // current primitive's ot_offset
} order_work;                           // scratchpad layout

#define ORDER_WORK ((order_work *)getScratchAddr(0))

void order_render(dg_chanl *chanl, int buffer)
{
    unsigned long *q, *p, *slot, *ot;
    unsigned long tag;
    dg_prim **pq;
    dg_prim *prim;
    char *pack;
    int i, n, z, offset, size, groups;

    ORDER_WORK->queued = (unsigned long *)chanl_render_ot;
    ot = ORDER_WORK->ot = chanl->ot[buffer] + 1;
    q = ORDER_WORK->queued;
    for (i = 256; i > 0; i--) {
        p = (unsigned long *)*q++;
        while (p) {
            tag = *p;
            slot = &ot[tag >> 24];
            *p = *slot | 0x0C000000;
            *slot = (unsigned long)p;
            p = (unsigned long *)(tag & 0xFFFFFF);
        }
    }
    n = chanl->size - chanl->prims;
    pq = (dg_prim **)&chanl->queue[chanl->prims];
    groups = dg_shown_groups;
    for (; n > 0; n--) {
        prim = *pq++;
        if (prim->flags & 0x100) {
            continue;
        }
        if (prim->groups && !(prim->groups & groups)) {
            continue;
        }
        pack = prim->packs[buffer];
        ot = ORDER_WORK->ot;
        offset = ORDER_WORK->offset = prim->ot_offset;
        i = prim->n;
        size = prim->size;
        while (--i >= 0) {
            z = *(unsigned short *)pack;
            if (z > 0) {
                z -= offset;
                if (z < 0) {
                    z = 0;
                }
                z >>= 8;
                addPrim(&ot[z], pack);
            }
            pack += size;
        }
    }
}

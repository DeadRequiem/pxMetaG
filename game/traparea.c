// A point (a control's) against the trap areas of its map: entering one, staying in it and leaving it are events
// for the traps (trapcmd.c). The areas it was in last are the event's list (6 at most, not checked).
#include "sdk.h"
#include "hzd.h"
#include "trapcmd.h"

// The scratchpad, reached through the structure or the pointers below, as in line.c.
typedef struct {
    xzy_vec point;
    short f06;
    hzd_rec box;                        // the area being tested
    int count;                          // areas the point was in
    unsigned short inside[6];           // their codes
} trap_area_work;

#define TRAP_AREA_WORK ((trap_area_work *)0x1F800000)

#define TRAP_AREA_BOX ((hzd_rec *)0x1F800008)
#define TRAP_AREA_COUNT ((int *)0x1F800018)
#define TRAP_AREA_INSIDE ((unsigned short *)0x1F80001C)

// The box's far sides are outside it.
static __inline__ int trap_area_inside(void)
{
    if (TRAP_AREA_WORK->point.x < TRAP_AREA_WORK->box.x0 || TRAP_AREA_WORK->point.x >= TRAP_AREA_WORK->box.x1) {
        return 0;
    }
    if (TRAP_AREA_WORK->point.z < TRAP_AREA_WORK->box.z0 || TRAP_AREA_WORK->point.z >= TRAP_AREA_WORK->box.z1) {
        return 0;
    }
    if (TRAP_AREA_WORK->point.y < TRAP_AREA_WORK->box.y0 || TRAP_AREA_WORK->point.y >= TRAP_AREA_WORK->box.y1) {
        return 0;
    }
    return 1;
}

// If so it comes off the list, the last taking its place.
static __inline__ int trap_area_was_in(int code)
{
    unsigned short *q;
    int j, last, x;

    q = TRAP_AREA_INSIDE;
    for (j = *TRAP_AREA_COUNT; j > 0; j--) {
        if (*q++ == code) {
            last = TRAP_AREA_WORK->count - 1;
            x = TRAP_AREA_INSIDE[last];
            TRAP_AREA_WORK->count = last;
            q[-1] = x;
            return 1;
        }
    }
    return 0;
}

static __inline__ int trap_area_add(unsigned short *list, int n, int code)
{
    int j;

    for (j = n; j > 0; j--) {
        if (*list++ == code) {
            return n;
        }
    }
    *list = code;
    return n + 1;
}

void trap_area_enter(hzd_handler *hzd, trap_event *ev)
{
    hzd_area *area;
    hzd_named *p;
    int n, k, code;

    area = hzd->area;
    p = area->named;
    ev->code = 0x0DD2;
    k = 0;
    for (n = area->n_named - hzd->n_left; n > 0; n--, p++) {
        *TRAP_AREA_BOX = p->box;
        if (!trap_area_inside()) {
            continue;
        }
        code = p->code;
        ev->what = code;
        if (!trap_area_was_in(code)) {
            trap_check(hzd, ev, 1);
        } else {
            trap_check(hzd, ev, 2);
        }
        k = trap_area_add(ev->list, k, code);
    }
    ev->n = k;
}

void trap_area_leave(hzd_handler *hzd, trap_event *ev)
{
    unsigned short *q;
    int n;

    q = TRAP_AREA_INSIDE;
    n = TRAP_AREA_WORK->count;
    ev->code = 0xD5CC;
    for (; n > 0; n--) {
        ev->what = *q++;
        trap_check(hzd, ev, 0);
    }
}

void trap_area_check(hzd_handler *hzd, trap_event *ev)
{
    unsigned short *from, *to;
    int n;

    TRAP_AREA_WORK->point.x = ev->pos.vx;
    TRAP_AREA_WORK->point.y = ev->pos.vy;
    TRAP_AREA_WORK->point.z = ev->pos.vz;
    *TRAP_AREA_COUNT = ev->n;
    from = ev->list;
    to = TRAP_AREA_INSIDE;
    for (n = ev->n; n > 0; n--) {
        *to++ = *from++;
    }
    trap_area_enter(hzd, ev);
    trap_area_leave(hzd, ev);
}

hzd_named *HZD_CheckBehindTrap(hzd_handler *hzd, SVECTOR *pos)
{
    hzd_named *p;
    int n;

    TRAP_AREA_WORK->point.x = pos->vx;
    TRAP_AREA_WORK->point.y = pos->vy;
    TRAP_AREA_WORK->point.z = pos->vz;
    p = hzd->end;
    for (n = hzd->n_left; n > 0; n--, p++) {
        *TRAP_AREA_BOX = p->box;
        if (trap_area_inside()) {
            return p;
        }
    }
    return 0;
}

// Laser sight's line: eight see-through segments from one point to another, in one colour, for 8 frames.
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "chanl.h"
#include "prim.h"
#include "control.h"

// LINE_F2.
typedef struct {
    unsigned long tag;
    unsigned char r0, g0, b0, code;
    short x0, y0;
    short x1, y1;
} l_sight_pack;

typedef struct {
    actor head;
    dg_prim *prim;
    SVECTOR lines[16];                  // each segment's two ends
    int time;
} l_sight_work;

// In each stage's data:
extern char l_sight_file[];                 // "l_sight.c"

static __inline__ dg_prim *l_sight_get_prim(int flags, int n, int chanl, SVECTOR *v, void *extra)
{
    dg_prim *prim;

    prim = prim_make(flags, n, chanl, v, extra);
    if (prim) {
        chanl_queue_prim(prim);
        prim->groups = GM_CurrentMap;
    }
    return prim;
}

// The segments' ends, each an eighth of the way further from from to to.
void l_sight_make_lines(SVECTOR *from, SVECTOR *to, SVECTOR *lines)
{
    SVECTOR prev;
    int i;

    prev = *from;
    for (i = 1; i < 9; i++) {
        lines[0] = prev;
        lines[1].vx = from->vx + (to->vx - from->vx) * i / 8;
        lines[1].vy = from->vy + (to->vy - from->vy) * i / 8;
        lines[1].vz = from->vz + (to->vz - from->vz) * i / 8;
        prev = lines[1];
        lines += 2;
    }
}

void l_sight_init_packs(l_sight_pack *pack, unsigned long color)
{
    int i;

    for (i = 8; i > 0; i--) {
        *(unsigned long *)&pack->r0 = color;
        setlen(pack, 3);
        setcode(pack, 0x42);
        pack++;
    }
}

void l_sight_act(l_sight_work *work)
{
    if (--work->time == 0) {
        GV_DestroyActor(&work->head);
    }
}

void l_sight_die(l_sight_work *work)
{
    dg_prim *prim;

    prim = work->prim;
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
}

int l_sight_init(l_sight_work *work, unsigned long color)
{
    dg_prim *prim;

    prim = l_sight_get_prim(0, 8, 0, work->lines, 0);
    work->prim = prim;
    if (!prim) {
        return -1;
    }
    l_sight_init_packs((l_sight_pack *)prim->packs[0], color);
    l_sight_init_packs((l_sight_pack *)prim->packs[1], color);
    return 0;
}

// color: a primitive's colour word.
void *l_sight_new(SVECTOR *from, SVECTOR *to, unsigned long color)
{
    l_sight_work *work;

    work = actor_new(5, sizeof(l_sight_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)l_sight_act, (actor_routine)l_sight_die, l_sight_file);
        if (l_sight_init(work, color) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        l_sight_make_lines(from, to, work->lines);
        work->time = 8;
    }
    return work;
}

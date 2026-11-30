// A wall in a map's collision while it lives: between the 'p' points, 'h' high, with the flags 's'; the second of
// its two messages ("k") ends it.
#include "sdk.h"
#include "actor.h"
#include "control.h"
#include "map.h"
#include "hzd.h"
#include "gcl.h"
#include "stageutil.h"

typedef struct {
    actor head;
    int map;
    int name;
    hzd_handler *hzd;
    hzd_rec wall;
} dymc_seg_work;

// In each stage's data:
extern unsigned short dymc_seg_messages[2];     // 0xD182 (word not found), 0x006B "k"
extern char dymc_seg_file[];                    // "dymc_seg.c"


void dymc_seg_act(dymc_seg_work *work)
{
    GM_CurrentMap = work->map;
    if (message_which(work->name, 2, dymc_seg_messages) == 1) {
        GV_DestroyActor(&work->head);
    }
}

void dymc_seg_die(dymc_seg_work *work)
{
    hzd_remove_wall(work->hzd, &work->wall);
}

int dymc_seg_init(dymc_seg_work *work, int name, int where)
{
    SVECTOR p1;                         // p1 and p2 are left unset without 'p' (open-items.md)
    SVECTOR p2;
    int height;
    int flags;

    GM_CurrentMap = where;
    work->map = where;
    work->name = name;
    if (GCL_GetOption('p')) {
        parse_vector(parse_next(), (short *)&p1);
        parse_vector(parse_next(), (short *)&p2);
    }
    height = option_int0('h');
    flags = option_int0('s');
    work->wall.x0 = p1.vx;
    work->wall.y0 = p1.vy;
    work->wall.z0 = p1.vz;
    work->wall.h0 = height;
    work->wall.x1 = p2.vx;
    work->wall.y1 = p2.vy;
    work->wall.z1 = p2.vz;
    work->wall.h1 = height;
    hzd_order_wall(&work->wall, &work->wall);
    work->hzd = map_from_bits(where)->hzd;
    hzd_add_wall(work->hzd, &work->wall, flags);
    return 0;
}

void *dymc_seg_new(int name, int where)
{
    dymc_seg_work *work;

    work = actor_new(5, sizeof(dymc_seg_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)dymc_seg_act, (actor_routine)dymc_seg_die, dymc_seg_file);
        if (dymc_seg_init(work, name, where) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}

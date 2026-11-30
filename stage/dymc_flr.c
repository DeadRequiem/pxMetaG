// A floor in a map's collision while it lives: the four 'p' corners, the flags 's'; the second of its two messages
// ("k") ends it.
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
    hzd_floor floor;
} dymc_flr_work;

// In each stage's data:
extern unsigned short dymc_flr_messages[2];     // 0xD182 (word not found), 0x006B "k"
extern char dymc_flr_file[];                    // "dymc_flr.c"


void dymc_flr_make(hzd_floor *floor, SVECTOR *points)
{
    VECTOR a;
    VECTOR b;
    SVECTOR *p;
    hzd_corner *v;
    int i;
    int minx, miny, minz;
    int maxx, maxy, maxz;

    maxz = -32000;
    maxy = -32000;
    maxx = -32000;
    minz = 32000;
    miny = 32000;
    minx = 32000;
    p = points;
    v = floor->v;
    for (i = 4; i > 0; i--) {
        v->x = p->vx;
        v->y = p->vy;
        v->z = p->vz;
        if (maxx < p->vx) {
            maxx = p->vx;
        }
        if (p->vx < minx) {
            minx = p->vx;
        }
        if (maxy < p->vy) {
            maxy = p->vy;
        }
        if (p->vy < miny) {
            miny = p->vy;
        }
        if (maxz < p->vz) {
            maxz = p->vz;
        }
        if (p->vz < minz) {
            minz = p->vz;
        }
        p++;
        v++;
    }
    floor->box.x0 = minx;
    floor->box.y0 = miny;
    floor->box.z0 = minz;
    floor->box.x1 = maxx;
    floor->box.y1 = maxy;
    floor->box.z1 = maxz;
    a.vx = (points[1].vx - points[0].vx) / 4;
    a.vy = (points[1].vy - points[0].vy) / 4;
    a.vz = (points[1].vz - points[0].vz) / 4;
    b.vx = (points[2].vx - points[1].vx) / 4;
    b.vy = (points[2].vy - points[1].vy) / 4;
    b.vz = (points[2].vz - points[1].vz) / 4;
    VectorNormal(&a, &a);
    VectorNormal(&b, &b);
    OuterProduct12(&a, &b, &a);
    floor->v[0].n = a.vx >> 4;
    floor->v[2].n = a.vy >> 4;
    floor->v[1].n = a.vz >> 4;
}

void dymc_flr_act(dymc_flr_work *work)
{
    GM_CurrentMap = work->map;
    if (message_which(work->name, 2, dymc_flr_messages) == 1) {
        GV_DestroyActor(&work->head);
    }
}

void dymc_flr_die(dymc_flr_work *work)
{
    hzd_remove_floor(work->hzd, &work->floor);
}

int dymc_flr_init(dymc_flr_work *work, int name, int where)
{
    SVECTOR p[4];                       // left unset without 'p' (open-items.md)
    int flags;

    GM_CurrentMap = where;
    work->map = where;
    work->name = name;
    if (GCL_GetOption('p')) {
        parse_vector(parse_next(), (short *)&p[0]);
        parse_vector(parse_next(), (short *)&p[1]);
        parse_vector(parse_next(), (short *)&p[2]);
        parse_vector(parse_next(), (short *)&p[3]);
    }
    flags = option_int0('s');
    dymc_flr_make(&work->floor, p);
    work->hzd = map_from_bits(where)->hzd;
    hzd_add_floor(work->hzd, &work->floor);
    work->floor.box.h0 |= flags << 8;
    return 0;
}

void *dymc_flr_new(int name, int where)
{
    dymc_flr_work *work;

    work = actor_new(5, sizeof(dymc_flr_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)dymc_flr_act, (actor_routine)dymc_flr_die, dymc_flr_file);
        if (dymc_flr_init(work, name, where) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}
